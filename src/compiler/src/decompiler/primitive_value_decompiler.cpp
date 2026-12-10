#include "primitive_value_decompiler.h"
#include "bytecode_reader.h"
#include "inline_decompiler.h"
#include <sstream>
#include <cstring>
#include <cmath>

std::string PrimitiveValueDecompiler::format_number(double d) {
    if (std::isfinite(d) && std::floor(d) == d && std::fabs(d) < 1e15) {
        std::ostringstream oss;
        oss << static_cast<long long>(d);
        return oss.str();
    }
    std::ostringstream oss;
    oss << d;
    return oss.str();
}

void PrimitiveValueDecompiler::decompile_0x53(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output,
    size_t end_offset
) {
    if (offset >= end_offset || !BytecodeReader::can_read(data, size, offset, 1)) return;

    uint8_t type_code = 0;
    if (!BytecodeReader::read_u8(data, size, offset, type_code)) return;

    if (type_code == 0x02) {
        if (offset + 8 <= size && offset + 8 <= end_offset &&
            BytecodeReader::can_read(data, size, offset, 8)) {
            uint64_t bits = 0;
            for (int b = 0; b < 8; ++b) {
                bits |= (static_cast<uint64_t>(data[offset + b]) << (b * 8));
            }
            offset += 8;
            double d = 0.0;
            std::memcpy(&d, &bits, sizeof(d));
            output += format_number(d);
        } else {
            offset = (end_offset < size) ? end_offset : size;
        }
    }
    else if (type_code == 0x03) {
        uint8_t b = 0;
        if (offset < end_offset && BytecodeReader::read_u8(data, size, offset, b)) {
            output += (b != 0) ? "true" : "false";
        } else {
            offset = (end_offset < size) ? end_offset : size;
        }
    }
    else if (type_code == 0x04) {
        output += "null";
    }
    else if (type_code == 0x05) {
        output += "undefined";
    }
    else {
        uint16_t inline_size = 0;
        if (!BytecodeReader::read_u16_le(data, size, offset, inline_size)) return;

        size_t inline_end = offset + inline_size;
        if (inline_end > size) inline_end = size;
        if (inline_end > end_offset) inline_end = end_offset;

        while (offset < inline_end) {
            size_t before = offset;
            InlineDecompiler::parse_inline_bytecode(data, size, offset, output, inline_end);
            if (offset <= before) {
                offset = inline_end;
                break;
            }
        }
        offset = inline_end;
    }
}