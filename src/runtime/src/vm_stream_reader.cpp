#include "vm_stream_reader.h"

bool VmStreamReader::can_read(const uint8_t* data, size_t size, size_t offset, size_t count) {
    return data != nullptr && offset <= size && count <= (size - offset);
}

bool VmStreamReader::read_u8(const uint8_t* data, size_t size, size_t& offset, uint8_t& out) {
    if (!can_read(data, size, offset, 1)) return false;
    out = data[offset++];
    return true;
}

bool VmStreamReader::read_u16_le(const uint8_t* data, size_t size, size_t& offset, uint16_t& out) {
    if (!can_read(data, size, offset, 2)) return false;
    out = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
    offset += 2;
    return true;
}

std::string VmStreamReader::read_string(const uint8_t* data, size_t size, size_t& offset) {
    uint8_t len = 0;
    if (!read_u8(data, size, offset, len)) return "";
    if (!can_read(data, size, offset, len)) {
        offset = size;
        return "";
    }
    std::string str(reinterpret_cast<const char*>(&data[offset]), len);
    offset += len;
    return str;
}

void VmStreamReader::expect_end(const uint8_t* data, size_t size, size_t& offset) {
    if (can_read(data, size, offset, 1) && static_cast<OpCode>(data[offset]) == OpCode::TextEnd) {
        offset++;
    }
}