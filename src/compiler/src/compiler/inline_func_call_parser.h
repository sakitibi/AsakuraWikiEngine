#pragma once

#include <string>
#include <memory>
#include "bytecode_emitter.h"
#include "variables/variable_scope.h"

class InlineFuncCallParser {
    public:
        static bool try_parse_and_emit(
            const std::string& input,
            size_t amp_pos,
            size_t paren_start,
            BytecodeEmitter& writer,
            size_t& next_index_out,
            const std::shared_ptr<VariableScope>& scope = nullptr
        );
};