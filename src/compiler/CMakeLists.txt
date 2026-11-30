cmake_minimum_required(VERSION 3.10)
project(AskrCompiler)

set(CMAKE_CXX_STANDARD 17)

add_executable(wikic
    src/main.cpp
    src/compiler_engine.cpp
    src/bytecode_emitter.cpp
    src/inline_parser.cpp
    src/const_compiler.cpp
    src/type_parser.cpp
    src/decompiler_engine.cpp
    src/inline_decompiler.cpp
)

target_link_options(wikic PRIVATE
    "SHELL:-s WASM=1"
    "SHELL:-s EXPORTED_FUNCTIONS=['_askr_compile','_askr_decompile','_askr_free_buffer','_askr_free_string','_malloc','_free']"
    "SHELL:-s EXPORTED_RUNTIME_METHODS=['ccall','UTF8ToString','HEAPU8']"
    "SHELL:-s ALLOW_MEMORY_GROWTH=1"
    "-O3"
)

set_target_properties(wikic PROPERTIES
    SUFFIX ".js"
)