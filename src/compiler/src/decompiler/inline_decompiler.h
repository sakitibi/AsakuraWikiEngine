#pragma once

#include <cstdint>
#include <cstddef>
#include <string>

class InlineDecompiler {
    public:
        static void parse_inline_bytecode(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output,
            size_t end_offset = 0
        );
    private:
        static std::string read_length_and_string(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            size_t end_offset
        );
};