#pragma once

#include "const_value.h"
#include "function_runtime.h"
#include <string>
#include <map>
#include <cstdint>

class WikiVM {
    public:
        static std::string render(const std::string design_color, const uint8_t* data, size_t size);

        static std::string render_node(
            const std::string& design_color,
            const uint8_t* data,
            size_t size,
            size_t& offset,
            std::map<std::string, ConstValue>& constants,
            std::map<std::string, VmFunctionDef>& functions
        );
};