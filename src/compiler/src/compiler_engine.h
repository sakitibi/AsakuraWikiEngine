#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include "bytecode_emitter.h"

enum class AlignType { Left, Center, Right };

class WikiCompilerEngine {
    public:
        static std::vector<uint8_t> compile_to_bytecode(const std::vector<std::string>& lines);
    private:
        static void parse_block(const std::vector<std::string>& lines, int& index, int target_brace_level, BytecodeEmitter& writer);
        static bool try_parse_accordion(const std::vector<std::string>& lines, int& index, int target_brace_level, BytecodeEmitter& writer);
        static void parse_line(std::string trimmed, BytecodeEmitter& writer);

        static std::string trim(const std::string& str);
        static bool str_case_insensitive_equals(const std::string& a, const std::string& b);
        static bool str_case_insensitive_starts_with(const std::string& str, const std::string& prefix);
        static std::vector<std::string> split_top_level_args(const std::string& input);
};