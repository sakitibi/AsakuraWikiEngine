#include "compiler.h"
#include <string>
#include <vector>
#include <sstream>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <emscripten/emscripten.h>

extern "C" {
    EMSCRIPTEN_KEEPALIVE
    uint8_t* askr_compile(const char* askr_source, size_t* out_size) {
        if (!askr_source || !out_size) return nullptr;

        std::string source = askr_source;

        std::vector<std::string> lines;
        std::istringstream stream(source);
        std::string line;
        while (std::getline(stream, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            lines.push_back(line);
        }

        std::vector<uint8_t> bytecode = WikiCompilerEngine::compile_to_bytecode(lines);

        *out_size = bytecode.size();

        uint8_t* buffer = (uint8_t*)malloc(bytecode.size());
        if (buffer) {
            std::memcpy(buffer, bytecode.data(), bytecode.size());
        }
        
        return buffer;
    }
}