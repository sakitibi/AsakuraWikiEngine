#include "inline_parser.h"
#include "../../shared_include/opcode.h"
#include <algorithm>
#include <cctype>

void InlineParser::parse_inline_recursive(std::string input, BytecodeEmitter& writer) {
    input = trim(input);

    if (input.rfind("%%", 0) == 0 && input.size() >= 4 && input.substr(input.size() - 2) == "%%") {
        writer.write_byte(static_cast<uint8_t>(OpCode::Strikethrough));
        parse_inline_recursive(input.substr(2, input.size() - 4), writer);
        return;
    }

    if (!input.empty() && input[0] == '&') {
        size_t paren_start = input.find('(', 0);
        if (paren_start != std::string::npos) {
            std::string plugin_name = input.substr(1, paren_start - 1);
            std::transform(plugin_name.begin(), plugin_name.end(), plugin_name.begin(), ::tolower);

            if (plugin_name == "color" || plugin_name == "size" || plugin_name == "link") {
                size_t paren_end = input.find(')', paren_start);
                if (paren_end != std::string::npos && !input.empty() && input.back() == ';') {
                    std::string args_part = input.substr(paren_start + 1, paren_end - paren_start - 1);
                    size_t content_start = paren_end + 2;
                    
                    size_t last_brace = input.rfind('}');
                    if (last_brace != std::string::npos && last_brace > content_start) {
                        std::string inner_content = input.substr(content_start, last_brace - content_start);

                        if (plugin_name == "color") {
                            std::string color = args_part;
                            std::string bg_color = "";
                            size_t comma = args_part.find(',');
                            if (comma != std::string::npos) {
                                color = trim(args_part.substr(0, comma));
                                bg_color = trim(args_part.substr(comma + 1));
                            }
                            writer.write_byte(static_cast<uint8_t>(OpCode::ColorText));
                            writer.write_raw_string(color);
                            writer.write_raw_string(bg_color);
                            parse_inline_recursive(inner_content, writer);
                            return;
                        } else if (plugin_name == "size") {
                            writer.write_byte(static_cast<uint8_t>(OpCode::SizeText));
                            writer.write_raw_string(args_part);
                            parse_inline_recursive(inner_content, writer);
                            return;
                        } else if (plugin_name == "link") {
                            std::string url = args_part;
                            std::string hover = "";
                            size_t comma = args_part.find(',');
                            if (comma != std::string::npos) {
                                url = trim(args_part.substr(0, comma));
                                hover = trim(args_part.substr(comma + 1));
                            }
                            writer.write_byte(static_cast<uint8_t>(OpCode::LinkText));
                            writer.write_raw_string(url);
                            writer.write_raw_string(hover);
                            parse_inline_recursive(inner_content, writer);
                            return;
                        }
                    }
                }
            }
        }
    }

    // 通常テキスト
    writer.write_byte(static_cast<uint8_t>(OpCode::TextBegin));
    writer.write_raw_string(input);
    writer.write_byte(static_cast<uint8_t>(OpCode::TextEnd));
}

std::string InlineParser::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}