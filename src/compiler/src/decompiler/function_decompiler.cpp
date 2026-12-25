#include "function_decompiler.h"
#include "bytecode_reader.h"
#include "decompiler_engine.h"
#include <vector>

void FunctionDecompiler::decompile_function_decl(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output,
    size_t end_offset
) {
    if (end_offset == 0 || end_offset > size) end_offset = size;

    std::string func_name = BytecodeReader::read_length_and_string(data, size, offset);
    if (func_name.empty() && offset > end_offset) {
        offset = end_offset;
        return;
    }

    uint16_t param_count = 0;
    if (!BytecodeReader::read_u16_le(data, size, offset, param_count)) {
        offset = end_offset;
        return;
    }

    std::vector<std::string> params;
    params.reserve(param_count);
    for (uint16_t i = 0; i < param_count && offset < end_offset; ++i) {
        params.push_back(BytecodeReader::read_length_and_string(data, size, offset));
    }

    if (!BytecodeReader::can_read(data, size, offset, 4) || offset + 4 > end_offset) {
        offset = end_offset;
        return;
    }

    uint32_t body_size =
        static_cast<uint32_t>(data[offset]) |
        (static_cast<uint32_t>(data[offset + 1]) << 8) |
        (static_cast<uint32_t>(data[offset + 2]) << 16) |
        (static_cast<uint32_t>(data[offset + 3]) << 24);
    offset += 4;

    size_t body_end = BytecodeReader::can_read(data, size, offset, body_size)
        ? (offset + body_size)
        : size;
    if (body_end > end_offset) {
        body_end = end_offset;
    }

    output += "#function(" + func_name;
    for (const auto& p : params) {
        output += ", " + p;
    }
    output += "){{\n";

    std::string body_out;
    WikiDecompilerEngine::parse_bytecode_recursive(data, size, offset, body_out, body_end);
    offset = body_end;

    output += body_out;
    output += "}}\n";
}

void FunctionDecompiler::decompile_return_stmt(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output
) {
    std::string target = BytecodeReader::read_length_and_string(data, size, offset);
    output += "#return(" + target + ");\n";
}

void FunctionDecompiler::decompile_function_call(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output
) {
    std::string func_name = BytecodeReader::read_length_and_string(data, size, offset);

    uint16_t arg_count = 0;
    if (!BytecodeReader::read_u16_le(data, size, offset, arg_count)) {
        return;
    }

    output += "&func-call(" + func_name;
    for (uint16_t i = 0; i < arg_count && offset < size; ++i) {
        std::string arg = BytecodeReader::read_length_and_string(data, size, offset);
        output += ", " + arg;
    }
    output += ");";
}