#include "compiler_engine.h"
#include "inline_parser.h"
#include "../../shared_include/opcode.h"
#include <sstream>
#include <regex>
#include <algorithm>
#include <cstring>

std::vector<uint8_t> WikiCompilerEngine::compile_to_bytecode(const std::vector<std::string>& lines) {
    BytecodeEmitter writer;
    int index = 0;
    parse_block(lines, index, 0, writer);
    return { writer.data(), writer.data() + writer.size() };
}

void WikiCompilerEngine::parse_block(const std::vector<std::string>& lines, int& index, int target_brace_level, BytecodeEmitter& writer) {
    while (index < lines.size()) {
        std::string line = lines[index];
        if (line.find_first_not_of(" \t\n\r") == std::string::npos) {
            index++;
            continue;
        }
        std::string trimmed = trim(line);

        if (target_brace_level > 0) {
            std::string closing_braces(target_brace_level, '}');
            if (trimmed.rfind(closing_braces, 0) == 0) {
                index++;
                break;
            }
        }

        if (try_parse_accordion(lines, index, target_brace_level, writer)) {
            continue;
        }

        parse_line(trimmed, writer);
        index++;
    }
}

bool WikiCompilerEngine::try_parse_accordion(const std::vector<std::string>& lines, int& index, int target_brace_level, BytecodeEmitter& writer) {
    static std::regex accordion_start_regex(R"(^#accordion\((.*)\)(\{\{+)\s*$)");
    std::string trimmed = trim(lines[index]);
    std::smatch match;

    if (!std::regex_search(trimmed, match, accordion_start_regex)) {
        return false;
    }

    std::string raw_args = match[1].str();
    std::string braces = match[2].str();
    int brace_level = braces.length();

    auto args = split_top_level_args(raw_args);
    std::string raw_title = args.size() > 0 ? trim(args[0]) : "";

    int heading_level = 0;
    if (args.size() > 1) {
        std::string level_arg = trim(args[1]);
        if (level_arg == "*") heading_level = 1;
        else if (level_arg == "**") heading_level = 2;
        else if (level_arg == "***") heading_level = 3;
    }

    bool is_open = true;
    if (args.size() > 2) {
        std::string state_arg = trim(args[2]);
        if (str_case_insensitive_equals(state_arg, "close")) is_open = false;
        else if (str_case_insensitive_equals(state_arg, "open")) is_open = true;
    }

    index++;
    
    BytecodeEmitter children_writer;
    parse_block(lines, index, brace_level, children_writer);

    writer.write_byte(static_cast<uint8_t>(OpCode::Accordion));
    writer.write_byte(static_cast<uint8_t>(brace_level));
    writer.write_byte(static_cast<uint8_t>(heading_level));
    writer.write_byte(is_open ? 1 : 0);

    BytecodeEmitter title_writer;
    InlineParser::parse_inline_recursive(raw_title, title_writer);
    
    uint16_t title_size = static_cast<uint16_t>(title_writer.size());
    writer.write_byte(static_cast<uint8_t>(title_size & 0xFF));
    writer.write_byte(static_cast<uint8_t>((title_size >> 8) & 0xFF));
    for (size_t k = 0; k < title_writer.size(); ++k) {
        writer.write_byte(title_writer.data()[k]);
    }

    uint16_t children_size = static_cast<uint16_t>(children_writer.size());
    writer.write_byte(static_cast<uint8_t>(children_size & 0xFF));
    writer.write_byte(static_cast<uint8_t>((children_size >> 8) & 0xFF));
    for (size_t k = 0; k < children_writer.size(); ++k) {
        writer.write_byte(children_writer.data()[k]);
    }

    return true;
}

void WikiCompilerEngine::parse_line(std::string trimmed, BytecodeEmitter& writer) {
    int heading_level = 0;
    if (trimmed.rfind("***", 0) == 0) {
        heading_level = 3;
        trimmed = trim(trimmed.substr(3));
    } else if (trimmed.rfind("**", 0) == 0) {
        heading_level = 2;
        trimmed = trim(trimmed.substr(2));
    } else if (!trimmed.empty() && trimmed[0] == '*') {
        heading_level = 1;
        trimmed = trim(trimmed.substr(1));
    }

    std::string anchor_name = "";
    static std::regex anchor_regex(R"(\[#([a-zA-Z0-9_-]+)\]\s*$)");
    std::smatch anchor_match;
    if (std::regex_search(trimmed, anchor_match, anchor_regex)) {
        anchor_name = anchor_match[1].str();
        trimmed = trim(trimmed.substr(0, anchor_match.position()));
    }

    AlignType* align_type = nullptr;
    AlignType a_val;
    if (str_case_insensitive_starts_with(trimmed, "CENTER:")) {
        a_val = AlignType::Center; align_type = &a_val; trimmed = trim(trimmed.substr(7));
    } else if (str_case_insensitive_starts_with(trimmed, "RIGHT:")) {
        a_val = AlignType::Right; align_type = &a_val; trimmed = trim(trimmed.substr(6));
    } else if (str_case_insensitive_starts_with(trimmed, "LEFT:")) {
        a_val = AlignType::Left; align_type = &a_val; trimmed = trim(trimmed.substr(5));
    }

    if (align_type) {
        writer.write_byte(static_cast<uint8_t>(*align_type == AlignType::Center ? OpCode::CenterAlign : *align_type == AlignType::Right ? OpCode::RightAlign : OpCode::LeftAlign));
    }

    if (heading_level > 0) {
        uint8_t h_op = (heading_level == 1) ? 0x09 : (heading_level == 2) ? 0x0A : 0x0B;
        writer.write_byte(h_op);
        writer.write_raw_string(anchor_name);
    }

    InlineParser::parse_inline_recursive(trimmed, writer);
}

std::string WikiCompilerEngine::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

bool WikiCompilerEngine::str_case_insensitive_equals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    return std::equal(a.begin(), a.end(), b.begin(), [](char c1, char c2) { return tolower(c1) == tolower(c2); });
}

bool WikiCompilerEngine::str_case_insensitive_starts_with(const std::string& str, const std::string& prefix) {
    if (str.size() < prefix.size()) return false;
    return str_case_insensitive_equals(str.substr(0, prefix.size()), prefix);
}

std::vector<std::string> WikiCompilerEngine::split_top_level_args(const std::string& input) {
    std::vector<std::string> result;
    int paren_depth = 0; int brace_depth = 0; size_t start = 0;
    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (c == '(') paren_depth++;
        else if (c == ')') paren_depth--;
        else if (c == '{') brace_depth++;
        else if (c == '}') brace_depth--;
        else if (c == ',' && paren_depth == 0 && brace_depth == 0) {
            result.push_back(input.substr(start, i - start));
            start = i + 1;
        }
    }
    result.push_back(input.substr(start));
    return result;
}