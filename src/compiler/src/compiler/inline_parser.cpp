#include "inline_parser.h"
#include "../../../shared_include/opcode.h"
#include <algorithm>
#include <cctype>

void InlineParser::parse_inline_recursive(std::string input, BytecodeEmitter& writer) {
    size_t i = 0;
    while (i < input.size()) {
        while (i < input.size() && (input[i] == ' ' || input[i] == '\t' || input[i] == '\r' || input[i] == '\n')) {
            i++;
        }
        if (i >= input.size()) break;

        if (i + 1 < input.size() && input[i] == '%' && input[i+1] == '%') {
            size_t strike_start = i;
            size_t strike_end = input.find("%%", strike_start + 2);
            if (strike_end != std::string::npos) {
                std::string inner = input.substr(strike_start + 2, strike_end - (strike_start + 2));
                writer.write_byte(static_cast<uint8_t>(OpCode::Strikethrough));
                parse_inline_recursive(inner, writer);
                i = strike_end + 2;
                continue;
            }
        }

        if (input[i] == '&') {
            size_t paren_start = input.find('(', i);
            size_t brace_start = input.find('{', i);

            if (paren_start != std::string::npos && (brace_start == std::string::npos || paren_start < brace_start)) {
                std::string plugin_name = input.substr(i + 1, paren_start - (i + 1));
                std::transform(plugin_name.begin(), plugin_name.end(), plugin_name.begin(), ::tolower);

                if (plugin_name == "var-use") {
                    size_t paren_end = std::string::npos;
                    int paren_depth = 0;
                    for (size_t j = paren_start; j < input.size(); ++j) {
                        if (input[j] == '(') paren_depth++;
                        else if (input[j] == ')') {
                            paren_depth--;
                            if (paren_depth == 0) {
                                paren_end = j;
                                break;
                            }
                        }
                    }

                    if (paren_end != std::string::npos) {
                        size_t semicolon_pos = input.find(';', paren_end + 1);
                        bool valid_semicolon = (semicolon_pos != std::string::npos && 
                            trim(input.substr(paren_end + 1, semicolon_pos - (paren_end + 1))).empty());

                        if (valid_semicolon) {
                            std::string args_part = input.substr(paren_start + 1, paren_end - paren_start - 1);
                            std::string var_name = args_part;
                            std::string var_path = "";
                            size_t comma = args_part.find(',');
                            if (comma != std::string::npos) {
                                var_name = trim(args_part.substr(0, comma));
                                var_path = trim(args_part.substr(comma + 1));
                            }
                            writer.write_byte(static_cast<uint8_t>(OpCode::VarUse));
                            writer.write_raw_string(var_name);
                            writer.write_raw_string(var_path);

                            i = semicolon_pos + 1;
                            continue;
                        }
                    }
                }
            }

            if (brace_start != std::string::npos && (paren_start == std::string::npos || brace_start < paren_start)) {
                std::string plugin_name = input.substr(i + 1, brace_start - (i + 1));
                std::transform(plugin_name.begin(), plugin_name.end(), plugin_name.begin(), ::tolower);

                if (plugin_name == "bold" || plugin_name == "italic") {
                    int brace_depth = 0;
                    int content_end = -1;
                    size_t content_start = brace_start;

                    for (size_t j = content_start; j < input.size(); ++j) {
                        if (input[j] == '{') brace_depth++;
                        else if (input[j] == '}') {
                            brace_depth--;
                            if (brace_depth == 0) {
                                content_end = j;
                                break;
                            }
                        }
                    }

                    if (content_end != -1) {
                        size_t semicolon_pos = input.find(';', content_end + 1);
                        bool valid_semicolon = (semicolon_pos != std::string::npos && 
                            trim(input.substr(content_end + 1, semicolon_pos - (content_end + 1))).empty());

                        if (valid_semicolon) {
                            std::string inner_content = input.substr(content_start + 1, content_end - content_start - 1);

                            if (plugin_name == "bold") {
                                writer.write_byte(static_cast<uint8_t>(OpCode::BoldText));
                                parse_inline_recursive(inner_content, writer);
                            } else if (plugin_name == "italic") {
                                writer.write_byte(static_cast<uint8_t>(OpCode::ItalicText));
                                parse_inline_recursive(inner_content, writer);
                            }

                            i = semicolon_pos + 1;
                            continue;
                        }
                    }
                }
            }

            if (paren_start != std::string::npos) {
                std::string plugin_name = input.substr(i + 1, paren_start - (i + 1));
                std::transform(plugin_name.begin(), plugin_name.end(), plugin_name.begin(), ::tolower);

                if (plugin_name == "color" || plugin_name == "size" || plugin_name == "link") {
                    size_t paren_end = std::string::npos;
                    int paren_depth = 0;
                    for (size_t j = paren_start; j < input.size(); ++j) {
                        if (input[j] == '(') paren_depth++;
                        else if (input[j] == ')') {
                            paren_depth--;
                            if (paren_depth == 0) {
                                paren_end = j;
                                break;
                            }
                        }
                    }

                    if (paren_end != std::string::npos && paren_end + 1 < input.size() && input[paren_end + 1] == '{') {
                        std::string args_part = input.substr(paren_start + 1, paren_end - paren_start - 1);
                        size_t content_start = paren_end + 1;
                        int brace_depth = 0;
                        int content_end = -1;

                        for (size_t j = content_start; j < input.size(); ++j) {
                            if (input[j] == '{') brace_depth++;
                            else if (input[j] == '}') {
                                brace_depth--;
                                if (brace_depth == 0) {
                                    content_end = j;
                                    break;
                                }
                            }
                        }

                        if (content_end != -1) {
                            size_t semicolon_pos = input.find(';', content_end + 1);
                            bool valid_semicolon = (semicolon_pos != std::string::npos && 
                                trim(input.substr(content_end + 1, semicolon_pos - (content_end + 1))).empty());

                            if (valid_semicolon) {
                                std::string inner_content = input.substr(content_start + 1, content_end - content_start - 1);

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
                                } else if (plugin_name == "size") {
                                    writer.write_byte(static_cast<uint8_t>(OpCode::SizeText));
                                    writer.write_raw_string(args_part);
                                    parse_inline_recursive(inner_content, writer);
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
                                }

                                i = semicolon_pos + 1;
                                continue;
                            }
                        }
                    }
                }
            }
        }

        size_t next_special = input.size();
        size_t next_amp = input.find('&', i);
        size_t next_strike = input.find("%%", i);

        if (next_amp != std::string::npos && next_amp < next_special) next_special = next_amp;
        if (next_strike != std::string::npos && next_strike < next_special) next_special = next_strike;

        std::string plain_text = input.substr(i, next_special - i);
        if (!plain_text.empty()) {
            writer.write_byte(static_cast<uint8_t>(OpCode::TextBegin));
            writer.write_raw_string(plain_text);
            writer.write_byte(static_cast<uint8_t>(OpCode::TextEnd));
        }
        i = next_special;
    }
}

std::string InlineParser::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}