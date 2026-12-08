#pragma once

#include "const_value.h"
#include <string>
#include <map>
#include <cstddef>
#include <cstdint>
#include <functional>

class InlineRenderer {
    public:
        using NodeRenderer = std::function<std::string(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants
        )>;

        static std::string render_text(const uint8_t* data, size_t size, size_t& offset);
        static std::string render_color(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            const NodeRenderer& render_node
        );
        static std::string render_size(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            const NodeRenderer& render_node
        );
        static std::string render_strikethrough(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            const NodeRenderer& render_node
        );
        static std::string render_bold(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            const NodeRenderer& render_node
        );
        static std::string render_italic(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            const NodeRenderer& render_node
        );
        static std::string render_link(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            const NodeRenderer& render_node
        );

    private:
        static std::string escape_attr(const std::string& value);
};