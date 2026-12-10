#include "const_compiler.h"
#include "const_syntax_utils.h"
#include "const_value_encoder.h"
#include "type/type_parser.h"
#include "type/type_validator.h"
#include "../../../../shared_include/opcode.h"
#include <cctype>

namespace {
    constexpr uint8_t TYPE_TAG_INDEX_SIG = 0x54;

    bool is_basic_primitive_type_name(const std::string& type_name) {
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

    std::string wrap_value_for_validation(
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

    void write_encoded_type(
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
}

std::string ConstCompiler::trim(const std::string& str) {
    return ConstSyntaxUtils::trim(str);
}

std::vector<std::string> ConstCompiler::split_top_level_args(const std::string& input) {
    return ConstSyntaxUtils::split_top_level_args(input);
}

bool ConstCompiler::is_array_or_object_literal(const std::string& val) {
    return ConstSyntaxUtils::is_array_or_object_literal(val);
}

void ConstCompiler::parse_complex_value(
    const std::string& raw_value,
    BytecodeEmitter& writer,
    bool force_primitive,
    const std::string& primitive_type_name,
    const std::shared_ptr<TypeInfo>& expected_type
) {
    std::shared_ptr<TypeInfo> effective_type = expected_type
        ? expected_type
        : TypeParser::parse_type(primitive_type_name);
    ConstValueEncoder::encode_value(raw_value, writer, force_primitive, primitive_type_name, effective_type);
}

bool ConstCompiler::try_parse_const(const std::vector<std::string>& lines, int& index, BytecodeEmitter& writer) {
    ParsedConstStatement parsed;
    if (!ConstSyntaxUtils::parse_const_statement(lines[index], parsed)) {
        return false;
    }

    if (declared_constants.find(parsed.var_name) != declared_constants.end()) {
        index++;
        return true;
    }

    declared_constants.insert(parsed.var_name);
    index++;

    auto expected_type = TypeParser::parse_type(parsed.var_type_str);
    std::string value_for_validation = wrap_value_for_validation(parsed.raw_value, expected_type);
    bool type_matched = TypeValidator::validate_value_against_type(value_for_validation, expected_type);

    std::string actual_type_str = parsed.var_type_str;
    if (!type_matched) {
        actual_type_str = "string";
    }

    bool is_primitive_decl =
        (!expected_type || expected_type->type == Type::Primitive || !type_matched);
    std::string primitive_type_name =
        (expected_type && expected_type->type == Type::Primitive && type_matched && !expected_type->name.empty())
            ? expected_type->name
            : actual_type_str;

    std::shared_ptr<TypeInfo> pass_type = type_matched ? expected_type : nullptr;

    BytecodeEmitter value_writer;
    parse_complex_value(parsed.raw_value, value_writer, is_primitive_decl, primitive_type_name, pass_type);

    writer.write_byte(static_cast<uint8_t>(OpCode::ConstDecl));
    writer.write_raw_string(parsed.var_name);

    if (type_matched && expected_type && expected_type->type == Type::Primitive &&
        is_basic_primitive_type_name(actual_type_str)) {
        writer.write_byte(ConstValueEncoder::primitive_type_to_code(actual_type_str));
    } else {
        write_encoded_type(writer, type_matched ? expected_type : nullptr, actual_type_str);
    }

    ConstValueEncoder::write_u16_le(writer, static_cast<uint16_t>(value_writer.size()));
    for (size_t k = 0; k < value_writer.size(); ++k) {
        writer.write_byte(value_writer.data()[k]);
    }

    return true;
}