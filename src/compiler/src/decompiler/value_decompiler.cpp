#include "value_decompiler.h"
#include "encoded_type_decoder.h"
#include "primitive_value_decompiler.h"
#include "function_decompiler.h"
#include "bytecode_reader.h"
#include "../../../shared_include/opcode.h"

namespace {
    void decompile_decl_common(
        const uint8_t* data,
        size_t size,
        size_t& offset,
        std::string& output,
        const char* keyword
    ) {
        std::string var_name = BytecodeReader::read_length_and_string(data, size, offset);
        std::string var_type = EncodedTypeDecoder::read_const_decl_type(data, size, offset);

        uint16_t val_size = 0;
        if (!BytecodeReader::read_u16_le(data, size, offset, val_size)) return;

        size_t val_end = BytecodeReader::can_read(data, size, offset, val_size) ? (offset + val_size) : size;
        std::string val_str = "";
        ValueDecompiler::decompile_complex_value(data, size, offset, val_str, val_end);
        offset = val_end;

        output += std::string(keyword) + "(" + var_name + ", " + var_type + "){" + val_str + "};\n";
    }
}

void ValueDecompiler::decompile_complex_value(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output,
    size_t end_offset
) {
    if (end_offset == 0 || end_offset > size) end_offset = size;
    if (offset >= end_offset || !BytecodeReader::can_read(data, size, offset, 1)) return;

    uint8_t marker = 0;
    if (!BytecodeReader::read_u8(data, end_offset, offset, marker)) return;

    if (marker == 0x51) {
        uint16_t count = 0;
        if (!BytecodeReader::read_u16_le(data, end_offset, offset, count)) return;
        if (offset > end_offset) return;

        output += "[";
        for (uint16_t i = 0; i < count && offset < end_offset && offset < size; ++i) {
            size_t before = offset;
            decompile_complex_value(data, size, offset, output, end_offset);
            if (offset <= before) break;
            if (i + 1 < count) output += ", ";
        }
        output += "]";
    }
    else if (marker == 0x52) {
        uint16_t count = 0;
        if (!BytecodeReader::read_u16_le(data, end_offset, offset, count)) return;
        if (offset > end_offset) return;

        output += "{";
        for (uint16_t i = 0; i < count && offset < end_offset && offset < size; ++i) {
            size_t before = offset;
            std::string key = BytecodeReader::read_length_and_string(data, end_offset, offset);
            output += key + ": ";
            decompile_complex_value(data, size, offset, output, end_offset);
            if (offset <= before) break;
            if (i + 1 < count) output += ", ";
        }
        output += "}";
    }
    else if (marker == 0x53) {
        PrimitiveValueDecompiler::decompile_0x53(data, size, offset, output, end_offset);
    }
    else if (marker == static_cast<uint8_t>(OpCode::VarUse)) {
        ValueDecompiler::decompile_var_use(data, size, offset, output);
    }
    else if (marker == static_cast<uint8_t>(OpCode::FunctionCall)) {
        FunctionDecompiler::decompile_function_call(data, size, offset, output, end_offset);
    }
    else {
        if (offset > 0) offset--;
    }
}

void ValueDecompiler::decompile_const_decl(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output
) {
    decompile_decl_common(data, size, offset, output, "#const");
}

void ValueDecompiler::decompile_var_use(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output
) {
    std::string var_name = BytecodeReader::read_length_and_string(data, size, offset);
    std::string var_path = BytecodeReader::read_length_and_string(data, size, offset);

    output += "&var-use(" + var_name;
    if (!var_path.empty()) {
        output += ", " + var_path;
    }
    output += ");";
}

void ValueDecompiler::decompile_let_decl(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output
) {
    decompile_decl_common(data, size, offset, output, "#let");
}

void ValueDecompiler::decompile_reassign(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output
) {
    std::string var_name = BytecodeReader::read_length_and_string(data, size, offset);

    uint16_t val_size = 0;
    if (!BytecodeReader::read_u16_le(data, size, offset, val_size)) return;

    size_t val_end = BytecodeReader::can_read(data, size, offset, val_size) ? (offset + val_size) : size;
    std::string val_str = "";
    decompile_complex_value(data, size, offset, val_str, val_end);
    offset = val_end;

    output += "#reassign(" + var_name + "){" + val_str + "};\n";
}