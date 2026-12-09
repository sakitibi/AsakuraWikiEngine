#pragma once

#include <string>
#include <vector>
#include <unordered_set>
#include <memory>
#include "../bytecode_emitter.h"
#include "type/type_info.h"

class ConstCompiler {
    private:
        std::unordered_set<std::string> declared_constants;

        static bool is_array_or_object_literal(const std::string& val);
        static void parse_complex_value(
            const std::string& raw_value,
            BytecodeEmitter& writer,
            bool force_primitive = false,
            const std::string& primitive_type_name = "string",
            const std::shared_ptr<TypeInfo>& expected_type = nullptr
        );
    public:
        bool try_parse_const(const std::vector<std::string>& lines, int& index, BytecodeEmitter& writer);
        static std::string trim(const std::string& str);
        static std::vector<std::string> split_top_level_args(const std::string& input);
};