#include "bytecode_reader.h"

bool BytecodeReader::can_read(const uint8_t* data, size_t size, size_t offset, size_t count) {
    return data != nullptr && offset <= size && count <= (size - offset);
}

bool BytecodeReader::read_u8(const uint8_t* data, size_t size, size_t& offset, uint8_t& out) {
    if (!can_read(data, size, offset, 1)) return false;
    out = data[offset++];
    return true;
}

bool BytecodeReader::read_u16_le(const uint8_t* data, size_t size, size_t& offset, uint16_t& out) {
    if (!can_read(data, size, offset, 2)) return false;
    out = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
    offset += 2;
    return true;
}

std::string BytecodeReader::read_length_and_string(const uint8_t* data, size_t size, size_t& offset) {
    uint8_t len = 0;
    if (!read_u8(data, size, offset, len)) return "";
    if (!can_read(data, size, offset, len)) {
        offset = size;
        return "";
    }

    std::string s(reinterpret_cast<const char*>(data + offset), len);
    offset += len;
    return s;
}