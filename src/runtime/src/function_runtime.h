#pragma once

#include "const_value.h"
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <cstddef>
#include <cstdint>
#include <functional>

struct VmFunctionDef {
    std::string name;
    std::vector<std::string> param_names;
    size_t body_start = 0;
    size_t body_end = 0;
    std::map<std::string, VmFunctionDef> child_functions;
};

struct VmExecContext {
    std::string design_color;
    const uint8_t* data = nullptr;
    size_t size = 0;
    std::map<std::string, ConstValue>* globals = nullptr;
    std::map<std::string, ConstValue>* locals = nullptr;
    std::map<std::string, VmFunctionDef>* functions = nullptr;
    bool has_returned = false;
    ConstValue return_value;
};

class FunctionRuntime {
    public:
        using BodyExecutorFn = std::function<void(VmExecContext& ctx, size_t& offset, size_t end_offset)>;

        static void handle_function_decl(
            VmExecContext& ctx,
            size_t& offset
        );

        static void handle_return_stmt(
            VmExecContext& ctx,
            size_t& offset
        );

        static ConstValue invoke_function_call(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& globals,
            std::map<std::string, ConstValue>* locals,
            std::map<std::string, VmFunctionDef>* functions,
            const BodyExecutorFn& exec_body
        );

        static ConstValue eval_target_path(
            const std::string& expr,
            const std::map<std::string, ConstValue>& globals,
            const std::map<std::string, ConstValue>* locals
        );

    private:
        static const VmFunctionDef* find_function(
            const std::string& name,
            const std::map<std::string, VmFunctionDef>* functions
        );
};