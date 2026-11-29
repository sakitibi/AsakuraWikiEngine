#include "bytecode_emitter.h"

void BytecodeEmitter::write_length_and_string(const std::string& text) {
    std::string t = text.empty() ? "" : text;
    if (t.size() > 255) {
        t = t.substr(0, 255);
    }
    buffer.push_back(static_cast<uint8_t>(t.size()));
    buffer.insert(buffer.end(), t.begin(), t.end());
}

void BytecodeEmitter::write_byte(uint8_t b) {
    buffer.push_back(b);
}

void BytecodeEmitter::write_raw_string(const std::string& s) {
    write_length_and_string(s);
}

const uint8_t* BytecodeEmitter::data() const {
    return buffer.data();
}

size_t BytecodeEmitter::size() const {
    return buffer.size();
}