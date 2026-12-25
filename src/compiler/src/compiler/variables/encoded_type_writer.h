#pragma once

#include <string>
#include <memory>
#include "../bytecode_emitter.h"
#include "type/type_info.h"

class EncodedTypeWriter {
    public:
        static bool is_basic_primitive_type_name(const std::string& type_name);
        static std::string wrap_value_for_validation(
            const std::string& raw_value,
            const std::shared_ptr<TypeInfo>& expected_type
        );
        static void write_encoded_type(
            BytecodeEmitter& writer,
            const std::shared_ptr<TypeInfo>& type_info,
            const std::string& fallback_name
        );
};