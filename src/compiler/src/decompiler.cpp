#include "decompiler.h"
#include <sstream>
#include <cstring>

std::string WikiDecompilerEngine::decompile_from_bytecode(const uint8_t* data, size_t size) {
    if (!data || size == 0) return "";
    
    std::string output = "";
    size_t offset = 0;
    
    parse_bytecode_recursive(data, size, offset, output, size);
    return output;
}

std::string WikiDecompilerEngine::read_length_and_string(const uint8_t* data, size_t size, size_t& offset) {
    if (offset >= size) return "";
    uint8_t len = data[offset++];
    if (offset + len > size) return "";
    
    std::string s(reinterpret_cast<const char*>(data + offset), len);
    offset += len;
    return s;
}

void WikiDecompilerEngine::parse_inline_bytecode(const uint8_t* data, size_t size, size_t& offset, std::string& output, size_t end_offset) {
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

void WikiDecompilerEngine::parse_bytecode_recursive(const uint8_t* data, size_t size, size_t& offset, std::string& output, size_t end_offset) {
    std::string pending_anchor = "";
    if (end_offset == 0) end_offset = size;

    while (offset < end_offset && offset < size) {
        uint8_t op = data[offset++];

        switch (static_cast<OpCode>(op)) {
            case OpCode::CenterAlign:
                output += "CENTER:";
                break;
            case OpCode::RightAlign:
                output += "RIGHT:";
                break;
            case OpCode::LeftAlign:
                output += "LEFT:";
                break;

            case static_cast<OpCode>(0x09):
            case static_cast<OpCode>(0x0A):
            case static_cast<OpCode>(0x0B): {
                int level = (op == 0x09) ? 1 : (op == 0x0A) ? 2 : 3;
                output += std::string(level, '*');
                pending_anchor = read_length_and_string(data, size, offset);
                break;
            }

            case OpCode::TextBegin: {
                std::string text = read_length_and_string(data, size, offset);
                output += text;
                break;
            }

            case OpCode::TextEnd:
                if (!pending_anchor.empty()) {
                    output += " [#" + pending_anchor + "]";
                    pending_anchor = "";
                }
                output += "\n";
                break;

            case OpCode::Strikethrough:
                output += "%%";
                parse_inline_bytecode(data, size, offset, output);
                output += "%%";
                break;

            case OpCode::BoldText:
                output += "&bold{";
                parse_inline_bytecode(data, size, offset, output);
                output += "};";
                break;

            case OpCode::ItalicText:
                output += "&italic{";
                parse_inline_bytecode(data, size, offset, output);
                output += "};";
                break;

            case OpCode::ColorText: {
                std::string color = read_length_and_string(data, size, offset);
                std::string bgcolor = read_length_and_string(data, size, offset);
                output += "&color(" + color;
                if (!bgcolor.empty()) {
                    output += "," + bgcolor;
                }
                output += "){";
                parse_inline_bytecode(data, size, offset, output);
                output += "};";
                break;
            }

            case OpCode::SizeText: {
                std::string size_arg = read_length_and_string(data, size, offset);
                output += "&size(" + size_arg + "){";
                parse_inline_bytecode(data, size, offset, output);
                output += "};";
                break;
            }

            case OpCode::LinkText: {
                std::string url = read_length_and_string(data, size, offset);
                std::string hover = read_length_and_string(data, size, offset);
                output += "&link(" + url;
                if (!hover.empty()) {
                    output += "," + hover;
                }
                output += "){";
                parse_inline_bytecode(data, size, offset, output);
                output += "};";
                break;
            }

            case OpCode::Accordion: {
                if (offset + 3 > size) break;
                uint8_t brace_level = data[offset++];
                uint8_t heading_level = data[offset++];
                uint8_t is_open = data[offset++];

                output += "#accordion(";

                if (offset + 2 > size) break;
                uint16_t title_size = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
                offset += 2;

                size_t title_end = offset + title_size;
                parse_inline_bytecode(data, size, offset, output, title_end);

                if (heading_level > 0) {
                    output += ", " + std::string(heading_level, '*');
                }
                if (!is_open) {
                    output += ", close";
                }
                output += ")";
                output += std::string(brace_level, '{') + "\n";

                if (offset + 2 > size) break;
                uint16_t children_size = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
                offset += 2;

                size_t children_end = offset + children_size;
                parse_bytecode_recursive(data, size, offset, output, children_end);

                output += std::string(brace_level, '}') + "\n";
                break;
            }

            default:
                break;
        }
    }
}