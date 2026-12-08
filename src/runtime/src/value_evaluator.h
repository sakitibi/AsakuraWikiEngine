#pragma once

#include "const_value.h"
#include <string>
#include <map>
#include <cstddef>
#include <cstdint>
#include <functional>

class ValueEvaluator {
    public:
        using NodeRenderer = std::function<std::string(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants
        )>;

        static ConstValue evaluate_complex_value(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            size_t end_offset,
            std::map<std::string, ConstValue>& constants,
            const NodeRenderer& render_node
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
        static std::string resolve_key_token(
            const std::string& token,
            const std::map<std::string, ConstValue>& constants
        );
};