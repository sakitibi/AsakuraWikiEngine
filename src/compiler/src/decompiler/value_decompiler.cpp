#include "value_decompiler.h"
#include "bytecode_reader.h"
#include "inline_decompiler.h"
#include <sstream>
#include <cstring>
#include <cmath>

namespace {
    constexpr uint8_t TYPE_CODE_EXTENDED_NAME = 0xFE;
    constexpr uint8_t TYPE_TAG_INDEX_SIG = 0x54;

    std::string primitive_code_to_name(uint8_t code) {
        switch (code) {
            case 0x02: return "number";
            case 0x03: return "boolean";
            case 0x04: return "null";
            case 0x05: return "undefined";
            case 0x01:
            default:   return "string";
        }
    }

    std::string decode_encoded_type(
        const uint8_t* data,
        size_t size,
        size_t& offset,
        uint8_t first_code
    ) {
        if (first_code == TYPE_TAG_INDEX_SIG) {
            std::string key_type = "string";
            std::string val_type = "string";
            uint8_t k_code = 0x01;
            if (BytecodeReader::read_u8(data, size, offset, k_code)) {
                key_type = decode_encoded_type(data, size, offset, k_code);
            }
            uint8_t v_code = 0x01;
            if (BytecodeReader::read_u8(data, size, offset, v_code)) {
                val_type = decode_encoded_type(data, size, offset, v_code);
            }
            return "{[key: " + key_type + "]: " + val_type + "}";
        }

        if (first_code == 0x51) {
            uint16_t count = 0;
            if (!BytecodeReader::read_u16_le(data, size, offset, count)) {
                return "unknown[]";
            }
            std::string elem_type = "string";
            if (count > 0 && offset < size) {
                uint8_t child_code = 0x01;
                if (BytecodeReader::read_u8(data, size, offset, child_code)) {
                    elem_type = decode_encoded_type(data, size, offset, child_code);
                }
                for (uint16_t i = 1; i < count && offset < size; ++i) {
                    uint8_t extra_code = 0x01;
                    if (!BytecodeReader::read_u8(data, size, offset, extra_code)) break;
                    (void)decode_encoded_type(data, size, offset, extra_code);
                }
            }
            return elem_type + "[]";
        }

        if (first_code == 0x52) {
            uint16_t count = 0;
            if (!BytecodeReader::read_u16_le(data, size, offset, count)) {
                return "{}";
            }
            std::string out = "{";
            for (uint16_t i = 0; i < count && offset < size; ++i) {
                if (i > 0) out += ", ";
                std::string field_name = BytecodeReader::read_length_and_string(data, size, offset);
                uint8_t field_code = 0x01;
                std::string field_type = "string";
                if (BytecodeReader::read_u8(data, size, offset, field_code)) {
                    field_type = decode_encoded_type(data, size, offset, field_code);
                }
                out += field_name + ": " + field_type;
            }
            out += "}";
            return out;
        }

        if (first_code == 0x53) {
            uint8_t prim_code = 0x01;
            if (!BytecodeReader::read_u8(data, size, offset, prim_code)) {
                return "string";
            }
            return primitive_code_to_name(prim_code);
        }

        if (first_code == TYPE_CODE_EXTENDED_NAME) {
            std::string ext_type = BytecodeReader::read_length_and_string(data, size, offset);
            return ext_type.empty() ? "string" : ext_type;
        }

        return primitive_code_to_name(first_code);
    }

    std::string read_const_decl_type(const uint8_t* data, size_t size, size_t& offset) {
        uint8_t type_code = 0x01;
        if (!BytecodeReader::read_u8(data, size, offset, type_code)) {
            return "string";
        }
        return decode_encoded_type(data, size, offset, type_code);
    }

    std::string format_decompiled_number(double d) {
        if (std::isfinite(d) && std::floor(d) == d && std::fabs(d) < 1e15) {
            std::ostringstream oss;
            oss << static_cast<long long>(d);
            return oss.str();
        }
        std::ostringstream oss;
        oss << d;
        return oss.str();
    }

    void decompile_primitive_0x53(
        const uint8_t* data,
        size_t size,
        size_t& offset,
        std::string& output,
        size_t end_offset
    ) {
        if (offset >= end_offset || !BytecodeReader::can_read(data, size, offset, 1)) return;

        uint8_t kind_code = 0;
        if (!BytecodeReader::read_u8(data, size, offset, kind_code)) return;

        if (kind_code == 0x02) {
            if (offset + 8 <= size && offset + 8 <= end_offset &&
                BytecodeReader::can_read(data, size, offset, 8)) {
                uint64_t bits = 0;
                for (int b = 0; b < 8; ++b) {
                    bits |= (static_cast<uint64_t>(data[offset + b]) << (b * 8));
                }
                offset += 8;
                double d = 0.0;
                std::memcpy(&d, &bits, sizeof(d));
                output += format_decompiled_number(d);
            } else {
                offset = (end_offset < size) ? end_offset : size;
            }
        }
        else if (kind_code == 0x03) {
            uint8_t b = 0;
            if (offset < end_offset && BytecodeReader::read_u8(data, size, offset, b)) {
                output += (b != 0) ? "true" : "false";
            } else {
                offset = (end_offset < size) ? end_offset : size;
            }
        }
        else if (kind_code == 0x04) {
            output += "null";
        }
        else if (kind_code == 0x05) {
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
}

void ValueDecompiler::decompile_complex_value(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output,
    size_t end_offset
) {
    if (offset >= end_offset || !BytecodeReader::can_read(data, size, offset, 1)) return;

    uint8_t marker = 0;
    if (!BytecodeReader::read_u8(data, size, offset, marker)) return;

    if (marker == 0x51) {
        uint16_t count = 0;
        if (!BytecodeReader::read_u16_le(data, size, offset, count)) return;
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
        if (!BytecodeReader::read_u16_le(data, size, offset, count)) return;
        if (offset > end_offset) return;

        output += "{";
        for (uint16_t i = 0; i < count && offset < end_offset && offset < size; ++i) {
            size_t before = offset;
            std::string key = BytecodeReader::read_length_and_string(data, size, offset);
            output += key + ": ";
            decompile_complex_value(data, size, offset, output, end_offset);
            if (offset <= before) break;
            if (i + 1 < count) output += ", ";
        }
        output += "}";
    }
    else if (marker == 0x53) {
        decompile_primitive_0x53(data, size, offset, output, end_offset);
    }
    else {
        offset--;
    }
}

void ValueDecompiler::decompile_const_decl(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output
) {
    std::string var_name = BytecodeReader::read_length_and_string(data, size, offset);
    std::string var_type = read_const_decl_type(data, size, offset);

    uint16_t val_size = 0;
    if (!BytecodeReader::read_u16_le(data, size, offset, val_size)) return;

    size_t val_end = BytecodeReader::can_read(data, size, offset, val_size) ? (offset + val_size) : size;
    std::string val_str = "";
    decompile_complex_value(data, size, offset, val_str, val_end);
    offset = val_end;

    output += "#const(" + var_name + ", " + var_type + "){" + val_str + "};\n";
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