#pragma once

#include "const_value.h"
#include "function_runtime.h"
#include <cstdint>
#include <functional>
#include <map>
#include <string>

class ValueEvaluator {
    public:
        using NodeRenderer = std::function<std::string(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            std::map<std::string, VmFunctionDef>* functions
        )>;

        static ConstValue evaluate_complex_value(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            size_t end_offset,
            std::map<std::string, ConstValue>& constants,
            const NodeRenderer& render_node,
            std::map<std::string, VmFunctionDef>* functions = nullptr
        );

        static ConstValue normalize_primitive_if_needed(
            const ConstValue& val,
            const std::string& declared_type
        );

        static ConstValue resolve_path(
            const ConstValue& root,
            const std::string& path,
            const std::map<std::string, ConstValue>& constants
        );

    private:
        static std::string read_string(const uint8_t* data, size_t size, size_t& offset);
};