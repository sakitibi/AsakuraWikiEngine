#pragma once

#include <string>
#include <cstdint>
#include "../../../shared_include/opcode.h"

class WikiDecompilerEngine {
    public:
        static std::string decompile_from_bytecode(const uint8_t* data, size_t size);
        static void parse_bytecode_recursive(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output,
            size_t end_offset = 0
        );
};