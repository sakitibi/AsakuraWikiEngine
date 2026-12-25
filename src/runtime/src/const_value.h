#pragma once

#include <string>
#include <vector>
#include <map>

enum class ValueType {
    Primitive,
    Array,
    Object
};

struct ConstValue {
    ValueType type = ValueType::Primitive;
    std::string primitive_value;
    std::vector<ConstValue> array_elements;
    std::map<std::string, ConstValue> object_fields;
    std::vector<std::string> object_field_order;
};