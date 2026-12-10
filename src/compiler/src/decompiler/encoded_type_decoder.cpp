#include "encoded_type_decoder.h"
#include "bytecode_reader.h"

namespace {
    constexpr uint8_t TYPE_CODE_EXTENDED_NAME = 0xFE;
    constexpr uint8_t TYPE_TAG_INDEX_SIG = 0x54;
}

std::string EncodedTypeDecoder::primitive_code_to_name(uint8_t code) {
    switch (code) {
        case 0x02: return "number";
        case 0x03: return "boolean";
        case 0x04: return "null";
        case 0x05: return "undefined";
        case 0x01:
        default:   return "string";
    }
}

std::string EncodedTypeDecoder::decode_type(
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
            key_type = decode_type(data, size, offset, k_code);
        }
        uint8_t v_code = 0x01;
        if (BytecodeReader::read_u8(data, size, offset, v_code)) {
            val_type = decode_type(data, size, offset, v_code);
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
                elem_type = decode_type(data, size, offset, child_code);
            }
            for (uint16_t i = 1; i < count && offset < size; ++i) {
                uint8_t extra_code = 0x01;
                if (!BytecodeReader::read_u8(data, size, offset, extra_code)) break;
                (void)decode_type(data, size, offset, extra_code);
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
                field_type = decode_type(data, size, offset, field_code);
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

std::string EncodedTypeDecoder::read_const_decl_type(
    const uint8_t* data,
    size_t size,
    size_t& offset
) {
    uint8_t type_code = 0x01;
    if (!BytecodeReader::read_u8(data, size, offset, type_code)) {
        return "string";
    }
    return decode_type(data, size, offset, type_code);
}