#pragma once

#include <vector>
#include <string>
#include <cstdint>

class BytecodeEmitter {
    private:
        std::vector<uint8_t> buffer;
        void write_length_and_string(const std::string& text);

    public:
        void write_byte(uint8_t b);
        void write_raw_string(const std::string& s);

        uint8_t* data();
        size_t size() const;
};