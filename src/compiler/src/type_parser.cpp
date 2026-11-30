#include "type_parser.h"
#include <algorithm>
#include <sstream>
#include <regex>

std::string TypeParser::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

std::shared_ptr<TypeInfo> TypeParser::parse_type(const std::string& type_str) {
    size_t index = 0;
    std::string cleaned = trim(type_str);
    return parse_type_internal(cleaned, index);
}

std::shared_ptr<TypeInfo> TypeParser::parse_type_internal(const std::string& str, size_t& index) {
    while (index < str.size() && (str[index] == ' ' || str[index] == '\t')) {
        index++;
    }
    if (index >= str.size()) return nullptr;

    auto type_info = std::make_shared<TypeInfo>();

    if (str[index] == '{') {
        type_info->kind = TypeKind::Object;
        index++;
        
        while (index < str.size()) {
            while (index < str.size() && (str[index] == ' ' || str[index] == '\t' || str[index] == '\n' || str[index] == '\r')) index++;
            if (index < str.size() && str[index] == '}') {
                index++;
                break;
            }

            size_t key_start = index;
            while (index < str.size() && str[index] != ':' && str[index] != '}') index++;
            std::string key = trim(str.substr(key_start, index - key_start));

            if (index < str.size() && str[index] == ':') {
                index++;
                auto field_type = parse_type_internal(str, index);
                type_info->object_fields[key] = field_type;
            }

            while (index < str.size() && (str[index] == ' ' || str[index] == '\t' || str[index] == ',')) index++;
        }
    } 
    else {
        size_t start = index;
        while (index < str.size() && str[index] != '[' && str[index] != '|' && str[index] != '}' && str[index] != ',') {
            index++;
        }
        std::string token = trim(str.substr(start, index - start));
        
        type_info->kind = TypeKind::Primitive;
        type_info->name = token;
    }

    while (index + 1 < str.size() && str[index] == '[' && str[index + 1] == ']') {
        index += 2;
        auto array_type = std::make_shared<TypeInfo>();
        array_type->kind = TypeKind::Array;
        array_type->element_type = type_info;
        type_info = array_type;
    }

    while (index < str.size() && str[index] == '|') {
        index++;
        auto next_type = parse_type_internal(str, index);
        
        if (type_info->kind != TypeKind::Union) {
            auto union_type = std::make_shared<TypeInfo>();
            union_type->kind = TypeKind::Union;
            union_type->union_types.push_back(type_info);
            union_type->union_types.push_back(next_type);
            type_info = union_type;
        } else {
            type_info->union_types.push_back(next_type);
        }
    }

    return type_info;
}

static std::vector<std::string> split_elements(const std::string& input) {
    std::vector<std::string> result;
    int paren_depth = 0;
    int brace_depth = 0;
    int bracket_depth = 0;
    size_t start = 0;

    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (c == '(') paren_depth++;
        else if (c == ')') paren_depth--;
        else if (c == '{') brace_depth++;
        else if (c == '}') brace_depth--;
        else if (c == '[') bracket_depth++;
        else if (c == ']') bracket_depth--;
        else if (c == ',' && paren_depth == 0 && brace_depth == 0 && bracket_depth == 0) {
            result.push_back(input.substr(start, i - start));
            start = i + 1;
        }
    }
    result.push_back(input.substr(start));
    return result;
}

bool TypeParser::validate_value_against_type(const std::string& raw_value, std::shared_ptr<TypeInfo> expected_type) {
    if (!expected_type) return false;
    std::string val = trim(raw_value);

    switch (expected_type->kind) {
        case TypeKind::Primitive: {
            std::string tName = expected_type->name;
            if (tName == "string") {
                return true;
            } else if (tName == "boolean") {
                return (val == "true" || val == "false");
            } else if (tName == "null") {
                return (val == "null");
            } else if (tName == "undefined") {
                return (val == "undefined");
            } else {
                try {
                    size_t idx = 0;
                    std::stoll(val, &idx);
                    return idx == val.size();
                } catch (...) {
                    return false;
                }
            }
            break;
        }
        case TypeKind::Array: {
            if (val.front() != '[' || val.back() != ']') return false;
            std::string inner = val.substr(1, val.size() - 2);
            if (trim(inner).empty()) return true;

            auto elems = split_elements(inner);
            for (const auto& elem : elems) {
                if (!validate_value_against_type(elem, expected_type->element_type)) {
                    return false;
                }
            }
            return true;
        }
        case TypeKind::Object: {
            if (val.front() != '{' || val.back() != '}') return false;
            std::string inner = val.substr(1, val.size() - 2);
            if (trim(inner).empty()) return expected_type->object_fields.empty();

            auto fields = split_elements(inner);
            std::map<std::string, std::string> field_map;
            for (const auto& field : fields) {
                size_t colon = field.find(':');
                if (colon == std::string::npos) return false;
                std::string key = trim(field.substr(0, colon));
                std::string fval = trim(field.substr(colon + 1));
                field_map[key] = fval;
            }

            for (const auto& pair : expected_type->object_fields) {
                const std::string& k = pair.first;
                auto fType = pair.second;
                if (field_map.find(k) == field_map.end()) {
                    return false;
                }
                if (!validate_value_against_type(field_map[k], fType)) {
                    return false;
                }
            }
            return true;
        }
        case TypeKind::Union: {
            for (const auto& uType : expected_type->union_types) {
                if (validate_value_against_type(raw_value, uType)) {
                    return true;
                }
            }
            return false;
        }
    }
    return false;
}