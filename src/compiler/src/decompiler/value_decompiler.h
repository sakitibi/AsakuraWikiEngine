#pragma once

#include <string>
#include <cstddef>
#include <cstdint>

class ValueDecompiler {
    public:
        static void decompile_complex_value(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output,
            size_t end_offset
        );

        static void decompile_const_decl(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output
        );

        static void decompile_let_decl(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output
        );

        static void decompile_reassign(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output
        );

        static void decompile_var_use(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::string& output
        );
};