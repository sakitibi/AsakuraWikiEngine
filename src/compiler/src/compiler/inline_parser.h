#pragma once

#include <string>
#include "bytecode_emitter.h"

class InlineParser {
    public:
        static void parse_inline_recursive(std::string input, BytecodeEmitter& writer);
};