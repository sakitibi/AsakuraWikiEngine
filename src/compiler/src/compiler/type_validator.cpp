#include "type_validator.h"
#include "type_parser.h"
#include <map>

bool TypeValidator::validate_key_against_type(const std::string& key, std::shared_ptr<TypeInfo> key_type) {
    if (!key_type || key_type->kind != TypeKind::Primitive) return false;
    const std::string& tName = key_type->name;
    if (tName == "string") {
        return true;
    } else if (tName == "boolean") {
        return (key == "true" || key == "false");
    } else {
        try {
            size_t idx = 0;
            std::stoll(key, &idx);
            return idx == key.size();
        } catch (...) {
            return false;
        }
    }
}

bool TypeValidator::validate_value_against_type(const std::string& raw_value, std::shared_ptr<TypeInfo> expected_type) {
    if (!expected_type) return false;
    std::string val = TypeParser::trim(raw_value);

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
        }
        case TypeKind::Array: {
            if (val.size() < 2 || val.front() != '[' || val.back() != ']') return false;
            std::string inner = val.substr(1, val.size() - 2);
            if (TypeParser::trim(inner).empty()) return true;

            auto elems = TypeParser::split_elements(inner);
            for (const auto& elem : elems) {
                if (!validate_value_against_type(elem, expected_type->element_type)) {
                    return false;
                }
            }
            return true;
        }
        case TypeKind::Object: {
            if (val.size() < 2 || val.front() != '{' || val.back() != '}') return false;
            std::string inner = val.substr(1, val.size() - 2);
            if (TypeParser::trim(inner).empty()) return expected_type->object_fields.empty();

            auto fields = TypeParser::split_elements(inner);
            std::map<std::string, std::string> field_map;
            for (const auto& field : fields) {
                size_t colon = field.find(':');
                if (colon == std::string::npos) return false;
                std::string key = TypeParser::trim(field.substr(0, colon));
                std::string fval = TypeParser::trim(field.substr(colon + 1));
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

            if (expected_type->index_value_type) {
                for (const auto& entry : field_map) {
                    if (expected_type->object_fields.find(entry.first) != expected_type->object_fields.end()) {
                        continue;
                    }
                    if (!validate_key_against_type(entry.first, expected_type->index_key_type)) {
                        return false;
                    }
                    if (!validate_value_against_type(entry.second, expected_type->index_value_type)) {
                        return false;
                    }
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