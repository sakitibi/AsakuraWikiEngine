#include "inline_func_call_parser.h"
#include "inline_syntax_utils.h"
#include "variables/encoded_type_writer.h"
#include "../../../shared_include/opcode.h"
#include <vector>
#include <cstdint>

bool InlineFuncCallParser::try_parse_and_emit(
    const std::string& input,
    size_t amp_pos,
    size_t paren_start,
    BytecodeEmitter& writer,
    size_t& next_index_out,
    const std::shared_ptr<VariableScope>& scope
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

    std::vector<std::string> trimmed_args;
    std::vector<std::shared_ptr<TypeInfo>> arg_types;
    trimmed_args.reserve(raw_args.size() - 1);
    arg_types.reserve(raw_args.size() - 1);

    for (size_t a = 1; a < raw_args.size(); ++a) {
        std::string arg_str = InlineSyntaxUtils::trim(raw_args[a]);
        trimmed_args.push_back(arg_str);
        arg_types.push_back(scope ? scope->resolve_target_type(arg_str) : nullptr);
    }

    writer.write_byte(static_cast<uint8_t>(OpCode::FunctionCall));
    writer.write_raw_string(func_name);

    uint16_t arg_count = static_cast<uint16_t>(trimmed_args.size());
    writer.write_byte(static_cast<uint8_t>(arg_count & 0xFF));
    writer.write_byte(static_cast<uint8_t>((arg_count >> 8) & 0xFF));

    for (size_t i = 0; i < trimmed_args.size(); ++i) {
        writer.write_raw_string(trimmed_args[i]);
        EncodedTypeWriter::write_encoded_type(writer, arg_types[i], "string");
    }

    next_index_out = paren_end + 2;
    return true;
}