cmake_minimum_required(VERSION 3.10)
project(AskrCompiler)

set(CMAKE_CXX_STANDARD 17)

add_executable(wikic
    src/main.cpp
    
    src/compiler/compiler_engine.cpp
    src/compiler/bytecode_emitter.cpp
    src/compiler/function_block_compiler.cpp
    src/compiler/inline_parser.cpp
    src/compiler/inline_func_call_parser.cpp
    src/compiler/inline_syntax_utils.cpp
    src/compiler/variables/const_compiler.cpp
    src/compiler/variables/const_syntax_utils.cpp
    src/compiler/variables/function_compiler.cpp
    src/compiler/variables/function_syntax_parser.cpp
    src/compiler/variables/const_value_encoder.cpp
    src/compiler/variables/encoded_type_writer.cpp
    src/compiler/variables/variable_scope.cpp
    src/compiler/variables/type/type_parser.cpp
    src/compiler/variables/type/type_validator.cpp

    src/decompiler/decompiler_engine.cpp
    src/decompiler/inline_decompiler.cpp
    src/decompiler/function_decompiler.cpp
    src/decompiler/bytecode_reader.cpp
    src/decompiler/encoded_type_decoder.cpp
    src/decompiler/primitive_value_decompiler.cpp
    src/decompiler/value_decompiler.cpp
)

target_link_options(wikic PRIVATE
    "SHELL:-s ASSERTIONS=1"
    "SHELL:-s WASM=1"
    "SHELL:-s EXPORTED_FUNCTIONS=['_askr_compile','_askr_decompile','_askr_free_buffer','_askr_free_string','_askr_get_last_error','_askr_free_last_error','_malloc','_free']"
    "SHELL:-s EXPORTED_RUNTIME_METHODS=['ccall','UTF8ToString','HEAPU8']"
    "SHELL:-s ALLOW_MEMORY_GROWTH=1"
    "SHELL:-s STACK_SIZE=1048576"
    "-O1"
)

set_target_properties(wikic PROPERTIES
    SUFFIX ".js"
)