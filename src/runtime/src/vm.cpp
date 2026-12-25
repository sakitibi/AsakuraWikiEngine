#include "vm.h"
#include "vm_stream_reader.h"
#include "vm_variable_executor.h"
#include "block_renderer.h"
#include "inline_renderer.h"
#include "value_evaluator.h"
#include "function_runtime.h"
#include "../../shared_include/opcode.h"
#include <sstream>

std::string WikiVM::render(const std::string design_color, const uint8_t* data, size_t size) {
    if (!data || size == 0) return "";
    std::ostringstream html;
    size_t offset = 0;
    std::map<std::string, ConstValue> constants;
    std::map<std::string, VmFunctionDef> functions;

    while (offset < size) {
        size_t before = offset;
        html << render_node(design_color, data, size, offset, constants, functions);
        if (offset <= before) break;
    }

    return html.str();
}

std::string WikiVM::render_node(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    std::map<std::string, VmFunctionDef>& functions
) {
    uint8_t raw_op = 0;
    if (!VmStreamReader::read_u8(data, size, offset, raw_op)) return "";

    OpCode op = static_cast<OpCode>(raw_op);

    ValueEvaluator::NodeRenderer next_node_with_fns = [&functions](
        const std::string& dc,
        const uint8_t* d,
        size_t s,
        size_t& off,
        std::map<std::string, ConstValue>& c,
        std::map<std::string, VmFunctionDef>* fns
    ) -> std::string {
        std::map<std::string, VmFunctionDef>& target_fns = fns ? *fns : functions;
        return WikiVM::render_node(dc, d, s, off, c, target_fns);
    };

    std::function<std::string(
        const std::string&,
        const uint8_t*,
        size_t,
        size_t&,
        std::map<std::string, ConstValue>&
    )> next_node_5 = [&next_node_with_fns](
        const std::string& dc,
        const uint8_t* d,
        size_t s,
        size_t& off,
        std::map<std::string, ConstValue>& c
    ) -> std::string {
        return next_node_with_fns(dc, d, s, off, c, nullptr);
    };

    switch (op) {
        case OpCode::TextBegin:
            return InlineRenderer::render_text(data, size, offset);
        case OpCode::CenterAlign:
            return BlockRenderer::render_aligned_line(design_color, data, size, offset, constants, "center", next_node_5);
        case OpCode::RightAlign:
            return BlockRenderer::render_aligned_line(design_color, data, size, offset, constants, "right", next_node_5);
        case OpCode::LeftAlign:
            return BlockRenderer::render_aligned_line(design_color, data, size, offset, constants, "left", next_node_5);
        case OpCode::ColorText:
            return InlineRenderer::render_color(design_color, data, size, offset, constants, next_node_5);
        case OpCode::SizeText:
            return InlineRenderer::render_size(design_color, data, size, offset, constants, next_node_5);
        case OpCode::Strikethrough:
            return InlineRenderer::render_strikethrough(design_color, data, size, offset, constants, next_node_5);
        case OpCode::BoldText:
            return InlineRenderer::render_bold(design_color, data, size, offset, constants, next_node_5);
        case OpCode::ItalicText:
            return InlineRenderer::render_italic(design_color, data, size, offset, constants, next_node_5);
        case OpCode::LinkText:
            return InlineRenderer::render_link(design_color, data, size, offset, constants, next_node_5);
        case OpCode::Heading1:
            return BlockRenderer::render_heading(1, design_color, data, size, offset, constants, next_node_5);
        case OpCode::Heading2:
            return BlockRenderer::render_heading(2, design_color, data, size, offset, constants, next_node_5);
        case OpCode::Heading3:
            return BlockRenderer::render_heading(3, design_color, data, size, offset, constants, next_node_5);
        case OpCode::ConstDecl:
            return VmVariableExecutor::handle_const_decl(
                design_color, data, size, offset, constants, next_node_with_fns, &functions
            );
        case OpCode::Accordion:
            return BlockRenderer::render_accordion(design_color, data, size, offset, constants, next_node_5);
        case OpCode::VarUse:
            return VmVariableExecutor::handle_var_use(data, size, offset, constants);
        case OpCode::LetDecl:
            return VmVariableExecutor::handle_let_decl(
                design_color, data, size, offset, constants, next_node_with_fns, &functions
            );
        case OpCode::Reassign:
            return VmVariableExecutor::handle_reassign(
                design_color, data, size, offset, constants, next_node_with_fns, &functions
            );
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
                    std::map<std::string, ConstValue> fn_vars =
                        fn_ctx.globals ? *fn_ctx.globals : std::map<std::string, ConstValue>{};
                    if (fn_ctx.locals) {
                        for (const auto& kv : *fn_ctx.locals) {
                            fn_vars[kv.first] = kv.second;
                        }
                    }

                    while (pc < end_pc && pc < fn_ctx.size && !fn_ctx.has_returned) {
                        size_t before = pc;
                        uint8_t raw = 0;
                        if (!VmStreamReader::read_u8(fn_ctx.data, fn_ctx.size, pc, raw)) break;
                        OpCode inner_op = static_cast<OpCode>(raw);
                        if (inner_op == OpCode::FunctionDecl) {
                            VmExecContext inner_ctx = fn_ctx;
                            inner_ctx.globals = &fn_vars;
                            FunctionRuntime::handle_function_decl(inner_ctx, pc);
                            fn_ctx.functions = inner_ctx.functions;
                        } else if (inner_op == OpCode::ReturnStmt) {
                            VmExecContext ret_ctx = fn_ctx;
                            ret_ctx.globals = &fn_vars;
                            FunctionRuntime::handle_return_stmt(ret_ctx, pc);
                            fn_ctx.return_value = ret_ctx.return_value;
                            fn_ctx.has_returned = ret_ctx.has_returned;
                        } else {
                            pc = before;
                            std::map<std::string, VmFunctionDef> fallback_fns;
                            std::map<std::string, VmFunctionDef>& fn_map =
                                fn_ctx.functions ? *fn_ctx.functions : fallback_fns;
                            (void)WikiVM::render_node(
                                fn_ctx.design_color,
                                fn_ctx.data,
                                fn_ctx.size,
                                pc,
                                fn_vars,
                                fn_map
                            );
                            if (fn_ctx.locals) {
                                for (auto& kv : *fn_ctx.locals) {
                                    auto mit = fn_vars.find(kv.first);
                                    if (mit != fn_vars.end()) {
                                        kv.second = mit->second;
                                    }
                                }
                            }
                            if (fn_ctx.globals) {
                                for (const auto& kv : fn_vars) {
                                    if (!fn_ctx.locals || fn_ctx.locals->find(kv.first) == fn_ctx.locals->end()) {
                                        (*fn_ctx.globals)[kv.first] = kv.second;
                                    }
                                }
                            }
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
}