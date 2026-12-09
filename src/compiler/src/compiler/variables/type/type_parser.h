#pragma once

#include <string>
#include <vector>
#include <memory>
#include "type_info.h"

class TypeParser {
    public:
        static std::shared_ptr<TypeInfo> parse_type(const std::string& type_str);
        static std::string trim(const std::string& str);
        static std::vector<std::string> split_elements(const std::string& input);

    private:
        static std::shared_ptr<TypeInfo> parse_type_internal(const std::string& str, size_t& index);
};