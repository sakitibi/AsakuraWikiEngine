#include "const_compiler.h"
#include "inline_parser.h"
#include "type_parser.h"
#include "type_validator.h"
#include "../../../shared_include/opcode.h"
#include <algorithm>

std::string ConstCompiler::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

std::vector<std::string> ConstCompiler::split_top_level_args(const std::string& input) {
    std::vector<std::string> result;
    if (trim(input).empty()) return result;

    int paren_depth = 0;
    int brace_depth = 0;
    int bracket_depth = 0;
    size_t start = 0;

    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (c == '(') paren_depth++;
        else if (c == ')') {
            if (paren_depth > 0) paren_depth--;
        }
        else if (c == '{') brace_depth++;
        else if (c == '}') {
            if (brace_depth > 0) brace_depth--;
        }
        else if (c == '[') bracket_depth++;
        else if (c == ']') {
            if (bracket_depth > 0) bracket_depth--;
        }
        else if (c == ',' && paren_depth == 0 && brace_depth == 0 && bracket_depth == 0) {
            std::string part = trim(input.substr(start, i - start));
            if (!part.empty()) {
                result.push_back(part);
            }
            start = i + 1;
        }
    }

    std::string tail = trim(input.substr(start));
    if (!tail.empty()) {
        result.push_back(tail);
    }
    return result;
}

bool ConstCompiler::is_array_or_object_literal(const std::string& val) {
    std::string trimmed = trim(val);
    if (trimmed.empty()) return false;
    char first = trimmed.front();
    char last = trimmed.back();
    return (first == '[' && last == ']') || (first == '{' && last == '}');
}

void ConstCompiler::parse_complex_value(
    const std::string& raw_value,
    BytecodeEmitter& writer,
    bool force_primitive
) {
    std::string val = trim(raw_value);
    if (val.empty()) return;

    if (!force_primitive && val.size() >= 2 && val.front() == '[' && val.back() == ']') {
        writer.write_byte(0x51);
        std::string inner = trim(val.substr(1, val.size() - 2));
        auto elements = split_top_level_args(inner);

        uint16_t elem_count = static_cast<uint16_t>(elements.size());
        writer.write_byte(static_cast<uint8_t>(elem_count & 0xFF));
        writer.write_byte(static_cast<uint8_t>((elem_count >> 8) & 0xFF));

        for (const auto& elem : elements) {
            parse_complex_value(elem, writer, false);
        }
    }
    else if (!force_primitive && val.size() >= 2 && val.front() == '{' && val.back() == '}') {
        writer.write_byte(0x52);
        std::string inner = trim(val.substr(1, val.size() - 2));
        auto fields = split_top_level_args(inner);

        BytecodeEmitter fields_buf;
        uint16_t valid_field_count = 0;

        for (const auto& field : fields) {
            size_t colon = field.find(':');
            if (colon != std::string::npos) {
                std::string key = trim(field.substr(0, colon));
                std::string fval = trim(field.substr(colon + 1));
                if (key.empty() || fval.empty()) continue;

                fields_buf.write_raw_string(key);
                parse_complex_value(fval, fields_buf, false);
                valid_field_count++;
            }
        }

        writer.write_byte(static_cast<uint8_t>(valid_field_count & 0xFF));
        writer.write_byte(static_cast<uint8_t>((valid_field_count >> 8) & 0xFF));

        for (size_t k = 0; k < fields_buf.size(); ++k) {
            writer.write_byte(fields_buf.data()[k]);
        }
    }
    else {
        writer.write_byte(0x53);
        InlineParser::parse_inline_recursive(val, writer);
    }
}

bool ConstCompiler::try_parse_const(const std::vector<std::string>& lines, int& index, BytecodeEmitter& writer) {
    std::string trimmed = trim(lines[index]);
    const std::string prefix = "#const(";
    if (trimmed.rfind(prefix, 0) != 0) {
        return false;
    }

    size_t pos = prefix.size();
    int paren_depth = 1;
    int brace_depth = 0;
    int bracket_depth = 0;
    size_t paren_close = std::string::npos;

    for (; pos < trimmed.size(); ++pos) {
        char c = trimmed[pos];
        if (c == '(') paren_depth++;
        else if (c == ')') {
            if (brace_depth == 0 && bracket_depth == 0) {
                paren_depth--;
                if (paren_depth == 0) {
                    paren_close = pos;
                    break;
                }
            }
        }
        else if (c == '{') brace_depth++;
        else if (c == '}') {
            if (brace_depth > 0) brace_depth--;
        }
        else if (c == '[') bracket_depth++;
        else if (c == ']') {
            if (bracket_depth > 0) bracket_depth--;
        }
    }

    if (paren_close == std::string::npos) {
        return false;
    }

    std::string header_args = trimmed.substr(prefix.size(), paren_close - prefix.size());
    auto args = split_top_level_args(header_args);
    if (args.size() < 2) {
        return false;
    }

    size_t val_start_brace = paren_close + 1;
    while (val_start_brace < trimmed.size() &&
           (trimmed[val_start_brace] == ' ' || trimmed[val_start_brace] == '\t')) {
        val_start_brace++;
    }
    if (val_start_brace >= trimmed.size() || trimmed[val_start_brace] != '{') {
        return false;
    }

    brace_depth = 0;
    size_t val_end_brace = std::string::npos;
    for (size_t j = val_start_brace; j < trimmed.size(); ++j) {
        if (trimmed[j] == '{') brace_depth++;
        else if (trimmed[j] == '}') {
            brace_depth--;
            if (brace_depth == 0) {
                val_end_brace = j;
                break;
            }
        }
    }

    if (val_end_brace == std::string::npos) {
        return false;
    }

    std::string trailing = trim(trimmed.substr(val_end_brace + 1));
    if (!trailing.empty() && trailing != ";") {
        return false;
    }

    std::string var_name = trim(args[0]);
    std::string var_type_str = trim(args[1]);
    std::string raw_value = trim(trimmed.substr(val_start_brace + 1, val_end_brace - val_start_brace - 1));

    if (var_name.empty() || var_type_str.empty()) {
        return false;
    }

    if (declared_constants.find(var_name) != declared_constants.end()) {
        index++;
        return true;
    }

    declared_constants.insert(var_name);
    index++;

    auto expected_type = TypeParser::parse_type(var_type_str);
    bool type_matched = TypeValidator::validate_value_against_type(raw_value, expected_type);

    std::string actual_type_str = var_type_str;
    if (!type_matched) {
        actual_type_str = "string";
    }

    BytecodeEmitter value_writer;
    parse_complex_value(raw_value, value_writer);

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