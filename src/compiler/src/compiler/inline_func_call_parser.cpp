#include "inline_func_call_parser.h"
#include "inline_syntax_utils.h"
#include "../../../shared_include/opcode.h"
#include <cstdint>

bool InlineFuncCallParser::try_parse_and_emit(
    const std::string& input,
    size_t amp_pos,
    size_t paren_start,
    BytecodeEmitter& writer,
    size_t& next_index_out
) {
    (void)amp_pos;
    size_t paren_end = InlineSyntaxUtils::find_matching_paren(input, paren_start);
    if (paren_end == std::string::npos || paren_end + 1 >= input.size() || input[paren_end + 1] != ';') {
        return false;
    }

    std::string args_part = input.substr(paren_start + 1, paren_end - paren_start - 1);
    auto raw_args = InlineSyntaxUtils::split_top_level_args(args_part);
    if (raw_args.empty()) {
        return false;
    }

    std::string func_name = InlineSyntaxUtils::trim(raw_args[0]);
    if (func_name.empty()) {
        return false;
    }

    writer.write_byte(static_cast<uint8_t>(OpCode::FunctionCall));
    writer.write_raw_string(func_name);

    uint16_t arg_count = static_cast<uint16_t>(raw_args.size() - 1);
    writer.write_byte(static_cast<uint8_t>(arg_count & 0xFF));
    writer.write_byte(static_cast<uint8_t>((arg_count >> 8) & 0xFF));

    for (size_t a = 1; a < raw_args.size(); ++a) {
        writer.write_raw_string(InlineSyntaxUtils::trim(raw_args[a]));
    }

    next_index_out = paren_end + 2;
    return true;
}