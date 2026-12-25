#include "function_decompiler.h"
#include "bytecode_reader.h"
#include "decompiler_engine.h"
#include <vector>
#include <utility>

namespace {
    std::string primitive_code_to_name(uint8_t code) {
        switch (code) {
            case 0x01: return "string";
            case 0x02: return "number";
            case 0x03: return "boolean";
            case 0x04: return "null";
            case 0x05: return "undefined";
            default:   return "string";
        }
    }

    std::string read_encoded_type_string(
        const uint8_t* data,
        size_t size,
        size_t& offset,
        size_t end_offset
    );

    std::string read_index_signature_body(
        const uint8_t* data,
        size_t size,
        size_t& offset,
        size_t end_offset
    ) {
        std::string key_t = read_encoded_type_string(data, size, offset, end_offset);
        std::string val_t = read_encoded_type_string(data, size, offset, end_offset);
        return "[key: " + key_t + "]: " + val_t;
    }

    std::string read_encoded_type_string(
        const uint8_t* data,
        size_t size,
        size_t& offset,
        size_t end_offset
    ) {
        if (end_offset == 0 || end_offset > size) end_offset = size;
        uint8_t tag = 0;
        if (!BytecodeReader::read_u8(data, end_offset, offset, tag)) {
            return "string";
        }

        if (tag == 0x53) {
            uint8_t pcode = 0;
            if (!BytecodeReader::read_u8(data, end_offset, offset, pcode)) {
                return "string";
            }
            return primitive_code_to_name(pcode);
        }

        if (tag == 0x51) {
            uint16_t elem_count = 0;
            if (!BytecodeReader::read_u16_le(data, end_offset, offset, elem_count)) {
                return "string[]";
            }
            std::string elem_type = "string";
            for (uint16_t i = 0; i < elem_count && offset < end_offset; ++i) {
                std::string t = read_encoded_type_string(data, size, offset, end_offset);
                if (i == 0) elem_type = t;
            }
            return elem_type + "[]";
        }

        if (tag == 0x54) {
            return "{" + read_index_signature_body(data, size, offset, end_offset) + "}";
        }

        if (tag == 0x52) {
            uint16_t field_count = 0;
            if (!BytecodeReader::read_u16_le(data, end_offset, offset, field_count)) {
                return "{}";
            }
            std::vector<std::pair<std::string, std::string>> fields;
            fields.reserve(field_count);
            for (uint16_t i = 0; i < field_count && offset < end_offset; ++i) {
                std::string fname = BytecodeReader::read_length_and_string(data, end_offset, offset);
                std::string ftype = read_encoded_type_string(data, size, offset, end_offset);
                fields.emplace_back(std::move(fname), std::move(ftype));
            }

            std::string index_part;
            if (offset < end_offset && data[offset] == 0x54) {
                uint8_t idx_tag = 0;
                if (BytecodeReader::read_u8(data, end_offset, offset, idx_tag)) {
                    index_part = read_index_signature_body(data, size, offset, end_offset);
                }
            }

            std::string result = "{";
            for (size_t i = 0; i < fields.size(); ++i) {
                if (i > 0) result += ", ";
                result += fields[i].first + ": " + fields[i].second;
            }
            if (!index_part.empty()) {
                if (!fields.empty()) result += ", ";
                result += index_part;
            }
            result += "}";
            return result;
        }

        return "string";
    }
}

void FunctionDecompiler::decompile_function_decl(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output,
    size_t end_offset
) {
    if (end_offset == 0 || end_offset > size) end_offset = size;

    std::string func_name = BytecodeReader::read_length_and_string(data, end_offset, offset);
    if (offset >= end_offset) {
        offset = end_offset;
        return;
    }

    std::string return_type = read_encoded_type_string(data, size, offset, end_offset);
    if (offset >= end_offset) {
        offset = end_offset;
        return;
    }

    uint16_t param_count = 0;
    if (!BytecodeReader::read_u16_le(data, end_offset, offset, param_count)) {
        offset = end_offset;
        return;
    }

    std::vector<std::string> params;
    params.reserve(param_count);
    for (uint16_t i = 0; i < param_count && offset < end_offset; ++i) {
        std::string pname = BytecodeReader::read_length_and_string(data, end_offset, offset);
        std::string ptype = read_encoded_type_string(data, size, offset, end_offset);
        params.push_back(pname + ": " + ptype);
    }

    if (!BytecodeReader::can_read(data, end_offset, offset, 4)) {
        offset = end_offset;
        return;
    }

    uint32_t body_size =
        static_cast<uint32_t>(data[offset]) |
        (static_cast<uint32_t>(data[offset + 1]) << 8) |
        (static_cast<uint32_t>(data[offset + 2]) << 16) |
        (static_cast<uint32_t>(data[offset + 3]) << 24);
    offset += 4;

    size_t body_end = BytecodeReader::can_read(data, end_offset, offset, body_size)
        ? (offset + body_size)
        : end_offset;

    output += "#function(" + func_name + ", " + return_type;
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
    std::string& output,
    size_t end_offset
) {
    if (end_offset == 0 || end_offset > size) end_offset = size;

    std::string func_name = BytecodeReader::read_length_and_string(data, end_offset, offset);

    uint16_t arg_count = 0;
    if (!BytecodeReader::read_u16_le(data, end_offset, offset, arg_count)) {
        return;
    }

    output += "&func-call(" + func_name;
    for (uint16_t i = 0; i < arg_count && offset < end_offset; ++i) {
        std::string arg = BytecodeReader::read_length_and_string(data, end_offset, offset);
        std::string arg_type = read_encoded_type_string(data, size, offset, end_offset);
        (void)arg_type;
        output += ", " + arg;
    }
    output += ");";
}