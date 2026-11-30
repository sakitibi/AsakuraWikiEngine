#pragma once

#include <string>
#include <vector>
#include <memory>
#include <map>

enum class TypeKind {
    Primitive,
    Array,
    Object,
    Union
};

struct TypeInfo {
    TypeKind kind;
    std::string name;
    std::shared_ptr<TypeInfo> element_type;
    std::map<std::string, std::shared_ptr<TypeInfo>> object_fields;
    std::vector<std::shared_ptr<TypeInfo>> union_types;
};

class TypeParser {
public:
    static std::shared_ptr<TypeInfo> parse_type(const std::string& type_str);
    static bool validate_value_against_type(const std::string& raw_value, std::shared_ptr<TypeInfo> expected_type);

private:
    static std::string trim(const std::string& str);
    static std::shared_ptr<TypeInfo> parse_type_internal(const std::string& str, size_t& index);
};