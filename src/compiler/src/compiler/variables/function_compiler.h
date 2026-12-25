#pragma once

#include <string>
#include <vector>
#include <memory>
#include "../bytecode_emitter.h"
#include "variable_scope.h"
#include "function_syntax_parser.h"
#include "type/type_info.h"

class FunctionCompiler {
    public:
        FunctionCompiler();

        std::shared_ptr<VariableScope> current_scope() const { return current_scope_; }
        const std::string& last_error() const;

        void enter_scope();
        void exit_scope();

        void set_function_return_type(const std::shared_ptr<TypeInfo>& ret_type);
        void clear_function_return_type();
        std::shared_ptr<TypeInfo> current_function_return_type() const;

        bool try_parse_function_header(
            const std::vector<std::string>& lines,
            int& index,
            ParsedFunctionHeader& out_header,
            int& out_brace_level,
            BytecodeEmitter& header_writer
        );
        bool try_parse_return(
            const std::vector<std::string>& lines,
            int& index,
            BytecodeEmitter& writer
        );
        bool try_emit_func_call_for_type(
            const std::string& raw_value,
            const std::shared_ptr<TypeInfo>& expected_type,
            BytecodeEmitter& writer,
            bool& handled_as_call
        );

    private:
        std::shared_ptr<VariableScope> current_scope_;
        std::vector<std::shared_ptr<TypeInfo>> return_type_stack_;
        mutable std::string last_error_;
};