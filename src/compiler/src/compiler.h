#pragma once

#include <string>
#include <vector>
#include <cstdint>

// オプコード定義
enum class OpCode : uint8_t {
    TextBegin     = 0x02,
    TextEnd       = 0x03,
    CenterAlign   = 0x04,
    RightAlign    = 0x05,
    LeftAlign     = 0x06,
    ColorText     = 0x07,
    SizeText      = 0x08,
    Heading1      = 0x09,
    Heading2      = 0x0A,
    Heading3      = 0x0B,
    Accordion     = 0x0C,
    Strikethrough = 0x0D
};

enum class AlignType { Left, Center, Right };

// バイトコードエミッタ
class BytecodeEmitter {
    private:
        std::vector<uint8_t> buffer;
        void write_length_and_string(const std::string& text);

    public:
        void write_byte(uint8_t b);
        void write_raw_string(const std::string& s);

        const uint8_t* data() const;
        size_t size() const;
};

class WikiCompilerEngine {
    public:
        static std::vector<uint8_t> compile_to_bytecode(const std::vector<std::string>& lines);

    private:
        static void parse_block(const std::vector<std::string>& lines, int& index, int target_brace_level, BytecodeEmitter& writer);
        static bool try_parse_accordion(const std::vector<std::string>& lines, int& index, int target_brace_level, BytecodeEmitter& writer);
        static void parse_line(std::string trimmed, BytecodeEmitter& writer);
        static void parse_inline_recursive(std::string input, BytecodeEmitter& writer);

        // ユーティリティ
        static std::string trim(const std::string& str);
        static bool str_case_insensitive_equals(const std::string& a, const std::string& b);
        static bool str_case_insensitive_starts_with(const std::string& str, const std::string& prefix);
        static std::vector<std::string> split_top_level_args(const std::string& input);
};