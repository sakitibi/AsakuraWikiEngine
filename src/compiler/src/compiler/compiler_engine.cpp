#include "compiler_engine.h"
#include "function_block_compiler.h"
#include "inline_parser.h"
#include "variables/const_compiler.h"
#include "../../../shared_include/opcode.h"
#include <sstream>
#include <regex>
#include <algorithm>
#include <cctype>
#include <cstring>

std::string WikiCompilerEngine::last_error_ = "";

const std::string& WikiCompilerEngine::get_last_error() {
    return last_error_;
}

std::vector<uint8_t> WikiCompilerEngine::compile_to_bytecode(const std::vector<std::string>& lines) {
    last_error_.clear();
    BytecodeEmitter writer;
    int index = 0;
    ConstCompiler const_compiler;
    if (!parse_block(lines, index, 0, writer, const_compiler)) {
        if (last_error_.empty() && !const_compiler.get_last_error().empty()) {
            last_error_ = const_compiler.get_last_error();
        }
        return {};
    }
    return { writer.data(), writer.data() + writer.size() };
}

bool WikiCompilerEngine::parse_block(
    const std::vector<std::string>& lines,
    int& index,
    int target_brace_level,
    BytecodeEmitter& writer,
    ConstCompiler& const_compiler
) {
    while (index < static_cast<int>(lines.size())) {
        std::string line = lines[index];
        if (line.find_first_not_of(" \t\n\r") == std::string::npos) {
            index++;
            continue;
        }
        std::string trimmed = ConstCompiler::trim(line);

        if (target_brace_level > 0) {
            std::string closing_braces(target_brace_level, '}');
            if (trimmed.rfind(closing_braces, 0) == 0) {
                index++;
                break;
            }
        }

        if (FunctionBlockCompiler::try_parse_and_emit(
                lines, index, writer, const_compiler,
                &WikiCompilerEngine::parse_block, last_error_)) {
            if (!last_error_.empty()) {
                return false;
            }
            if (!const_compiler.get_last_error().empty()) {
                last_error_ = const_compiler.get_last_error();
                return false;
            }
            continue;
        }
        if (!last_error_.empty()) {
            return false;
        }
        if (!const_compiler.get_last_error().empty()) {
            last_error_ = const_compiler.get_last_error();
            return false;
        }

        if (const_compiler.functions().try_parse_return(lines, index, writer)) {
            continue;
        }
        if (!const_compiler.get_last_error().empty()) {
            last_error_ = const_compiler.get_last_error();
            return false;
        }

        if (try_parse_accordion(lines, index, target_brace_level, writer, const_compiler)) {
            if (!last_error_.empty()) {
                return false;
            }
            if (!const_compiler.get_last_error().empty()) {
                last_error_ = const_compiler.get_last_error();
                return false;
            }
            continue;
        }
        if (!last_error_.empty()) {
            return false;
        }

        if (const_compiler.try_parse_const(lines, index, writer)) {
            continue;
        }
        if (!const_compiler.get_last_error().empty()) {
            last_error_ = const_compiler.get_last_error();
            return false;
        }

        if (const_compiler.try_parse_let(lines, index, writer)) {
            continue;
        }
        if (!const_compiler.get_last_error().empty()) {
            last_error_ = const_compiler.get_last_error();
            return false;
        }

        if (const_compiler.try_parse_reassign(lines, index, writer)) {
            continue;
        }
        if (!const_compiler.get_last_error().empty()) {
            last_error_ = const_compiler.get_last_error();
            return false;
        }

        parse_line(trimmed, writer, const_compiler.functions().current_scope());
        index++;
    }
    return true;
}

bool WikiCompilerEngine::try_parse_accordion(
    const std::vector<std::string>& lines,
    int& index,
    int target_brace_level,
    BytecodeEmitter& writer,
    ConstCompiler& const_compiler
) {
    (void)target_brace_level;
    static std::regex accordion_start_regex(R"(^#accordion\((.*)\)(\{\{+)\s*$)");
    std::string trimmed = ConstCompiler::trim(lines[index]);
    std::smatch match;

    if (!std::regex_search(trimmed, match, accordion_start_regex)) {
        return false;
    }

    std::string raw_args = match[1].str();
    std::string braces = match[2].str();
    int brace_level = static_cast<int>(braces.length());

    auto args = ConstCompiler::split_top_level_args(raw_args);
    std::string raw_title = args.size() > 0 ? ConstCompiler::trim(args[0]) : "";

    int heading_level = 0;
    if (args.size() > 1) {
        std::string level_arg = ConstCompiler::trim(args[1]);
        if (level_arg == "*") heading_level = 1;
        else if (level_arg == "**") heading_level = 2;
        else if (level_arg == "***") heading_level = 3;
    }

    bool is_open = true;
    if (args.size() > 2) {
        std::string state_arg = ConstCompiler::trim(args[2]);
        if (str_case_insensitive_equals(state_arg, "close")) is_open = false;
        else if (str_case_insensitive_equals(state_arg, "open")) is_open = true;
    }

    index++;

    BytecodeEmitter children_writer;
    if (!parse_block(lines, index, brace_level, children_writer, const_compiler)) {
        if (!const_compiler.get_last_error().empty()) {
            last_error_ = const_compiler.get_last_error();
        } else if (last_error_.empty()) {
            last_error_ = "Failed to parse inside #accordion block";
        }
        return false;
    }

    writer.write_byte(static_cast<uint8_t>(OpCode::Accordion));
    writer.write_byte(static_cast<uint8_t>(brace_level));
    writer.write_byte(static_cast<uint8_t>(heading_level));
    writer.write_byte(is_open ? 1 : 0);

    BytecodeEmitter title_writer;
    InlineParser::parse_inline_recursive(raw_title, title_writer, const_compiler.functions().current_scope());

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

void WikiCompilerEngine::parse_line(
    std::string trimmed,
    BytecodeEmitter& writer,
    const std::shared_ptr<VariableScope>& scope
) {
    int heading_level = 0;
    if (trimmed.rfind("***", 0) == 0) {
        heading_level = 3;
        trimmed = ConstCompiler::trim(trimmed.substr(3));
    } else if (trimmed.rfind("**", 0) == 0) {
        heading_level = 2;
        trimmed = ConstCompiler::trim(trimmed.substr(2));
    } else if (!trimmed.empty() && trimmed[0] == '*') {
        heading_level = 1;
        trimmed = ConstCompiler::trim(trimmed.substr(1));
    }

    std::string anchor_name = "";
    static std::regex anchor_regex(R"(\[#([a-zA-Z0-9_-]+)\]\s*$)");
    std::smatch anchor_match;
    if (std::regex_search(trimmed, anchor_match, anchor_regex)) {
        anchor_name = anchor_match[1].str();
        trimmed = ConstCompiler::trim(trimmed.substr(0, anchor_match.position()));
    }

    AlignType* align_type = nullptr;
    AlignType a_val;
    if (str_case_insensitive_starts_with(trimmed, "CENTER:")) {
        a_val = AlignType::Center; align_type = &a_val; trimmed = ConstCompiler::trim(trimmed.substr(7));
    } else if (str_case_insensitive_starts_with(trimmed, "RIGHT:")) {
        a_val = AlignType::Right; align_type = &a_val; trimmed = ConstCompiler::trim(trimmed.substr(6));
    } else if (str_case_insensitive_starts_with(trimmed, "LEFT:")) {
        a_val = AlignType::Left; align_type = &a_val; trimmed = ConstCompiler::trim(trimmed.substr(5));
    }

    if (align_type) {
        writer.write_byte(static_cast<uint8_t>(*align_type == AlignType::Center ? OpCode::CenterAlign : *align_type == AlignType::Right ? OpCode::RightAlign : OpCode::LeftAlign));
    }

    if (heading_level > 0) {
        uint8_t h_op = (heading_level == 1) ? 0x09 : (heading_level == 2) ? 0x0A : 0x0B;
        writer.write_byte(h_op);
        writer.write_raw_string(anchor_name);
    }

    InlineParser::parse_inline_recursive(trimmed, writer, scope);
}

bool WikiCompilerEngine::str_case_insensitive_equals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    return std::equal(a.begin(), a.end(), b.begin(), [](unsigned char c1, unsigned char c2) {
        return std::tolower(c1) == std::tolower(c2);
    });
}

bool WikiCompilerEngine::str_case_insensitive_starts_with(const std::string& str, const std::string& prefix) {
    if (str.size() < prefix.size()) return false;
    return str_case_insensitive_equals(str.substr(0, prefix.size()), prefix);
}