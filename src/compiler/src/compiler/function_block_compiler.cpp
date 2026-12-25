#include "function_block_compiler.h"
#include <cstdint>

bool FunctionBlockCompiler::try_parse_and_emit(
    const std::vector<std::string>& lines,
    int& index,
    BytecodeEmitter& writer,
    ConstCompiler& const_compiler,
    const BlockParserFn& parse_block_fn,
    std::string& error_out
) {
    ParsedFunctionHeader header;
    int brace_level = 0;
    BytecodeEmitter header_writer;

    if (!const_compiler.functions().try_parse_function_header(
            lines, index, header, brace_level, header_writer)) {
        return false;
    }

    BytecodeEmitter body_writer;
    bool body_ok = parse_block_fn(lines, index, brace_level, body_writer, const_compiler);

    const_compiler.functions().clear_function_return_type();
    const_compiler.functions().exit_scope();

    if (!body_ok) {
        if (!const_compiler.get_last_error().empty()) {
            error_out = const_compiler.get_last_error();
        } else if (error_out.empty()) {
            error_out = "Failed to compile function body: " + header.func_name;
        }
        return true;
    }

    for (size_t k = 0; k < header_writer.size(); ++k) {
        writer.write_byte(header_writer.data()[k]);
    }

    uint32_t body_size = static_cast<uint32_t>(body_writer.size());
    writer.write_byte(static_cast<uint8_t>(body_size & 0xFF));
    writer.write_byte(static_cast<uint8_t>((body_size >> 8) & 0xFF));
    writer.write_byte(static_cast<uint8_t>((body_size >> 16) & 0xFF));
    writer.write_byte(static_cast<uint8_t>((body_size >> 24) & 0xFF));

    for (size_t k = 0; k < body_writer.size(); ++k) {
        writer.write_byte(body_writer.data()[k]);
    }

    return true;
}