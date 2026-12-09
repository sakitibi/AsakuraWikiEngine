#pragma once

#include <string>
#include <vector>

struct ParsedConstStatement {
    std::string var_name;
    std::string var_type_str;
    std::string raw_value;
};

class ConstSyntaxUtils {
    public:
        static std::string trim(const std::string& str);
        static std::vector<std::string> split_top_level_args(const std::string& input);
        static bool is_array_or_object_literal(const std::string& val);
        static bool parse_const_statement(const std::string& line, ParsedConstStatement& out);
};