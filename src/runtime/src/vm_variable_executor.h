#pragma once

#include "const_value.h"
#include "value_evaluator.h"
#include "function_runtime.h"
#include <string>
#include <map>
#include <cstdint>

class VmVariableExecutor {
    public:
        static std::string handle_const_decl(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            const ValueEvaluator::NodeRenderer& render_node,
            std::map<std::string, VmFunctionDef>* functions = nullptr
        );

        static std::string handle_let_decl(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            const ValueEvaluator::NodeRenderer& render_node,
            std::map<std::string, VmFunctionDef>* functions = nullptr
        );

        static std::string handle_reassign(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            const ValueEvaluator::NodeRenderer& render_node,
            std::map<std::string, VmFunctionDef>* functions = nullptr
        );

        static std::string handle_var_use(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            const std::map<std::string, ConstValue>& constants
        );

    private:
        static std::string type_code_to_string(uint8_t code);
        static void skip_encoded_type_if_present(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            uint8_t first_code
        );
        static std::string parse_decl_type(
            const uint8_t* data,
            size_t size,
            size_t& offset,
            bool& ok
        );
};