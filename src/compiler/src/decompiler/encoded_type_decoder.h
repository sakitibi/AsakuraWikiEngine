#pragma once

#include <string>
#include <cstddef>
#include <cstdint>

class EncodedTypeDecoder {
    public:
        static std::string primitive_code_to_name(uint8_t code);
        static std::string decode_type(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            uint8_t first_code
        );
        static std::string read_const_decl_type(
            const uint8_t* data,
            size_t size,
            size_t& offset
        );
};