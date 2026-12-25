#include "encoded_type_writer.h"
#include "const_syntax_utils.h"
#include "const_value_encoder.h"
#include <cctype>

namespace {
    constexpr uint8_t TYPE_TAG_INDEX_SIG = 0x54;
}

bool EncodedTypeWriter::is_basic_primitive_type_name(const std::string& type_name) {
    std::string lower;
    lower.reserve(type_name.size());
    for (char c : type_name) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return lower == "string" ||
           lower == "number" ||
           lower == "boolean" || lower == "bool" ||
           lower == "null" ||
           lower == "undefined";
}

std::string EncodedTypeWriter::wrap_value_for_validation(
    const std::string& raw_value,
    const std::shared_ptr<TypeInfo>& expected_type
) {
    if (!expected_type) return raw_value;
    std::string trimmed = ConstSyntaxUtils::trim(raw_value);

    if (expected_type->type == Type::Object) {
        if (trimmed.size() >= 2 && trimmed.front() == '{' && trimmed.back() == '}') {
            return raw_value;
        }
        return "{" + raw_value + "}";
    }
    if (expected_type->type == Type::Array) {
        if (trimmed.size() >= 2 && trimmed.front() == '[' && trimmed.back() == ']') {
            return raw_value;
        }
        return "[" + raw_value + "]";
    }
    return raw_value;
}

void EncodedTypeWriter::write_encoded_type(
    BytecodeEmitter& writer,
    const std::shared_ptr<TypeInfo>& type_info,
    const std::string& fallback_name
) {
    if (!type_info) {
        writer.write_byte(0x53);
        writer.write_byte(ConstValueEncoder::primitive_type_to_code(fallback_name));
        return;
    }

    switch (type_info->type) {
        case Type::Object: {
            bool has_index_sig = (type_info->index_value_type != nullptr);

            if (type_info->object_fields.empty() && has_index_sig) {
                writer.write_byte(TYPE_TAG_INDEX_SIG);
                write_encoded_type(writer, type_info->index_key_type, "string");
                write_encoded_type(writer, type_info->index_value_type, "string");
                break;
            }

            writer.write_byte(0x52);
            uint16_t field_count = static_cast<uint16_t>(type_info->object_fields.size());
            ConstValueEncoder::write_u16_le(writer, field_count);

            if (!type_info->object_field_order.empty()) {
                for (const auto& field_name : type_info->object_field_order) {
                    auto it = type_info->object_fields.find(field_name);
                    if (it != type_info->object_fields.end()) {
                        writer.write_raw_string(it->first);
                        write_encoded_type(writer, it->second, "string");
                    }
                }
                for (const auto& entry : type_info->object_fields) {
                    bool already_written = false;
                    for (const auto& ordered_name : type_info->object_field_order) {
                        if (ordered_name == entry.first) {
                            already_written = true;
                            break;
                        }
                    }
                    if (!already_written) {
                        writer.write_raw_string(entry.first);
                        write_encoded_type(writer, entry.second, "string");
                    }
                }
            } else {
                for (const auto& entry : type_info->object_fields) {
                    writer.write_raw_string(entry.first);
                    write_encoded_type(writer, entry.second, "string");
                }
            }

            if (has_index_sig) {
                writer.write_byte(TYPE_TAG_INDEX_SIG);
                write_encoded_type(writer, type_info->index_key_type, "string");
                write_encoded_type(writer, type_info->index_value_type, "string");
            }
            break;
        }
        case Type::Array: {
            writer.write_byte(0x51);
            ConstValueEncoder::write_u16_le(writer, 1);
            write_encoded_type(writer, type_info->element_type, "string");
            break;
        }
        case Type::Primitive:
        default: {
            writer.write_byte(0x53);
            std::string tname = type_info->name.empty() ? fallback_name : type_info->name;
            writer.write_byte(ConstValueEncoder::primitive_type_to_code(tname));
            break;
        }
    }
}