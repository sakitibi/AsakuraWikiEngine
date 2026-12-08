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
    std::shared_ptr<TypeInfo> index_key_type;
    std::shared_ptr<TypeInfo> index_value_type;
    std::vector<std::shared_ptr<TypeInfo>> union_types;
};