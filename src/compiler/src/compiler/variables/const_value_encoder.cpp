#include "const_value_encoder.h"
#include "const_syntax_utils.h"
#include "../inline_parser.h"
#include <cctype>
#include <cstring>
#include <cstdlib>
#include <cmath>

namespace {
    std::string to_lower_ascii(const std::string& s) {
        std::string out = s;
        for (char& c : out) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return out;
    }

    bool try_parse_double(const std::string& s, double& out) {
        if (s.empty()) return false;
        char* end_ptr = nullptr;
        out = std::strtod(s.c_str(), &end_ptr);
        if (end_ptr == s.c_str() || *end_ptr != '\0') return false;
        return std::isfinite(out);
    }

    void write_inline_payload(const std::string& val, BytecodeEmitter& writer) {
        BytecodeEmitter inline_buf;
        InlineParser::parse_inline_recursive(val, inline_buf);
        ConstValueEncoder::write_u16_le(writer, static_cast<uint16_t>(inline_buf.size()));
        for (size_t k = 0; k < inline_buf.size(); ++k) {
            writer.write_byte(inline_buf.data()[k]);
        }
    }
}

uint8_t ConstValueEncoder::primitive_type_to_code(const std::string& type_name) {
    std::string lower = to_lower_ascii(type_name);
    if (lower == "number") return 0x02;
    if (lower == "boolean" || lower == "bool") return 0x03;
    if (lower == "null") return 0x04;
    if (lower == "undefined") return 0x05;
    return 0x01;
}

void ConstValueEncoder::write_u16_le(BytecodeEmitter& writer, uint16_t v) {
    writer.write_byte(static_cast<uint8_t>(v & 0xFF));
    writer.write_byte(static_cast<uint8_t>((v >> 8) & 0xFF));
}

void ConstValueEncoder::write_u64_le(BytecodeEmitter& writer, uint64_t v) {
    for (int b = 0; b < 8; ++b) {
        writer.write_byte(static_cast<uint8_t>((v >> (b * 8)) & 0xFF));
    }
}

void ConstValueEncoder::encode_value(
    const std::string& raw_value,
    BytecodeEmitter& writer,
    bool force_primitive,
    const std::string& primitive_type_name
) {
    uint8_t type_code = primitive_type_to_code(primitive_type_name);
    std::string trimmed_check = ConstSyntaxUtils::trim(raw_value);
    if (raw_value.empty() && type_code != 0x04 && type_code != 0x05) return;

    if (!force_primitive && trimmed_check.size() >= 2 &&
        trimmed_check.front() == '[' && trimmed_check.back() == ']') {
        writer.write_byte(0x51);
        std::string inner = trimmed_check.substr(1, trimmed_check.size() - 2);
        auto elements = ConstSyntaxUtils::split_top_level_args(inner);

        write_u16_le(writer, static_cast<uint16_t>(elements.size()));
        for (const auto& elem : elements) {
            encode_value(elem, writer, false, "string");
        }
    }
    else if (!force_primitive && trimmed_check.size() >= 2 &&
             trimmed_check.front() == '{' && trimmed_check.back() == '}') {
        writer.write_byte(0x52);
        std::string inner = trimmed_check.substr(1, trimmed_check.size() - 2);
        auto fields = ConstSyntaxUtils::split_top_level_args(inner);

        BytecodeEmitter fields_buf;
        uint16_t valid_field_count = 0;

        for (const auto& field : fields) {
            size_t colon = field.find(':');
            if (colon != std::string::npos) {
                std::string key = ConstSyntaxUtils::trim(field.substr(0, colon));
                std::string fval = field.substr(colon + 1);
                if (key.empty() || fval.empty()) continue;

                fields_buf.write_raw_string(key);
                encode_value(fval, fields_buf, false, "string");
                valid_field_count++;
            }
        }

        write_u16_le(writer, valid_field_count);
        for (size_t k = 0; k < fields_buf.size(); ++k) {
            writer.write_byte(fields_buf.data()[k]);
        }
    }
    else {
        if (type_code == 0x02) {
            double num = 0.0;
            if (try_parse_double(trimmed_check, num)) {
                writer.write_byte(0x53);
                writer.write_byte(0x02);
                uint64_t bits = 0;
                std::memcpy(&bits, &num, sizeof(bits));
                write_u64_le(writer, bits);
            } else {
                writer.write_byte(0x53);
                writer.write_byte(0x01);
                write_inline_payload(raw_value, writer);
            }
        }
        else if (type_code == 0x03) {
            writer.write_byte(0x53);
            writer.write_byte(0x03);
            uint8_t b = (to_lower_ascii(trimmed_check) == "true") ? 1 : 0;
            writer.write_byte(b);
        }
        else if (type_code == 0x04 || type_code == 0x05) {
            writer.write_byte(0x53);
            writer.write_byte(type_code);
        }
        else {
            writer.write_byte(0x53);
            writer.write_byte(0x01);
            write_inline_payload(raw_value, writer);
        }
    }
}