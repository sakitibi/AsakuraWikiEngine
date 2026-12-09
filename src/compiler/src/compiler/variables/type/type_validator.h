#pragma once

#include <string>
#include <memory>
#include "type_info.h"

class TypeValidator {
    public:
        static bool validate_value_against_type(const std::string& raw_value, std::shared_ptr<TypeInfo> expected_type);

    private:
        static bool validate_key_against_type(const std::string& key, std::shared_ptr<TypeInfo> key_type);
};