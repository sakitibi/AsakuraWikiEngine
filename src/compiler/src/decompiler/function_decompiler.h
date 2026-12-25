#pragma once

#include <string>
#include <cstddef>
#include <cstdint>

class FunctionDecompiler {
    public:
        static void decompile_function_decl(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output,
            size_t end_offset
        );

        static void decompile_return_stmt(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output
        );

        static void decompile_function_call(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output,
            size_t end_offset = 0
        );
};