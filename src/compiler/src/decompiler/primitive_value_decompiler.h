#pragma once

#include <string>
#include <cstddef>
#include <cstdint>

class PrimitiveValueDecompiler {
    public:
        static std::string format_number(double d);
        static void decompile_0x53(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output,
            size_t end_offset
        );
};