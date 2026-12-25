#include "inline_parser.h"
#include "inline_syntax_utils.h"
#include "inline_func_call_parser.h"
#include "../../../shared_include/opcode.h"

void InlineParser::parse_inline_recursive(std::string input, BytecodeEmitter& writer, const std::shared_ptr<VariableScope>& scope) {
    size_t i = 0;
    while (i < input.size()) {
        while (i < input.size() && (input[i] == ' ' || input[i] == '\t' || input[i] == '\r' || input[i] == '\n')) {
            i++;
        }
        if (i >= input.size()) break;

        if (i + 1 < input.size() && input[i] == '%' && input[i + 1] == '%') {
            size_t strike_start = i;
            size_t strike_end = input.find("%%", strike_start + 2);
            if (strike_end != std::string::npos) {
                std::string inner = input.substr(strike_start + 2, strike_end - (strike_start + 2));
                writer.write_byte(static_cast<uint8_t>(OpCode::Strikethrough));
                parse_inline_recursive(inner, writer, scope);
                i = strike_end + 2;
                continue;
            }
        }

        if (input[i] == '&') {
            size_t paren_start = input.find('(', i);
            size_t brace_start = input.find('{', i);
            size_t delim_pos = input.find(';', i);

            bool has_valid_paren = (paren_start != std::string::npos && (delim_pos == std::string::npos || paren_start < delim_pos));
            bool has_valid_brace = (brace_start != std::string::npos && (delim_pos == std::string::npos || brace_start < delim_pos));

            if (has_valid_paren && (!has_valid_brace || paren_start < brace_start)) {
                std::string plugin_name = InlineSyntaxUtils::to_lower_ascii(input.substr(i + 1, paren_start - (i + 1)));

                if (plugin_name == "var-use") {
                    size_t paren_end = InlineSyntaxUtils::find_matching_paren(input, paren_start);
                    if (paren_end != std::string::npos && paren_end + 1 < input.size() && input[paren_end + 1] == ';') {
                        std::string args_part = input.substr(paren_start + 1, paren_end - paren_start - 1);
                        std::string var_name = InlineSyntaxUtils::trim(args_part);
                        std::string var_path = "";
                        size_t comma = args_part.find(',');
                        if (comma != std::string::npos) {
                            var_name = InlineSyntaxUtils::trim(args_part.substr(0, comma));
                            var_path = InlineSyntaxUtils::trim(args_part.substr(comma + 1));
                        }
                        writer.write_byte(static_cast<uint8_t>(OpCode::VarUse));
                        writer.write_raw_string(var_name);
                        writer.write_raw_string(var_path);

                        i = paren_end + 2;
                        continue;
                    }
                } else if (plugin_name == "func-call") {
                    size_t next_i = i;
                    if (InlineFuncCallParser::try_parse_and_emit(input, i, paren_start, writer, next_i, scope)) {
                        i = next_i;
                        continue;
                    }
                } else if (plugin_name == "color" || plugin_name == "size" || plugin_name == "link") {
                    size_t paren_end = InlineSyntaxUtils::find_matching_paren(input, paren_start);
                    if (paren_end != std::string::npos && paren_end + 1 < input.size() && input[paren_end + 1] == '{') {
                        std::string args_part = input.substr(paren_start + 1, paren_end - paren_start - 1);
                        size_t content_start = paren_end + 1;
                        size_t content_end = InlineSyntaxUtils::find_matching_brace(input, content_start);

                        if (content_end != std::string::npos && content_end + 1 < input.size() && input[content_end + 1] == ';') {
                            std::string inner_content = input.substr(content_start + 1, content_end - content_start - 1);

                            if (plugin_name == "color") {
                                std::string color = InlineSyntaxUtils::trim(args_part);
                                std::string bg_color = "";
                                size_t comma = args_part.find(',');
                                if (comma != std::string::npos) {
                                    color = InlineSyntaxUtils::trim(args_part.substr(0, comma));
                                    bg_color = InlineSyntaxUtils::trim(args_part.substr(comma + 1));
                                }
                                writer.write_byte(static_cast<uint8_t>(OpCode::ColorText));
                                writer.write_raw_string(color);
                                writer.write_raw_string(bg_color);
                                parse_inline_recursive(inner_content, writer, scope);
                            } else if (plugin_name == "size") {
                                writer.write_byte(static_cast<uint8_t>(OpCode::SizeText));
                                writer.write_raw_string(InlineSyntaxUtils::trim(args_part));
                                parse_inline_recursive(inner_content, writer, scope);
                            } else if (plugin_name == "link") {
                                std::string url = InlineSyntaxUtils::trim(args_part);
                                std::string hover = "";
                                size_t comma = args_part.find(',');
                                if (comma != std::string::npos) {
                                    url = InlineSyntaxUtils::trim(args_part.substr(0, comma));
                                    hover = InlineSyntaxUtils::trim(args_part.substr(comma + 1));
                                }
                                writer.write_byte(static_cast<uint8_t>(OpCode::LinkText));
                                writer.write_raw_string(url);
                                writer.write_raw_string(hover);
                                parse_inline_recursive(inner_content, writer, scope);
                            }

                            i = content_end + 2;
                            continue;
                        }
                    }
                }
            }

            if (has_valid_brace && (!has_valid_paren || brace_start < paren_start)) {
                std::string plugin_name = InlineSyntaxUtils::to_lower_ascii(input.substr(i + 1, brace_start - (i + 1)));

                if (plugin_name == "bold" || plugin_name == "italic") {
                    size_t content_end = InlineSyntaxUtils::find_matching_brace(input, brace_start);
                    if (content_end != std::string::npos && content_end + 1 < input.size() && input[content_end + 1] == ';') {
                        std::string inner_content = input.substr(brace_start + 1, content_end - brace_start - 1);

                        if (plugin_name == "bold") {
                            writer.write_byte(static_cast<uint8_t>(OpCode::BoldText));
                            parse_inline_recursive(inner_content, writer, scope);
                        } else {
                            writer.write_byte(static_cast<uint8_t>(OpCode::ItalicText));
                            parse_inline_recursive(inner_content, writer, scope);
                        }

                        i = content_end + 2;
                        continue;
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