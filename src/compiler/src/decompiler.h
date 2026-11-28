#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include "../../shared_include/opcode.h"

class WikiDecompilerEngine {
    public:
        static std::string decompile_from_bytecode(const uint8_t* data, size_t size);

    private:
        static std::string read_length_and_string(const uint8_t* data, size_t size, size_t& offset);
        static void parse_bytecode_recursive(const uint8_t* data, size_t size, size_t& offset, std::string& output);
        static void parse_inline_bytecode(const uint8_t* data, size_t size, size_t& offset, std::string& output);
        static void parse_single_inline(const uint8_t* data, size_t size, size_t& offset, std::string& output);
};