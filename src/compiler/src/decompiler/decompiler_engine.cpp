#include "decompiler_engine.h"
#include "bytecode_reader.h"
#include "value_decompiler.h"
#include "inline_decompiler.h"
#include "function_decompiler.h"

std::string WikiDecompilerEngine::decompile_from_bytecode(const uint8_t* data, size_t size) {
    if (!data || size == 0) return "";

    std::string output = "";
    size_t offset = 0;

    parse_bytecode_recursive(data, size, offset, output, size);
    return output;
}

void WikiDecompilerEngine::parse_bytecode_recursive(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::string& output,
    size_t end_offset
) {
    std::string pending_anchor = "";
    if (end_offset == 0 || end_offset > size) end_offset = size;

    while (offset < end_offset && offset < size) {
        size_t before = offset;
        uint8_t op = 0;
        if (!BytecodeReader::read_u8(data, size, offset, op)) break;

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
                pending_anchor = BytecodeReader::read_length_and_string(data, size, offset);
                break;
            }

            case OpCode::TextBegin: {
                std::string text = BytecodeReader::read_length_and_string(data, size, offset);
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
                InlineDecompiler::parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "%%";
                break;

            case OpCode::BoldText:
                output += "&bold{";
                InlineDecompiler::parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                break;

            case OpCode::ItalicText:
                output += "&italic{";
                InlineDecompiler::parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                break;

            case OpCode::ColorText: {
                std::string color = BytecodeReader::read_length_and_string(data, size, offset);
                std::string bgcolor = BytecodeReader::read_length_and_string(data, size, offset);
                output += "&color(" + color;
                if (!bgcolor.empty()) {
                    output += "," + bgcolor;
                }
                output += "){";
                InlineDecompiler::parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                break;
            }

            case OpCode::SizeText: {
                std::string size_arg = BytecodeReader::read_length_and_string(data, size, offset);
                output += "&size(" + size_arg + "){";
                InlineDecompiler::parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                break;
            }

            case OpCode::LinkText: {
                std::string url = BytecodeReader::read_length_and_string(data, size, offset);
                std::string hover = BytecodeReader::read_length_and_string(data, size, offset);
                output += "&link(" + url;
                if (!hover.empty()) {
                    output += "," + hover;
                }
                output += "){";
                InlineDecompiler::parse_inline_bytecode(data, size, offset, output, end_offset);
                output += "};";
                break;
            }

            case OpCode::ConstDecl:
                ValueDecompiler::decompile_const_decl(data, size, offset, output);
                break;

            case OpCode::Accordion: {
                uint8_t brace_level = 0;
                uint8_t heading_level = 0;
                uint8_t is_open = 0;
                if (!BytecodeReader::read_u8(data, size, offset, brace_level)) break;
                if (!BytecodeReader::read_u8(data, size, offset, heading_level)) break;
                if (!BytecodeReader::read_u8(data, size, offset, is_open)) break;

                output += "#accordion(";

                uint16_t title_size = 0;
                if (!BytecodeReader::read_u16_le(data, size, offset, title_size)) break;

                size_t title_end = BytecodeReader::can_read(data, size, offset, title_size) ? (offset + title_size) : size;
                if (title_end > end_offset) title_end = end_offset;
                InlineDecompiler::parse_inline_bytecode(data, size, offset, output, title_end);
                offset = title_end;

                if (heading_level > 0) {
                    output += ", " + std::string(heading_level, '*');
                }
                if (!is_open) {
                    output += ", close";
                }
                output += ")";
                output += std::string(brace_level, '{') + "\n";

                uint16_t children_size = 0;
                if (!BytecodeReader::read_u16_le(data, size, offset, children_size)) break;

                size_t children_end = BytecodeReader::can_read(data, size, offset, children_size) ? (offset + children_size) : size;
                if (children_end > end_offset) children_end = end_offset;
                parse_bytecode_recursive(data, size, offset, output, children_end);
                offset = children_end;

                output += std::string(brace_level, '}') + "\n";
                break;
            }

            case OpCode::VarUse:
                ValueDecompiler::decompile_var_use(data, size, offset, output);
                break;

            case OpCode::LetDecl:
                ValueDecompiler::decompile_let_decl(data, size, offset, output);
                break;

            case OpCode::Reassign:
                ValueDecompiler::decompile_reassign(data, size, offset, output);
                break;

            case OpCode::FunctionDecl:
                FunctionDecompiler::decompile_function_decl(data, size, offset, output, end_offset);
                break;

            case OpCode::ReturnStmt:
                FunctionDecompiler::decompile_return_stmt(data, size, offset, output);
                break;

            case OpCode::FunctionCall:
                FunctionDecompiler::decompile_function_call(data, size, offset, output);
                break;

            default:
                break;
        }

        if (offset <= before) {
            offset = end_offset;
            break;
        }
    }
}