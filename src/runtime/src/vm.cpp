#include "vm.h"
#include "vm_stream_reader.h"
#include "block_renderer.h"
#include "inline_renderer.h"
#include "value_evaluator.h"
#include "function_runtime.h"
#include "../../shared_include/opcode.h"
#include <sstream>

static std::map<std::string, VmFunctionDef> functions;

namespace {
    constexpr uint8_t TYPE_CODE_EXTENDED_NAME = 0xFE;

    std::string type_code_to_string(uint8_t code) {
        switch (code) {
            case 0x02: return "number";
            case 0x03: return "boolean";
            case 0x04: return "null";
            case 0x05: return "undefined";
            case 0x01:
            default:   return "string";
        }
    }

    void skip_encoded_type_if_present(
        const uint8_t* data,
        size_t size,
        size_t& offset,
        uint8_t first_code
    ) {
        if (first_code == 0x54) {
            uint8_t key_code = 0;
            if (VmStreamReader::read_u8(data, size, offset, key_code)) {
                skip_encoded_type_if_present(data, size, offset, key_code);
            }
            uint8_t val_code = 0;
            if (VmStreamReader::read_u8(data, size, offset, val_code)) {
                skip_encoded_type_if_present(data, size, offset, val_code);
            }
        } else if (first_code == 0x51) {
            uint16_t count = 0;
            if (!VmStreamReader::read_u16_le(data, size, offset, count)) return;
            for (uint16_t i = 0; i < count && offset < size; ++i) {
                uint8_t child_code = 0;
                if (!VmStreamReader::read_u8(data, size, offset, child_code)) return;
                skip_encoded_type_if_present(data, size, offset, child_code);
            }
        } else if (first_code == 0x52) {
            uint16_t count = 0;
            if (!VmStreamReader::read_u16_le(data, size, offset, count)) return;
            for (uint16_t i = 0; i < count && offset < size; ++i) {
                (void)VmStreamReader::read_string(data, size, offset);
                uint8_t field_code = 0;
                if (!VmStreamReader::read_u8(data, size, offset, field_code)) return;
                skip_encoded_type_if_present(data, size, offset, field_code);
            }
            uint8_t next_code = 0;
            if (VmStreamReader::read_u8(data, size, offset, next_code)) {
                if (next_code == 0x54) {
                    skip_encoded_type_if_present(data, size, offset, next_code);
                } else if (offset > 0) {
                    offset--;
                }
            }
        } else if (first_code == 0x53) {
            uint8_t prim_code = 0;
            (void)VmStreamReader::read_u8(data, size, offset, prim_code);
        }
    }
}

std::string WikiVM::render(const std::string design_color, const uint8_t* data, size_t size) {
    if (!data || size == 0) return "";
    std::ostringstream html;
    size_t offset = 0;
    std::map<std::string, ConstValue> constants;

    while (offset < size) {
        size_t before = offset;
        html << render_node(design_color, data, size, offset, constants);
        if (offset <= before) break;
    }

    return html.str();
}

std::string WikiVM::render_node(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants
) {
    uint8_t raw_op = 0;
    if (!VmStreamReader::read_u8(data, size, offset, raw_op)) return "";

    OpCode op = static_cast<OpCode>(raw_op);
    auto next_node = [](const std::string& dc, const uint8_t* d, size_t s, size_t& off, std::map<std::string, ConstValue>& c) {
        return WikiVM::render_node(dc, d, s, off, c);
    };

    switch (op) {
        case OpCode::TextBegin:
            return InlineRenderer::render_text(data, size, offset);
        case OpCode::CenterAlign:
            return BlockRenderer::render_aligned_line(design_color, data, size, offset, constants, "center", next_node);
        case OpCode::RightAlign:
            return BlockRenderer::render_aligned_line(design_color, data, size, offset, constants, "right", next_node);
        case OpCode::LeftAlign:
            return BlockRenderer::render_aligned_line(design_color, data, size, offset, constants, "left", next_node);
        case OpCode::ColorText:
            return InlineRenderer::render_color(design_color, data, size, offset, constants, next_node);
        case OpCode::SizeText:
            return InlineRenderer::render_size(design_color, data, size, offset, constants, next_node);
        case OpCode::Strikethrough:
            return InlineRenderer::render_strikethrough(design_color, data, size, offset, constants, next_node);
        case OpCode::BoldText:
            return InlineRenderer::render_bold(design_color, data, size, offset, constants, next_node);
        case OpCode::ItalicText:
            return InlineRenderer::render_italic(design_color, data, size, offset, constants, next_node);
        case OpCode::LinkText:
            return InlineRenderer::render_link(design_color, data, size, offset, constants, next_node);
        case OpCode::Heading1:
            return BlockRenderer::render_heading(1, design_color, data, size, offset, constants, next_node);
        case OpCode::Heading2:
            return BlockRenderer::render_heading(2, design_color, data, size, offset, constants, next_node);
        case OpCode::Heading3:
            return BlockRenderer::render_heading(3, design_color, data, size, offset, constants, next_node);
        case OpCode::ConstDecl: {
            std::string varName = VmStreamReader::read_string(data, size, offset);

            uint8_t type_code = 0x01;
            if (!VmStreamReader::read_u8(data, size, offset, type_code)) break;

            std::string varType;
            if (type_code == TYPE_CODE_EXTENDED_NAME) {
                std::string extType = VmStreamReader::read_string(data, size, offset);
                varType = extType.empty() ? "string" : extType;
            } else if (
                type_code == 0x51 || type_code == 0x52 ||
                type_code == 0x53 || type_code == 0x54
            ) {
                skip_encoded_type_if_present(data, size, offset, type_code);
                varType = "complex";
            } else {
                varType = type_code_to_string(type_code);
            }

            uint16_t val_size = 0;
            if (!VmStreamReader::read_u16_le(data, size, offset, val_size)) break;

            size_t val_end = VmStreamReader::can_read(data, size, offset, val_size) ? (offset + val_size) : size;
            ConstValue evaluatedVal = ValueEvaluator::evaluate_complex_value(
                design_color, data, size, offset, val_end, constants, next_node
            );
            constants[varName] = ValueEvaluator::normalize_primitive_if_needed(evaluatedVal, varType);

            offset = val_end;
            return "";
        }
        case OpCode::Accordion:
            return BlockRenderer::render_accordion(design_color, data, size, offset, constants, next_node);
        case OpCode::VarUse: {
            std::string varName = VmStreamReader::read_string(data, size, offset);
            std::string varPath = VmStreamReader::read_string(data, size, offset);

            auto it = constants.find(varName);
            if (it == constants.end()) {
                return "";
            }

            if (varPath.empty()) {
                if (it->second.type == ValueType::Primitive) {
                    return it->second.primitive_value;
                }
                return "[Complex Value]";
            }

            ConstValue resolved = ValueEvaluator::resolve_path(it->second, varPath, constants);
            if (resolved.type == ValueType::Primitive) {
                return resolved.primitive_value;
            }
            if (resolved.type == ValueType::Array || resolved.type == ValueType::Object) {
                return "[Complex Value]";
            }
            return "";
        }
        case OpCode::LetDecl: {
            std::string varName = VmStreamReader::read_string(data, size, offset);

            uint8_t type_code = 0x01;
            if (!VmStreamReader::read_u8(data, size, offset, type_code)) break;

            std::string varType;
            if (type_code == TYPE_CODE_EXTENDED_NAME) {
                std::string extType = VmStreamReader::read_string(data, size, offset);
                varType = extType.empty() ? "string" : extType;
            } else if (
                type_code == 0x51 || type_code == 0x52 ||
                type_code == 0x53 || type_code == 0x54
            ) {
                skip_encoded_type_if_present(data, size, offset, type_code);
                varType = "complex";
            } else {
                varType = type_code_to_string(type_code);
            }

            uint16_t val_size = 0;
            if (!VmStreamReader::read_u16_le(data, size, offset, val_size)) break;

            size_t val_end = VmStreamReader::can_read(data, size, offset, val_size) ? (offset + val_size) : size;
            ConstValue evaluatedVal = ValueEvaluator::evaluate_complex_value(
                design_color, data, size, offset, val_end, constants, next_node
            );
            constants[varName] = ValueEvaluator::normalize_primitive_if_needed(evaluatedVal, varType);

            offset = val_end;
            return "";
        }
        case OpCode::Reassign: {
            std::string varName = VmStreamReader::read_string(data, size, offset);

            uint16_t val_size = 0;
            if (!VmStreamReader::read_u16_le(data, size, offset, val_size)) break;

            size_t val_end = VmStreamReader::can_read(data, size, offset, val_size) ? (offset + val_size) : size;
            ConstValue evaluatedVal = ValueEvaluator::evaluate_complex_value(
                design_color, data, size, offset, val_end, constants, next_node
            );

            auto it = constants.find(varName);
            if (it != constants.end()) {
                std::string prev_type = (it->second.type == ValueType::Primitive) ? "primitive" : "complex";
                constants[varName] = ValueEvaluator::normalize_primitive_if_needed(evaluatedVal, prev_type);
            } else {
                constants[varName] = evaluatedVal;
            }

            offset = val_end;
            return "";
        }
        case OpCode::FunctionDecl: {
            VmExecContext ctx{design_color, data, size, &constants, nullptr, &functions, false, ConstValue{}};
            FunctionRuntime::handle_function_decl(ctx, offset);
            return "";
        }
        case OpCode::ReturnStmt: {
            VmExecContext ctx{design_color, data, size, &constants, nullptr, &functions, false, ConstValue{}};
            FunctionRuntime::handle_return_stmt(ctx, offset);
            return "";
        }
        case OpCode::FunctionCall: {
            ConstValue ret = FunctionRuntime::invoke_function_call(
                design_color, data, size, offset, constants, nullptr, &functions,
                [](VmExecContext& fn_ctx, size_t& pc, size_t end_pc) {
                    while (pc < end_pc && pc < fn_ctx.size && !fn_ctx.has_returned) {
                        size_t before = pc;
                        uint8_t raw = 0;
                        if (!VmStreamReader::read_u8(fn_ctx.data, fn_ctx.size, pc, raw)) break;
                        OpCode inner_op = static_cast<OpCode>(raw);
                        if (inner_op == OpCode::FunctionDecl) {
                            FunctionRuntime::handle_function_decl(fn_ctx, pc);
                        } else if (inner_op == OpCode::ReturnStmt) {
                            FunctionRuntime::handle_return_stmt(fn_ctx, pc);
                        } else {
                            pc = before;
                            (void)WikiVM::render_node(fn_ctx.design_color, fn_ctx.data, fn_ctx.size, pc, *fn_ctx.globals);
                        }
                        if (pc <= before) break;
                    }
                }
            );
            return (ret.type == ValueType::Primitive) ? ret.primitive_value : "";
        }
        default:
            return "";
    }

    return "";
}