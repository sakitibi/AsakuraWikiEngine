#include "const_compiler.h"
#include "inline_parser.h"
#include "type_parser.h"
#include "../../shared_include/opcode.h"
#include <regex>
#include <algorithm>

std::string ConstCompiler::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

std::vector<std::string> ConstCompiler::split_top_level_args(const std::string& input) {
    std::vector<std::string> result;
    int paren_depth = 0; int brace_depth = 0; int bracket_depth = 0; size_t start = 0;
    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (c == '(') paren_depth++;
        else if (c == ')') paren_depth--;
        else if (c == '{') brace_depth++;
        else if (c == '}') brace_depth--;
        else if (c == '[') bracket_depth++;
        else if (c == ']') bracket_depth--;
        else if (c == ',' && paren_depth == 0 && brace_depth == 0 && bracket_depth == 0) {
            result.push_back(input.substr(start, i - start));
            start = i + 1;
        }
    }
    result.push_back(input.substr(start));
    return result;
}

bool ConstCompiler::is_array_or_object_literal(const std::string& val) {
    std::string trimmed = val;
    trimmed.erase(0, trimmed.find_first_not_of(" \t\n\r"));
    trimmed.erase(trimmed.find_last_not_of(" \t\n\r") + 1);
    
    if (trimmed.empty()) return false;
    char first = trimmed.front();
    char last = trimmed.back();
    return (first == '[' && last == ']') || (first == '{' && last == '}');
}

void ConstCompiler::parse_complex_value(const std::string& raw_value, BytecodeEmitter& writer) {
    std::string val = trim(raw_value);
    if (val.empty()) return;

    if (val.front() == '[' && val.back() == ']') {
        writer.write_byte(0x51);
        std::string inner = val.substr(1, val.size() - 2);
        auto elements = split_top_level_args(inner);

        uint16_t elem_count = static_cast<uint16_t>(elements.size());
        writer.write_byte(static_cast<uint8_t>(elem_count & 0xFF));
        writer.write_byte(static_cast<uint8_t>((elem_count >> 8) & 0xFF));

        for (const auto& elem : elements) {
            parse_complex_value(elem, writer);
        }
    }
    else if (val.front() == '{' && val.back() == '}') {
        writer.write_byte(0x52);
        std::string inner = val.substr(1, val.size() - 2);
        auto fields = split_top_level_args(inner);

        uint16_t field_count = static_cast<uint16_t>(fields.size());
        writer.write_byte(static_cast<uint8_t>(field_count & 0xFF));
        writer.write_byte(static_cast<uint8_t>((field_count >> 8) & 0xFF));

        for (const auto& field : fields) {
            size_t colon = field.find(':');
            if (colon != std::string::npos) {
                std::string key = trim(field.substr(0, colon));
                std::string fval = trim(field.substr(colon + 1));

                writer.write_raw_string(key);
                parse_complex_value(fval, writer);
            }
        }
    }
    else {
        writer.write_byte(0x53);
        InlineParser::parse_inline_recursive(val, writer);
    }
}

bool ConstCompiler::try_parse_const(const std::vector<std::string>& lines, int& index, BytecodeEmitter& writer) {
    static std::regex const_regex(R"(^#const\(([^,]+),\s*([^)]+)\)\s*\{([^}]*)\}\s*;?\s*$)");
    std::string trimmed = trim(lines[index]);
    std::smatch match;

    if (!std::regex_search(trimmed, match, const_regex)) {
        return false;
    }

    std::string var_name = trim(match[1].str());
    std::string var_type_str = trim(match[2].str());
    std::string raw_value = trim(match[3].str());

    if (declared_constants.find(var_name) != declared_constants.end()) {
        index++;
        return true;
    }

    declared_constants.insert(var_name);
    index++;

    auto expected_type = TypeParser::parse_type(var_type_str);
    bool type_matched = TypeParser::validate_value_against_type(raw_value, expected_type);

    std::string actual_type_str = var_type_str;
    if (!type_matched) {
        actual_type_str = "string";
    }

    BytecodeEmitter value_writer;
    if (is_array_or_object_literal(raw_value)) {
        parse_complex_value(raw_value, value_writer);
    } else {
        InlineParser::parse_inline_recursive(raw_value, value_writer);
    }

    writer.write_byte(static_cast<uint8_t>(OpCode::ConstDecl));
    writer.write_raw_string(var_name);
    writer.write_raw_string(actual_type_str);

    uint16_t value_size = static_cast<uint16_t>(value_writer.size());
    writer.write_byte(static_cast<uint8_t>(value_size & 0xFF));
    writer.write_byte(static_cast<uint8_t>((value_size >> 8) & 0xFF));
    for (size_t k = 0; k < value_writer.size(); ++k) {
        writer.write_byte(value_writer.data()[k]);
    }

    return true;
}