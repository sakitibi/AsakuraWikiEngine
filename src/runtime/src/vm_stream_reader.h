#pragma once

#include "../../shared_include/opcode.h"
#include <string>
#include <cstddef>
#include <cstdint>

class VmStreamReader {
public:
    static bool can_read(const uint8_t* data, size_t size, size_t offset, size_t count);
    static bool read_u8(const uint8_t* data, size_t size, size_t& offset, uint8_t& out);
    static bool read_u16_le(const uint8_t* data, size_t size, size_t& offset, uint16_t& out);
    static std::string read_string(const uint8_t* data, size_t size, size_t& offset);
    static void expect_end(const uint8_t* data, size_t size, size_t& offset);
};