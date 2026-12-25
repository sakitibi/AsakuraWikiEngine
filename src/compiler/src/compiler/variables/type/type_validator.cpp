#include "type_validator.h"
#include "type_parser.h"
#include <map>
#include <cstdlib>
#include <cmath>
#include <cctype>
#include <charconv>
#include <system_error>

namespace {
    std::string to_lower_ascii(const std::string& s) {
        std::string out = s;
        for (char& c : out) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return out;
    }

    bool is_valid_number_literal(const std::string& s) {
        if (s.empty()) return false;
        char* end_ptr = nullptr;
        double val = std::strtod(s.c_str(), &end_ptr);
        if (end_ptr == s.c_str() || *end_ptr != '\0') return false;
        return std::isfinite(val);
    }

    bool is_valid_int64_literal(const std::string& s) {
        if (s.empty()) return false;
        long long parsed = 0;
        auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), parsed, 10);
        return ec == std::errc{} && ptr == (s.data() + s.size());
    }
}

bool TypeValidator::validate_key_against_type(const std::string& key, std::shared_ptr<TypeInfo> key_type) {
    if (!key_type || key_type->type != Type::Primitive) return false;
    const std::string& tName = to_lower_ascii(key_type->name);
    if (tName == "string") {
        return true;
    } else if (tName == "boolean" || tName == "bool") {
        std::string lower_key = to_lower_ascii(key);
        return (lower_key == "true" || lower_key == "false");
    } else if (tName == "number") {
        return is_valid_number_literal(key);
    } else {
        return is_valid_int64_literal(key);
    }
}

bool TypeValidator::validate_value_against_type(const std::string& raw_value, std::shared_ptr<TypeInfo> expected_type) {
    if (!expected_type) return false;
    std::string val = TypeParser::trim(raw_value);

    switch (expected_type->type) {
        case Type::Primitive: {
            std::string tName = to_lower_ascii(expected_type->name);
            if (tName == "string") {
                return true;
            } else if (tName == "boolean" || tName == "bool") {
                std::string lower_val = to_lower_ascii(val);
                return (lower_val == "true" || lower_val == "false");
            } else if (tName == "null") {
                return (to_lower_ascii(val) == "null");
            } else if (tName == "undefined") {
                return (to_lower_ascii(val) == "undefined");
            } else if (tName == "number") {
                return is_valid_number_literal(val);
            } else {
                return is_valid_int64_literal(val);
            }
        }
        case Type::Array: {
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
        case Type::Object: {
            if (val.size() < 2 || val.front() != '{' || val.back() != '}') return false;
            std::string inner = val.substr(1, val.size() - 2);
            if (TypeParser::trim(inner).empty()) return expected_type->object_fields.empty();

            auto fields = TypeParser::split_elements(inner);
            std::map<std::string, std::string> field_map;
            for (const auto& field : fields) {
                int depth_paren = 0, depth_brace = 0, depth_bracket = 0;
                bool in_quote = false;
                char quote_char = 0;
                size_t colon = std::string::npos;

                for (size_t idx = 0; idx < field.size(); ++idx) {
                    char ch = field[idx];
                    if (in_quote) {
                        if (ch == '\\' && idx + 1 < field.size()) {
                            idx++;
                            continue;
                        }
                        if (ch == quote_char) {
                            in_quote = false;
                        }
                        continue;
                    }
                    if (ch == '"' || ch == '\'') {
                        in_quote = true;
                        quote_char = ch;
                    } else if (ch == '(') depth_paren++;
                    else if (ch == ')') { if (depth_paren > 0) depth_paren--; }
                    else if (ch == '{') depth_brace++;
                    else if (ch == '}') { if (depth_brace > 0) depth_brace--; }
                    else if (ch == '[') depth_bracket++;
                    else if (ch == ']') { if (depth_bracket > 0) depth_bracket--; }
                    else if (ch == ':' && depth_paren == 0 && depth_brace == 0 && depth_bracket == 0) {
                        colon = idx;
                        break;
                    }
                }

                if (colon == std::string::npos) return false;
                std::string key = TypeParser::trim(field.substr(0, colon));
                std::string fval = TypeParser::trim(field.substr(colon + 1));
                if (key.empty() || fval.empty()) return false;
                field_map[key] = fval;
            }

            for (const auto& pair : expected_type->object_fields) {
                const std::string& k = pair.first;
                auto fType = pair.second;
                auto found = field_map.find(k);
                if (found == field_map.end()) {
                    return false;
                }
                if (!validate_value_against_type(found->second, fType)) {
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
        case Type::Union: {
            for (const auto& uType : expected_type->union_types) {
                if (validate_value_against_type(val, uType)) {
                    return true;
                }
            }
            return false;
        }
    }
    return false;
}