#include <emscripten/emscripten.h>
#include <string>
#include <vector>
#include <sstream>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include "compiler_engine.h"
#include "decompiler_engine.h"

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

    char* askr_decompile(const uint8_t* bytecode_data, size_t bytecode_size) {
        if (!bytecode_data || bytecode_size == 0) return nullptr;

        std::string decompiled_text = WikiDecompilerEngine::decompile_from_bytecode(bytecode_data, bytecode_size);

        char* buffer = (char*)malloc(decompiled_text.size() + 1);
        if (buffer) {
            std::memcpy(buffer, decompiled_text.c_str(), decompiled_text.size() + 1);
        }
        return buffer;
    }

    EMSCRIPTEN_KEEPSAFE
    void askr_free_buffer(uint8_t* ptr) {
        free(ptr);
    }

    EMSCRIPTEN_KEEPSAFE
    void askr_free_string(char* ptr) {
        free(ptr);
    }
}