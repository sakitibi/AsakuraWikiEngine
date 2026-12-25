#include "function_runtime.h"
#include "vm_stream_reader.h"
#include "value_evaluator.h"
#include "../../shared_include/opcode.h"

namespace {
    std::string trim_ws(const std::string& s) {
        size_t first = s.find_first_not_of(" \t\n\r");
        if (first == std::string::npos) return "";
        size_t last = s.find_last_not_of(" \t\n\r");
        return s.substr(first, (last - first + 1));
    }

    bool read_u32_le_safe(const uint8_t* data, size_t size, size_t& offset, uint32_t& out) {
        if (!VmStreamReader::can_read(data, size, offset, 4)) return false;
        out = static_cast<uint32_t>(data[offset]) |
              (static_cast<uint32_t>(data[offset + 1]) << 8) |
              (static_cast<uint32_t>(data[offset + 2]) << 16) |
              (static_cast<uint32_t>(data[offset + 3]) << 24);
        offset += 4;
        return true;
    }

    void skip_encoded_type(const uint8_t* data, size_t size, size_t& offset) {
        uint8_t tag = 0;
        if (!VmStreamReader::read_u8(data, size, offset, tag)) {
            return;
        }

        if (tag == 0x53) {
            uint8_t prim_code = 0;
            (void)VmStreamReader::read_u8(data, size, offset, prim_code);
        } else if (tag == 0x51) {
            uint16_t count = 0;
            if (!VmStreamReader::read_u16_le(data, size, offset, count)) return;
            for (uint16_t i = 0; i < count && offset < size; ++i) {
                skip_encoded_type(data, size, offset);
            }
        } else if (tag == 0x54) {
            skip_encoded_type(data, size, offset);
            skip_encoded_type(data, size, offset);
        } else if (tag == 0x52) {
            uint16_t field_count = 0;
            if (!VmStreamReader::read_u16_le(data, size, offset, field_count)) return;
            for (uint16_t i = 0; i < field_count && offset < size; ++i) {
                (void)VmStreamReader::read_string(data, size, offset);
                skip_encoded_type(data, size, offset);
            }
            if (offset < size && data[offset] == 0x54) {
                skip_encoded_type(data, size, offset);
            }
        }
    }
}

const VmFunctionDef* FunctionRuntime::find_function(
    const std::string& name,
    const std::map<std::string, VmFunctionDef>* functions
) {
    if (!functions) return nullptr;
    auto it = functions->find(name);
    if (it != functions->end()) {
        return &it->second;
    }
    return nullptr;
}

ConstValue FunctionRuntime::eval_target_path(
    const std::string& expr,
    const std::map<std::string, ConstValue>& globals,
    const std::map<std::string, ConstValue>* locals
) {
    std::string trimmed = trim_ws(expr);
    if (trimmed.empty()) return ConstValue{};

    size_t sep = trimmed.find_first_of(".[");
    std::string root_name = (sep == std::string::npos)
        ? trimmed
        : trim_ws(trimmed.substr(0, sep));
    std::string rest_path = (sep == std::string::npos)
        ? ""
        : trimmed.substr(sep);

    const ConstValue* root_val = nullptr;
    if (locals) {
        auto lit = locals->find(root_name);
        if (lit != locals->end()) {
            root_val = &lit->second;
        }
    }
    if (!root_val) {
        auto git = globals.find(root_name);
        if (git != globals.end()) {
            root_val = &git->second;
        }
    }
    if (!root_val) return ConstValue{};

    if (rest_path.empty()) {
        return *root_val;
    }

    std::map<std::string, ConstValue> combined = globals;
    if (locals) {
        for (const auto& kv : *locals) {
            combined[kv.first] = kv.second;
        }
    }
    return ValueEvaluator::resolve_path(*root_val, rest_path, combined);
}

void FunctionRuntime::handle_function_decl(
    VmExecContext& ctx,
    size_t& offset
) {
    std::string func_name = VmStreamReader::read_string(ctx.data, ctx.size, offset);
    skip_encoded_type(ctx.data, ctx.size, offset);

    uint16_t param_count = 0;
    if (!VmStreamReader::read_u16_le(ctx.data, ctx.size, offset, param_count)) {
        offset = ctx.size;
        return;
    }

    std::vector<std::string> params;
    params.reserve(param_count);
    for (uint16_t i = 0; i < param_count && offset < ctx.size; ++i) {
        params.push_back(VmStreamReader::read_string(ctx.data, ctx.size, offset));
        skip_encoded_type(ctx.data, ctx.size, offset);
    }

    uint32_t body_size = 0;
    if (!read_u32_le_safe(ctx.data, ctx.size, offset, body_size)) {
        offset = ctx.size;
        return;
    }

    size_t body_start = offset;
    size_t body_end = VmStreamReader::can_read(ctx.data, ctx.size, offset, body_size)
        ? (offset + body_size)
        : ctx.size;

    VmFunctionDef fn;
    fn.name = func_name;
    fn.param_names = std::move(params);
    fn.body_start = body_start;
    fn.body_end = body_end;
    if (ctx.functions) {
        fn.child_functions = *ctx.functions;
        (*ctx.functions)[func_name] = fn;
    }

    offset = body_end;
}

void FunctionRuntime::handle_return_stmt(
    VmExecContext& ctx,
    size_t& offset
) {
    std::string target = VmStreamReader::read_string(ctx.data, ctx.size, offset);
    static const std::map<std::string, ConstValue> empty_globals;
    const auto& globals_ref = ctx.globals ? *ctx.globals : empty_globals;

    ctx.return_value = eval_target_path(target, globals_ref, ctx.locals);
    ctx.has_returned = true;
}

ConstValue FunctionRuntime::invoke_function_call(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& globals,
    std::map<std::string, ConstValue>* locals,
    std::map<std::string, VmFunctionDef>* functions,
    const BodyExecutorFn& exec_body
) {
    std::string func_name = VmStreamReader::read_string(data, size, offset);
    uint16_t arg_count = 0;
    if (!VmStreamReader::read_u16_le(data, size, offset, arg_count)) {
        return ConstValue{};
    }

    std::vector<std::string> arg_exprs;
    arg_exprs.reserve(arg_count);
    for (uint16_t i = 0; i < arg_count && offset < size; ++i) {
        std::string arg_expr = VmStreamReader::read_string(data, size, offset);
        skip_encoded_type(data, size, offset);
        arg_exprs.push_back(std::move(arg_expr));
    }

    std::vector<ConstValue> evaluated_args;
    evaluated_args.reserve(arg_exprs.size());
    for (const auto& arg_expr : arg_exprs) {
        evaluated_args.push_back(eval_target_path(arg_expr, globals, locals));
    }

    const VmFunctionDef* fn = find_function(func_name, functions);
    if (!fn || !exec_body) {
        return ConstValue{};
    }

    std::map<std::string, ConstValue> call_locals;
    for (size_t i = 0; i < fn->param_names.size() && i < evaluated_args.size(); ++i) {
        call_locals[fn->param_names[i]] = evaluated_args[i];
    }

    std::map<std::string, VmFunctionDef> call_functions = fn->child_functions;
    call_functions[fn->name] = *fn;

    VmExecContext fn_ctx;
    fn_ctx.design_color = design_color;
    fn_ctx.data = data;
    fn_ctx.size = size;
    fn_ctx.globals = &globals;
    fn_ctx.locals = &call_locals;
    fn_ctx.functions = &call_functions;
    fn_ctx.has_returned = false;

    size_t body_pc = fn->body_start;
    exec_body(fn_ctx, body_pc, fn->body_end);

    return fn_ctx.has_returned ? fn_ctx.return_value : ConstValue{};
}