#pragma once

#include <string>
#include <vector>
#include <memory>
#include <map>

enum class Type {
    Primitive,
    Array,
    Object,
    Union
};

struct TypeInfo {
    Type type;
    std::string name;
    std::shared_ptr<TypeInfo> element_type;
    std::map<std::string, std::shared_ptr<TypeInfo>> object_fields;
    std::vector<std::string> object_field_order;
    std::shared_ptr<TypeInfo> index_key_type;
    std::shared_ptr<TypeInfo> index_value_type;
    std::vector<std::shared_ptr<TypeInfo>> union_types;
};