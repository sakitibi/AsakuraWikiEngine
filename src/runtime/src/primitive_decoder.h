#pragma once

#include "const_value.h"
#include <string>
#include <map>
#include <cstddef>
#include <cstdint>
#include <functional>

class PrimitiveDecoder {
    public:
        using NodeRenderer = std::function<std::string(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants
        )>;

        static ConstValue decode(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            size_t end_offset,
            std::map<std::string, ConstValue>& constants,
            const NodeRenderer& render_node
        );

        static ConstValue normalize_if_needed(
            const ConstValue& val,
            const std::string& declared_type
        );

        static std::string flatten_to_string(const ConstValue& v);
        static std::string format_number(double d);
};