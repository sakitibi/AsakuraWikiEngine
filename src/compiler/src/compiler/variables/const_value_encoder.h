#pragma once

#include "../bytecode_emitter.h"
#include <string>
#include <cstdint>

class ConstValueEncoder {
    public:
        static void encode_value(
            const std::string& raw_value,
            BytecodeEmitter& writer,
            bool force_primitive = false,
            const std::string& primitive_type_name = "string"
        );

        static void write_u16_le(BytecodeEmitter& writer, uint16_t v);
        static void write_u64_le(BytecodeEmitter& writer, uint64_t v);
        static uint8_t primitive_type_to_code(const std::string& type_name);
};