#include "inline_decompiler.h"
#include "../../../shared_include/opcode.h"

std::string InlineDecompiler::read_length_and_string(const uint8_t* data, size_t size, size_t& offset) {
    if (offset >= size) return "";
    uint8_t len = data[offset++];
    if (offset + len > size) return "";
    
    std::string s(reinterpret_cast<const char*>(data + offset), len);
    offset += len;
    return s;
}

void InlineDecompiler::parse_inline_bytecode(const uint8_t* data, size_t size, size_t& offset, std::string& output, size_t end_offset) {
    if (end_offset == 0) end_offset = size;

    while (offset < end_offset && offset < size) {
        uint8_t op = data[offset++];

        switch (static_cast<OpCode>(op)) {
            case OpCode::TextBegin: {
                std::string text = read_length_and_string(data, size, offset);
                output += text;
                break;
            }
            case OpCode::TextEnd:
                return;

            case OpCode::Strikethrough:
                output += "%%";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "%%";
                return;
            
            case OpCode::BoldText:
                output += "&bold{";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                return;

            case OpCode::ItalicText:
                output += "&italic{";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                return;

            case OpCode::ColorText: {
                std::string color = read_length_and_string(data, size, offset);
                std::string bgcolor = read_length_and_string(data, size, offset);
                output += "&color(" + color;
                if (!bgcolor.empty()) {
                    output += "," + bgcolor;
                }
                output += "){";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                return;
            }

            case OpCode::SizeText: {
                std::string size_arg = read_length_and_string(data, size, offset);
                output += "&size(" + size_arg + "){";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                return;
            }

            case OpCode::LinkText: {
                std::string url = read_length_and_string(data, size, offset);
                std::string hover = read_length_and_string(data, size, offset);
                output += "&link(" + url;
                if (!hover.empty()) {
                    output += "," + hover;
                }
                output += "){";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                return;
            }

            default:
                offset--;
                return;
        }
    }
}