#pragma once

#include <string>
#include <memory>
#include "bytecode_emitter.h"
#include "variables/variable_scope.h"

class InlineParser {
    public:
        static void parse_inline_recursive(
            std::string input,
            BytecodeEmitter& writer,
            const std::shared_ptr<VariableScope>& scope = nullptr
        );
};