#pragma once

#include <string>
#include <vector>
#include <memory>
#include "../bytecode_emitter.h"
#include "variable_scope.h"
#include "function_compiler.h"
#include "type/type_info.h"

class ConstCompiler {
    public:
        bool try_parse_const(const std::vector<std::string>& lines, int& index, BytecodeEmitter& writer);
        bool try_parse_let(const std::vector<std::string>& lines, int& index, BytecodeEmitter& writer);
        bool try_parse_reassign(const std::vector<std::string>& lines, int& index, BytecodeEmitter& writer);

        static std::string trim(const std::string& str);
        static std::vector<std::string> split_top_level_args(const std::string& input);
        const std::string& get_last_error() const;

        FunctionCompiler& functions() { return function_compiler_; }
        const FunctionCompiler& functions() const { return function_compiler_; }

    private:
        FunctionCompiler function_compiler_;

        static bool is_array_or_object_literal(const std::string& val);
        static void parse_complex_value(
            const std::string& raw_value,
            BytecodeEmitter& writer,
            bool force_primitive = false,
            const std::string& primitive_type_name = "string",
            const std::shared_ptr<TypeInfo>& expected_type = nullptr
        );
        static bool try_emit_variable_ref(
            const std::string& raw_value,
            const std::shared_ptr<VariableScope>& scope,
            BytecodeEmitter& writer,
            bool& handled_as_var
        );
        bool resolve_expression_type_match(
            const std::string& raw_value,
            const std::shared_ptr<TypeInfo>& expected_type,
            const std::shared_ptr<VariableScope>& scope
        ) const;
        bool emit_declaration(
            const std::string& var_name,
            const std::string& var_type_str,
            const std::string& raw_value,
            VariableKind kind,
            uint8_t opcode,
            BytecodeEmitter& writer
        );
};