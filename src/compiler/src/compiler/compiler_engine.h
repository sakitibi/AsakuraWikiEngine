#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include "bytecode_emitter.h"
#include "variables/const_compiler.h"

enum class AlignType { Left, Center, Right };

class WikiCompilerEngine {
    public:
        static std::vector<uint8_t> compile_to_bytecode(const std::vector<std::string>& lines);
        static const std::string& get_last_error();

    private:
        static std::string last_error_;

        static bool parse_block(
            const std::vector<std::string>& lines,
            int& index,
            int target_brace_level,
            BytecodeEmitter& writer,
            ConstCompiler& const_compiler
        );
        static bool try_parse_accordion(
            const std::vector<std::string>& lines,
            int& index,
            int target_brace_level,
            BytecodeEmitter& writer,
            ConstCompiler& const_compiler
        );
        static void parse_line(std::string trimmed, BytecodeEmitter& writer, const std::shared_ptr<VariableScope>& scope);

        static bool str_case_insensitive_equals(const std::string& a, const std::string& b);
        static bool str_case_insensitive_starts_with(const std::string& str, const std::string& prefix);
};