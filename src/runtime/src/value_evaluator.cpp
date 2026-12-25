#include "value_evaluator.h"
#include "primitive_decoder.h"
#include "path_resolver.h"
#include "function_runtime.h"
#include "vm_stream_reader.h"
#include "../../shared_include/opcode.h"

namespace {
    void execute_non_control_node_in_function(
        VmExecContext& fn_ctx,
        size_t& pc,
        size_t before_op_pc,
        const ValueEvaluator::NodeRenderer& render_node
    ) {
        if (!render_node) {
            pc = fn_ctx.size;
            return;
        }

        pc = before_op_pc;
        std::map<std::string, ConstValue> merged_vars =
            fn_ctx.globals ? *fn_ctx.globals : std::map<std::string, ConstValue>{};
        if (fn_ctx.locals) {
            for (const auto& kv : *fn_ctx.locals) {
                merged_vars[kv.first] = kv.second;
            }
        }

        (void)render_node(
            fn_ctx.design_color,
            fn_ctx.data,
            fn_ctx.size,
            pc,
            merged_vars,
            fn_ctx.functions
        );

        if (fn_ctx.locals) {
            for (auto& kv : *fn_ctx.locals) {
                auto mit = merged_vars.find(kv.first);
                if (mit != merged_vars.end()) {
                    kv.second = mit->second;
                }
            }
        }
        if (fn_ctx.globals) {
            for (const auto& kv : merged_vars) {
                if (!fn_ctx.locals || fn_ctx.locals->find(kv.first) == fn_ctx.locals->end()) {
                    (*fn_ctx.globals)[kv.first] = kv.second;
                }
            }
        }
    }
}

std::string ValueEvaluator::read_string(const uint8_t* data, size_t size, size_t& offset) {
    if (!data || offset >= size) return "";
    uint8_t len = data[offset++];
    if (offset + len > size) {
        offset = size;
        return "";
    }
    std::string str(reinterpret_cast<const char*>(&data[offset]), len);
    offset += len;
    return str;
}

ConstValue ValueEvaluator::normalize_primitive_if_needed(
    const ConstValue& val,
    const std::string& declared_type
) {
    return PrimitiveDecoder::normalize_if_needed(val, declared_type);
}

ConstValue ValueEvaluator::evaluate_complex_value(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    size_t end_offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node,
    std::map<std::string, VmFunctionDef>* functions
) {
    ConstValue val;
    if (!data || size == 0) return val;
    if (end_offset > size) end_offset = size;
    if (offset >= end_offset) return val;

    NodeRenderer child_renderer = [&render_node, functions](
        const std::string& dc,
        const uint8_t* d,
        size_t s,
        size_t& off,
        std::map<std::string, ConstValue>& c,
        std::map<std::string, VmFunctionDef>* fns
    ) -> std::string {
        if (!render_node) return "";
        return render_node(dc, d, s, off, c, fns ? fns : functions);
    };

    uint8_t marker = data[offset++];
    if (marker == 0x51) {
        val.type = ValueType::Array;
        if (offset + 2 > end_offset) {
            offset = end_offset;
            return val;
        }
        uint16_t count = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
        offset += 2;

        for (uint16_t i = 0; i < count && offset < end_offset; ++i) {
            size_t before = offset;
            val.array_elements.push_back(
                evaluate_complex_value(
                    design_color, data, size, offset, end_offset, constants, child_renderer, functions
                )
            );
            if (offset <= before) {
                offset = end_offset;
                break;
            }
        }
    }
    else if (marker == 0x52) {
        val.type = ValueType::Object;
        if (offset + 2 > end_offset) {
            offset = end_offset;
            return val;
        }
        uint16_t count = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
        offset += 2;

        for (uint16_t i = 0; i < count && offset < end_offset; ++i) {
            size_t before = offset;
            std::string key = read_string(data, end_offset, offset);
            ConstValue fieldVal = evaluate_complex_value(
                design_color, data, size, offset, end_offset, constants, child_renderer, functions
            );
            val.object_fields[key] = fieldVal;
            if (offset <= before) {
                offset = end_offset;
                break;
            }
        }
    }
    else if (marker == 0x53) {
        auto primitive_renderer = [&child_renderer](
            const std::string& dc,
            const uint8_t* d,
            size_t s,
            size_t& off,
            std::map<std::string, ConstValue>& c
        ) -> std::string {
            if (!child_renderer) return "";
            return child_renderer(dc, d, s, off, c, nullptr);
        };
        return PrimitiveDecoder::decode(
            design_color, data, size, offset, end_offset, constants, primitive_renderer
        );
    }
    else if (marker == static_cast<uint8_t>(OpCode::VarUse)) {
        std::string var_name = read_string(data, end_offset, offset);
        std::string var_path = read_string(data, end_offset, offset);

        auto it = constants.find(var_name);
        if (it == constants.end()) {
            return val;
        }
        if (var_path.empty()) {
            return it->second;
        }
        return resolve_path(it->second, var_path, constants);
    }
    else if (marker == static_cast<uint8_t>(OpCode::FunctionCall)) {
        std::map<std::string, VmFunctionDef> local_functions;
        std::map<std::string, VmFunctionDef>* active_functions = functions ? functions : &local_functions;

        FunctionRuntime::BodyExecutorFn body_exec = [&render_node](
            VmExecContext& fn_ctx,
            size_t& pc,
            size_t end_pc
        ) {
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
                    execute_non_control_node_in_function(fn_ctx, pc, before, render_node);
                }
                if (pc <= before) break;
            }
        };

        return FunctionRuntime::invoke_function_call(
            design_color, data, size, offset, constants, nullptr, active_functions, body_exec
        );
    }
    else {
        if (offset > 0) {
            offset--;
        }
    }

    return val;
}

ConstValue ValueEvaluator::resolve_path(
    const ConstValue& root,
    const std::string& path,
    const std::map<std::string, ConstValue>& constants
) {
    return PathResolver::resolve(root, path, constants);
}