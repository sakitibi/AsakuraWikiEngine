#pragma once

#include <string>
#include <vector>

class InlineSyntaxUtils {
    public:
        static std::string trim(const std::string& str);
        static std::string to_lower_ascii(std::string str);
        static size_t find_matching_paren(const std::string& str, size_t open_pos);
        static size_t find_matching_brace(const std::string& str, size_t open_pos);
        static std::vector<std::string> split_top_level_args(const std::string& str);
};