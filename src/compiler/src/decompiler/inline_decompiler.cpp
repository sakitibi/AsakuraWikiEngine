#include "inline_decompiler.h"
#include "function_decompiler.h"
#include "../../../shared_include/opcode.h"

std::string InlineDecompiler::read_length_and_string(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    size_t end_offset
) {
    if (!data || offset >= size || offset >= end_offset) return "";
    uint8_t len = data[offset++];
    if (offset + len > size || offset + len > end_offset) {
        offset = (end_offset < size) ? end_offset : size;
        return "";
    }

    std::string s(reinterpret_cast<const char*>(data + offset), len);
    offset += len;
    return s;
}

void InlineDecompiler::parse_inline_bytecode(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output,
    size_t end_offset
) {
    if (!data) return;
    if (end_offset == 0 || end_offset > size) end_offset = size;

    while (offset < end_offset && offset < size) {
        size_t before = offset;
        uint8_t op = data[offset++];

        switch (static_cast<OpCode>(op)) {
            case OpCode::TextBegin: {
                std::string text = read_length_and_string(data, size, offset, end_offset);
                output += text;
                break;
            }
            case OpCode::TextEnd:
                return;

            case OpCode::Strikethrough:
                output += "%%";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "%%";
                break;

            case OpCode::BoldText:
                output += "&bold{";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                break;

            case OpCode::ItalicText:
                output += "&italic{";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                break;

            case OpCode::ColorText: {
                std::string color = read_length_and_string(data, size, offset, end_offset);
                std::string bgcolor = read_length_and_string(data, size, offset, end_offset);
                output += "&color(" + color;
                if (!bgcolor.empty()) {
                    output += "," + bgcolor;
                }
                output += "){";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                break;
            }

            case OpCode::SizeText: {
                std::string size_arg = read_length_and_string(data, size, offset, end_offset);
                output += "&size(" + size_arg + "){";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                break;
            }

            case OpCode::LinkText: {
                std::string url = read_length_and_string(data, size, offset, end_offset);
                std::string hover = read_length_and_string(data, size, offset, end_offset);
                output += "&link(" + url;
                if (!hover.empty()) {
                    output += "," + hover;
                }
                output += "){";
                parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                break;
            }

            case OpCode::VarUse: {
                std::string var_name = read_length_and_string(data, size, offset, end_offset);
                std::string var_path = read_length_and_string(data, size, offset, end_offset);
                output += "&var-use(" + var_name;
                if (!var_path.empty()) {
                    output += ", " + var_path;
                }
                output += ");";
                break;
            }

            case OpCode::FunctionCall:
                FunctionDecompiler::decompile_function_call(data, size, offset, output, end_offset);
                break;

            default:
                if (offset > before) {
                    offset--;
                }
                return;
        }

        if (offset <= before) {
            offset = end_offset;
            break;
        }
    }
}