#pragma once

#include <string>
#include "bytecode_emitter.h"

class InlineParser {
    public:
        static void parse_inline_recursive(std::string input, BytecodeEmitter& writer);

    private:
        static std::string trim(const std::string& str);
        static std::string to_lower_ascii(std::string str);
        static size_t find_matching_paren(const std::string& str, size_t open_pos);
        static size_t find_matching_brace(const std::string& str, size_t open_pos);
};