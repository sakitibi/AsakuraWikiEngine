#include "type_parser.h"

std::string TypeParser::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

std::vector<std::string> TypeParser::split_elements(const std::string& input) {
    std::vector<std::string> result;
    int paren_depth = 0;
    int brace_depth = 0;
    int bracket_depth = 0;
    size_t start = 0;

    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (c == '(') paren_depth++;
        else if (c == ')') {
            if (paren_depth > 0) paren_depth--;
        }
        else if (c == '{') brace_depth++;
        else if (c == '}') {
            if (brace_depth > 0) brace_depth--;
        }
        else if (c == '[') bracket_depth++;
        else if (c == ']') {
            if (bracket_depth > 0) bracket_depth--;
        }
        else if (c == ',' && paren_depth == 0 && brace_depth == 0 && bracket_depth == 0) {
            result.push_back(input.substr(start, i - start));
            start = i + 1;
        }
    }
    result.push_back(input.substr(start));
    return result;
}

std::shared_ptr<TypeInfo> TypeParser::parse_type(const std::string& type_str) {
    size_t index = 0;
    std::string cleaned = trim(type_str);
    return parse_type_internal(cleaned, index);
}

std::shared_ptr<TypeInfo> TypeParser::parse_type_internal(const std::string& str, size_t& index) {
    while (index < str.size() && (str[index] == ' ' || str[index] == '\t' || str[index] == '\n' || str[index] == '\r')) {
        index++;
    }
    if (index >= str.size()) return nullptr;

    auto type_info = std::make_shared<TypeInfo>();

    if (str[index] == '{') {
        type_info->type = Type::Object;
        index++;

        while (index < str.size()) {
            while (index < str.size() && (str[index] == ' ' || str[index] == '\t' || str[index] == '\n' || str[index] == '\r')) index++;
            if (index < str.size() && str[index] == '}') {
                index++;
                break;
            }

            size_t key_start = index;
            int bracket_depth = 0;
            int brace_depth = 0;
            while (index < str.size()) {
                char c = str[index];
                if (c == '[') bracket_depth++;
                else if (c == ']') {
                    if (bracket_depth > 0) bracket_depth--;
                }
                else if (c == '{') brace_depth++;
                else if (c == '}') {
                    if (brace_depth > 0) brace_depth--;
                }

                if (bracket_depth == 0 && brace_depth == 0 && (c == ':' || c == '}')) {
                    break;
                }
                index++;
            }

            std::string key_token = trim(str.substr(key_start, index - key_start));

            if (index < str.size() && str[index] == ':') {
                index++;
                auto field_type = parse_type_internal(str, index);

                if (!key_token.empty() && key_token.front() == '[' && key_token.back() == ']') {
                    std::string inner_sig = trim(key_token.substr(1, key_token.size() - 2));
                    size_t sig_colon = inner_sig.find(':');
                    std::string key_type_str = (sig_colon != std::string::npos)
                        ? trim(inner_sig.substr(sig_colon + 1))
                        : "string";

                    auto parsed_key_type = parse_type(key_type_str);
                    if (parsed_key_type && parsed_key_type->type == Type::Primitive) {
                        type_info->index_key_type = parsed_key_type;
                        type_info->index_value_type = field_type;
                    }
                } else if (!key_token.empty()) {
                    type_info->object_fields[key_token] = field_type;
                    bool already_recorded = false;
                    for (const auto& existing : type_info->object_field_order) {
                        if (existing == key_token) {
                            already_recorded = true;
                            break;
                        }
                    }
                    if (!already_recorded) {
                        type_info->object_field_order.push_back(key_token);
                    }
                }
            }

            while (index < str.size() && (str[index] == ' ' || str[index] == '\t' || str[index] == '\n' || str[index] == '\r' || str[index] == ',')) index++;
        }
    }
    else {
        size_t start = index;
        while (index < str.size() && str[index] != '[' && str[index] != '|' && str[index] != '}' && str[index] != ',') {
            index++;
        }
        std::string token = trim(str.substr(start, index - start));

        type_info->type = Type::Primitive;
        type_info->name = token;
    }

    while (index + 1 < str.size() && str[index] == '[' && str[index + 1] == ']') {
        index += 2;
        auto array_type = std::make_shared<TypeInfo>();
        array_type->type = Type::Array;
        array_type->element_type = type_info;
        type_info = array_type;
    }

    while (index < str.size() && str[index] == '|') {
        index++;
        auto next_type = parse_type_internal(str, index);

        if (type_info->type != Type::Union) {
            auto union_type = std::make_shared<TypeInfo>();
            union_type->type = Type::Union;
            union_type->union_types.push_back(type_info);
            union_type->union_types.push_back(next_type);
            type_info = union_type;
        } else {
            type_info->union_types.push_back(next_type);
        }
    }

    return type_info;
}