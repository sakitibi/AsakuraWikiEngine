#pragma once

#include <string>
#include <vector>
#include <functional>
#include "bytecode_emitter.h"
#include "variables/const_compiler.h"

class FunctionBlockCompiler {
    public:
        using BlockParserFn = std::function<bool(
            const std::vector<std::string>& lines,
            int& index,
            int target_brace_level,
            BytecodeEmitter& body_writer,
            ConstCompiler& const_compiler
        )>;

        static bool try_parse_and_emit(
            const std::vector<std::string>& lines,
            int& index,
            BytecodeEmitter& writer,
            ConstCompiler& const_compiler,
            const BlockParserFn& parse_block_fn,
            std::string& error_out
        );
};