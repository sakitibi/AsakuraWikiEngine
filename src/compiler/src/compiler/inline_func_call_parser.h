#pragma once

#include <string>
#include "bytecode_emitter.h"

class InlineFuncCallParser {
    public:
        static bool try_parse_and_emit(
            const std::string& input,
            size_t amp_pos,
            size_t paren_start,
            BytecodeEmitter& writer,
            size_t& next_index_out
        );
};