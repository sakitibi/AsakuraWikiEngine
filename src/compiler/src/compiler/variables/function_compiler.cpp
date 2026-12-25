#include "function_compiler.h"
#include "const_value_encoder.h"
#include "const_syntax_utils.h"
#include "type/type_parser.h"
#include "encoded_type_writer.h"
#include "../../../../shared_include/opcode.h"
#include <limits>
#include <utility>

FunctionCompiler::FunctionCompiler()
    : current_scope_(std::make_shared<VariableScope>()) {}

const std::string& FunctionCompiler::last_error() const {
    if (!last_error_.empty()) {
        return last_error_;
    }
    for (auto s = current_scope_; s != nullptr; s = s->parent()) {
        if (!s->last_error().empty()) {
            return s->last_error();
        }
    }
    return last_error_;
}

void FunctionCompiler::enter_scope() {
    current_scope_ = std::make_shared<VariableScope>(current_scope_);
}

void FunctionCompiler::exit_scope() {
    if (current_scope_ && current_scope_->parent()) {
        current_scope_ = current_scope_->parent();
    }
}

void FunctionCompiler::set_function_return_type(const std::shared_ptr<TypeInfo>& ret_type) {
    return_type_stack_.push_back(ret_type);
}

void FunctionCompiler::clear_function_return_type() {
    if (!return_type_stack_.empty()) {
        return_type_stack_.pop_back();
    }
}

std::shared_ptr<TypeInfo> FunctionCompiler::current_function_return_type() const {
    return return_type_stack_.empty() ? nullptr : return_type_stack_.back();
}

bool FunctionCompiler::try_parse_function_header(
    const std::vector<std::string>& lines,
    int& index,
    ParsedFunctionHeader& out_header,
    int& out_brace_level,
    BytecodeEmitter& header_writer
) {
    last_error_.clear();
    if (index < 0 || index >= static_cast<int>(lines.size())) return false;

    std::string trimmed = ConstSyntaxUtils::trim(lines[index]);
    bool looks_like_function = (trimmed.rfind("#function(", 0) == 0);

    std::string syntax_err;
    if (!FunctionSyntaxParser::is_function_header_line(lines[index], out_header, out_brace_level, &syntax_err)) {
        if (looks_like_function) {
            last_error_ = syntax_err.empty() ? "Invalid #function header syntax" : syntax_err;
            current_scope_->set_error(last_error_);
        }
        return false;
    }

    if (out_header.params.size() > std::numeric_limits<uint16_t>::max()) {
        last_error_ = "Too many parameters in #function: " + out_header.func_name;
        current_scope_->set_error(last_error_);
        return false;
    }

    auto ret_type = TypeParser::parse_type(out_header.return_type_str);
    if (!ret_type) {
        last_error_ = "Invalid function return type: " + out_header.return_type_str;
        current_scope_->set_error(last_error_);
        return false;
    }

    FunctionEntry fn_entry;
    fn_entry.name = out_header.func_name;
    fn_entry.return_type = ret_type;

    std::vector<std::pair<std::string, std::shared_ptr<TypeInfo>>> parsed_params;
    parsed_params.reserve(out_header.params.size());
    for (const auto& p : out_header.params) {
        auto p_type = TypeParser::parse_type(p.type_str);
        if (!p_type) {
            last_error_ = "Invalid parameter type: " + p.type_str;
            current_scope_->set_error(last_error_);
            return false;
        }
        fn_entry.params.push_back(FunctionParam{p.name, p_type});
        parsed_params.emplace_back(p.name, p_type);
    }

    if (!current_scope_->declare_function(fn_entry)) {
        last_error_ = current_scope_->last_error();
        return false;
    }

    enter_scope();
    for (const auto& kv : parsed_params) {
        if (!current_scope_->declare(kv.first, VariableKind::Param, kv.second)) {
            last_error_ = current_scope_->last_error();
            exit_scope();
            return false;
        }
    }
    set_function_return_type(ret_type);

    header_writer.write_byte(static_cast<uint8_t>(OpCode::FunctionDecl));
    header_writer.write_raw_string(out_header.func_name);
    EncodedTypeWriter::write_encoded_type(header_writer, ret_type, out_header.return_type_str);

    ConstValueEncoder::write_u16_le(header_writer, static_cast<uint16_t>(parsed_params.size()));
    for (size_t i = 0; i < parsed_params.size(); ++i) {
        header_writer.write_raw_string(parsed_params[i].first);
        EncodedTypeWriter::write_encoded_type(
            header_writer,
            parsed_params[i].second,
            out_header.params[i].type_str
        );
    }

    index++;
    return true;
}

bool FunctionCompiler::try_parse_return(
    const std::vector<std::string>& lines,
    int& index,
    BytecodeEmitter& writer
) {
    last_error_.clear();
    if (index < 0 || index >= static_cast<int>(lines.size())) return false;

    std::string trimmed = ConstSyntaxUtils::trim(lines[index]);
    bool looks_like_return = (trimmed.rfind("#return(", 0) == 0);

    std::string target;
    std::string syntax_err;
    if (!FunctionSyntaxParser::parse_return_statement(lines[index], target, &syntax_err)) {
        if (looks_like_return) {
            last_error_ = syntax_err.empty() ? "Invalid #return statement syntax" : syntax_err;
            current_scope_->set_error(last_error_);
        }
        return false;
    }

    auto expected_ret = current_function_return_type();
    if (!expected_ret) {
        last_error_ = "#return used outside of #function";
        current_scope_->set_error(last_error_);
        return false;
    }

    auto target_type = current_scope_->resolve_target_type(target);
    if (!target_type) {
        last_error_ = "#return target must be a declared variable/parameter or valid path: " + target;
        current_scope_->set_error(last_error_);
        return false;
    }

    if (!VariableScope::are_types_equal(target_type, expected_ret)) {
        last_error_ = "#return type mismatch for target: " + target;
        current_scope_->set_error(last_error_);
        return false;
    }

    writer.write_byte(static_cast<uint8_t>(OpCode::ReturnStmt));
    writer.write_raw_string(target);

    index++;
    return true;
}

bool FunctionCompiler::try_emit_func_call_for_type(
    const std::string& raw_value,
    const std::shared_ptr<TypeInfo>& expected_type,
    BytecodeEmitter& writer,
    bool& handled_as_call
) {
    last_error_.clear();
    handled_as_call = false;
    ParsedFuncCallSyntax call;
    if (!FunctionSyntaxParser::parse_func_call_expr(raw_value, call)) {
        return true;
    }
    handled_as_call = true;

    const FunctionEntry* fn = current_scope_->find_function(call.func_name);
    if (!fn) {
        last_error_ = "Undeclared function in func-call: " + call.func_name;
        current_scope_->set_error(last_error_);
        return false;
    }

    if (call.args.size() != fn->params.size()) {
        last_error_ = "Argument count mismatch for function: " + call.func_name;
        current_scope_->set_error(last_error_);
        return false;
    }

    if (call.args.size() > std::numeric_limits<uint16_t>::max()) {
        last_error_ = "Too many arguments in func-call: " + call.func_name;
        current_scope_->set_error(last_error_);
        return false;
    }

    std::vector<std::shared_ptr<TypeInfo>> resolved_arg_types;
    resolved_arg_types.reserve(call.args.size());
    for (size_t i = 0; i < call.args.size(); ++i) {
        auto arg_type = current_scope_->resolve_target_type(call.args[i]);
        if (!arg_type) {
            last_error_ = "Invalid or undeclared argument in func-call: " + call.args[i];
            current_scope_->set_error(last_error_);
            return false;
        }
        if (!VariableScope::are_types_equal(arg_type, fn->params[i].type_info)) {
            last_error_ = "Argument type mismatch in func-call: " + call.args[i];
            current_scope_->set_error(last_error_);
            return false;
        }
        resolved_arg_types.push_back(arg_type);
    }

    if (expected_type && !VariableScope::are_types_equal(fn->return_type, expected_type)) {
        last_error_ = "Return type mismatch for function: " + call.func_name;
        current_scope_->set_error(last_error_);
        return false;
    }

    writer.write_byte(static_cast<uint8_t>(OpCode::FunctionCall));
    writer.write_raw_string(call.func_name);
    ConstValueEncoder::write_u16_le(writer, static_cast<uint16_t>(call.args.size()));
    for (size_t i = 0; i < call.args.size(); ++i) {
        writer.write_raw_string(call.args[i]);
        EncodedTypeWriter::write_encoded_type(writer, resolved_arg_types[i], "string");
    }
    return true;
}