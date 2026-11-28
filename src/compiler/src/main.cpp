#include "compiler.h"
#include <string>
#include <vector>
#include <sstream>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <emscripten/emscripten.h>

#ifndef EMSCRIPTEN_KEEPSAFE
#define EMSCRIPTEN_KEEPSAFE
#endif

extern "C" {
    EMSCRIPTEN_KEEPSAFE
    uint8_t* askr_compile(const char** sources, int count) {
        if (!sources || count <= 0) return nullptr;

        std::string combined_source = "";

        for (int i = 0; i < count; ++i) {
            if (sources[i]) {
                if (!combined_source.empty() && combined_source.back() != '\n') {
                    combined_source += "\n";
                }
                combined_source += sources[i];
            }
        }

        std::vector<std::string> lines;
        std::istringstream stream(combined_source);
        std::string line;
        while (std::getline(stream, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            lines.push_back(line);
        }

        std::vector<uint8_t> bytecode = WikiCompilerEngine::compile_to_bytecode(lines);
        uint32_t size = static_cast<uint32_t>(bytecode.size());

        uint8_t* buffer = (uint8_t*)malloc(4 + size);
        if (buffer) {
            buffer[0] = (size & 0xFF);
            buffer[1] = ((size >> 8) & 0xFF);
            buffer[2] = ((size >> 16) & 0xFF);
            buffer[3] = ((size >> 24) & 0xFF);
            std::memcpy(buffer + 4, bytecode.data(), size);
        }
        
        return buffer;
    }

    EMSCRIPTEN_KEEPSAFE
    void askr_free_buffer(uint8_t* ptr) {
        free(ptr);
    }
}