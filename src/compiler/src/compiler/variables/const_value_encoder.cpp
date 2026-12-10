#include "const_value_encoder.h"
#include "const_syntax_utils.h"
#include "type/type_parser.h"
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

    std::shared_ptr<TypeInfo> unwrap_matching_type(
        const std::string& trimmed_val,
        const std::shared_ptr<TypeInfo>& type_info
    ) {
        if (!type_info) return nullptr;
        if (type_info->type != Type::Union) return type_info;

        for (const auto& branch : type_info->union_types) {
            if (!branch) continue;
            if (branch->type == Type::Array &&
                trimmed_val.size() >= 2 && trimmed_val.front() == '[' && trimmed_val.back() == ']') {
                return branch;
            }
            if (branch->type == Type::Object &&
                trimmed_val.size() >= 2 && trimmed_val.front() == '{' && trimmed_val.back() == '}') {
                return branch;
            }
            if (branch->type == Type::Primitive) {
                std::string lower = to_lower_ascii(branch->name);
                double d = 0.0;
                if (lower == "number" && try_parse_double(trimmed_val, d)) return branch;
                if ((lower == "boolean" || lower == "bool") &&
                    (to_lower_ascii(trimmed_val) == "true" || to_lower_ascii(trimmed_val) == "false")) {
                    return branch;
                }
                if (lower == "null" && to_lower_ascii(trimmed_val) == "null") return branch;
                if (lower == "undefined" && to_lower_ascii(trimmed_val) == "undefined") return branch;
            }
        }
        return type_info->union_types.empty() ? nullptr : type_info->union_types.front();
    }

    uint8_t infer_code_from_literal(const std::string& trimmed_val) {
        std::string lower_val = to_lower_ascii(trimmed_val);
        double num = 0.0;
        if (try_parse_double(trimmed_val, num)) return 0x02;
        if (lower_val == "true" || lower_val == "false") return 0x03;
        if (lower_val == "null") return 0x04;
        if (lower_val == "undefined") return 0x05;
        return 0x01;
    }

    uint8_t resolve_primitive_code_for_value(
        const std::string& trimmed_val,
        const std::string& primitive_type_name,
        const std::shared_ptr<TypeInfo>& resolved_type,
        bool type_explicitly_given
    ) {
        if (resolved_type && resolved_type->type == Type::Primitive && !resolved_type->name.empty()) {
            return ConstValueEncoder::primitive_type_to_code(resolved_type->name);
        }
        if (type_explicitly_given) {
            uint8_t code = ConstValueEncoder::primitive_type_to_code(primitive_type_name);
            if (code == 0x01 && to_lower_ascii(ConstSyntaxUtils::trim(primitive_type_name)) != "string") {
                return infer_code_from_literal(trimmed_val);
            }
            return code;
        }
        return infer_code_from_literal(trimmed_val);
    }

    bool has_single_outer_pair(const std::string& trimmed, char open_ch, char close_ch) {
        if (trimmed.size() < 2 || trimmed.front() != open_ch || trimmed.back() != close_ch) {
            return false;
        }
        int depth = 0;
        for (size_t i = 0; i < trimmed.size(); ++i) {
            if (trimmed[i] == open_ch) depth++;
            else if (trimmed[i] == close_ch) {
                depth--;
                if (depth == 0 && i + 1 < trimmed.size()) {
                    return false;
                }
                if (depth < 0) return false;
            }
        }
        return depth == 0;
    }

    std::string extract_array_inner(
        const std::string& trimmed_val,
        const std::shared_ptr<TypeInfo>& resolved_type,
        bool& is_array
    ) {
        if (has_single_outer_pair(trimmed_val, '[', ']')) {
            is_array = true;
            return trimmed_val.substr(1, trimmed_val.size() - 2);
        }
        if (resolved_type && resolved_type->type == Type::Array) {
            is_array = true;
            return trimmed_val;
        }
        is_array = false;
        return "";
    }

    std::string extract_object_inner(
        const std::string& trimmed_val,
        const std::shared_ptr<TypeInfo>& resolved_type,
        bool& is_object
    ) {
        if (has_single_outer_pair(trimmed_val, '{', '}')) {
            is_object = true;
            return trimmed_val.substr(1, trimmed_val.size() - 2);
        }
        if (resolved_type && resolved_type->type == Type::Object) {
            is_object = true;
            return trimmed_val;
        }
        is_object = false;
        return "";
    }
}

uint8_t ConstValueEncoder::primitive_type_to_code(const std::string& type_name) {
    std::string trimmed = ConstSyntaxUtils::trim(type_name);
    if (trimmed.size() >= 2 && trimmed.front() == '{' && trimmed.back() == '}') {
        trimmed = ConstSyntaxUtils::trim(trimmed.substr(1, trimmed.size() - 2));
    }
    if (trimmed.size() >= 2 && trimmed.front() == '[' && trimmed.back() == ']') {
        std::string inner = ConstSyntaxUtils::trim(trimmed.substr(1, trimmed.size() - 2));
        size_t colon = inner.find(':');
        if (colon != std::string::npos) {
            std::string val_type = ConstSyntaxUtils::trim(inner.substr(colon + 1));
            return primitive_type_to_code(val_type);
        }
    }

    std::string lower = to_lower_ascii(trimmed);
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
    const std::string& primitive_type_name,
    const std::shared_ptr<TypeInfo>& expected_type
) {
    std::string trimmed_check = ConstSyntaxUtils::trim(raw_value);
    std::shared_ptr<TypeInfo> resolved_type = unwrap_matching_type(trimmed_check, expected_type);

    bool has_explicit_type = (resolved_type != nullptr);
    uint8_t type_code = resolve_primitive_code_for_value(
        trimmed_check, primitive_type_name, resolved_type, has_explicit_type
    );

    if (raw_value.empty() && type_code != 0x04 && type_code != 0x05) return;

    bool is_array_lit = false;
    bool is_object_lit = false;
    std::string array_inner = extract_array_inner(trimmed_check, resolved_type, is_array_lit);
    std::string object_inner = extract_object_inner(trimmed_check, resolved_type, is_object_lit);

    bool treat_as_primitive = force_primitive ||
        (!is_array_lit && !is_object_lit && resolved_type && resolved_type->type == Type::Primitive);

    if (!treat_as_primitive && is_array_lit) {
        writer.write_byte(0x51);
        auto elements = ConstSyntaxUtils::split_top_level_args(array_inner);

        std::shared_ptr<TypeInfo> elem_type =
            (resolved_type && resolved_type->type == Type::Array) ? resolved_type->element_type : nullptr;
        std::string elem_type_name =
            (elem_type && elem_type->type == Type::Primitive && !elem_type->name.empty())
                ? elem_type->name
                : "string";

        write_u16_le(writer, static_cast<uint16_t>(elements.size()));
        for (const auto& elem : elements) {
            encode_value(elem, writer, false, elem_type_name, elem_type);
        }
    }
    else if (!treat_as_primitive && is_object_lit) {
        writer.write_byte(0x52);
        auto fields = ConstSyntaxUtils::split_top_level_args(object_inner);

        BytecodeEmitter fields_buf;
        uint16_t valid_field_count = 0;

        for (const auto& field : fields) {
            size_t colon = field.find(':');
            if (colon != std::string::npos) {
                std::string key = ConstSyntaxUtils::trim(field.substr(0, colon));
                std::string fval = field.substr(colon + 1);
                if (key.empty() || ConstSyntaxUtils::trim(fval).empty()) continue;

                std::shared_ptr<TypeInfo> field_type = nullptr;
                if (resolved_type && resolved_type->type == Type::Object) {
                    auto it = resolved_type->object_fields.find(key);
                    if (it != resolved_type->object_fields.end()) {
                        field_type = it->second;
                    } else if (resolved_type->index_value_type) {
                        field_type = resolved_type->index_value_type;
                    }
                }

                std::string field_type_name =
                    (field_type && field_type->type == Type::Primitive && !field_type->name.empty())
                        ? field_type->name
                        : "string";

                fields_buf.write_raw_string(key);
                encode_value(fval, fields_buf, false, field_type_name, field_type);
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