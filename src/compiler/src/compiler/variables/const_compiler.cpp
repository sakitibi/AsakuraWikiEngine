#include "const_compiler.h"
#include "const_syntax_utils.h"
#include "const_value_encoder.h"
#include "encoded_type_writer.h"
#include "function_syntax_parser.h"
#include "type/type_parser.h"
#include "type/type_validator.h"
#include <cctype>
#include "../../../../shared_include/opcode.h"

namespace {
    bool try_parse_var_use_expr(const std::string& expr, std::string& out_var_name, std::string& out_var_path) {
        std::string trimmed = ConstSyntaxUtils::trim(expr);
        if (!trimmed.empty() && trimmed.back() == ';') {
            trimmed = ConstSyntaxUtils::trim(trimmed.substr(0, trimmed.size() - 1));
        }

        const std::string prefix = "&var-use(";
        if (trimmed.size() < prefix.size() + 1 || trimmed.back() != ')') {
            return false;
        }
        for (size_t i = 0; i < prefix.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(trimmed[i])) !=
                std::tolower(static_cast<unsigned char>(prefix[i]))) {
                return false;
            }
        }

        std::string inner = trimmed.substr(prefix.size(), trimmed.size() - prefix.size() - 1);
        size_t comma = inner.find(',');
        if (comma == std::string::npos) {
            out_var_name = ConstSyntaxUtils::trim(inner);
            out_var_path.clear();
        } else {
            out_var_name = ConstSyntaxUtils::trim(inner.substr(0, comma));
            out_var_path = ConstSyntaxUtils::trim(inner.substr(comma + 1));
        }
        return !out_var_name.empty();
    }
}

std::string ConstCompiler::trim(const std::string& str) {
    return ConstSyntaxUtils::trim(str);
}

std::vector<std::string> ConstCompiler::split_top_level_args(const std::string& input) {
    return ConstSyntaxUtils::split_top_level_args(input);
}

const std::string& ConstCompiler::get_last_error() const {
    return function_compiler_.last_error();
}

bool ConstCompiler::is_array_or_object_literal(const std::string& val) {
    return ConstSyntaxUtils::is_array_or_object_literal(val);
}

void ConstCompiler::parse_complex_value(
    const std::string& raw_value,
    BytecodeEmitter& writer,
    bool force_primitive,
    const std::string& primitive_type_name,
    const std::shared_ptr<TypeInfo>& expected_type
) {
    std::shared_ptr<TypeInfo> effective_type = expected_type
        ? expected_type
        : TypeParser::parse_type(primitive_type_name);
    ConstValueEncoder::encode_value(raw_value, writer, force_primitive, primitive_type_name, effective_type);
}

bool ConstCompiler::resolve_expression_type_match(
    const std::string& raw_value,
    const std::shared_ptr<TypeInfo>& expected_type,
    const std::shared_ptr<VariableScope>& scope
) const {
    if (!expected_type || !scope) return false;

    std::string trimmed = trim(raw_value);
    if (trimmed.empty()) return false;

    ParsedFuncCallSyntax call;
    if (FunctionSyntaxParser::parse_func_call_expr(trimmed, call)) {
        const FunctionEntry* fn = scope->find_function(call.func_name);
        if (!fn || !fn->return_type) return false;
        return VariableScope::are_types_equal(fn->return_type, expected_type);
    }

    std::string var_name;
    std::string var_path;
    if (try_parse_var_use_expr(trimmed, var_name, var_path)) {
        std::string target_expr = var_path.empty()
            ? var_name
            : (var_path.front() == '[' || var_path.front() == '.' ? var_name + var_path : var_name + "." + var_path);
        auto var_type = scope->resolve_target_type(target_expr);
        if (!var_type) return false;
        return VariableScope::are_types_equal(var_type, expected_type);
    }

    auto resolved = scope->resolve_target_type(trimmed);
    if (!resolved) return false;
    return VariableScope::are_types_equal(resolved, expected_type);
}

bool ConstCompiler::emit_declaration(
    const std::string& var_name,
    const std::string& var_type_str,
    const std::string& raw_value,
    VariableKind kind,
    uint8_t opcode,
    BytecodeEmitter& writer
) {
    auto scope = function_compiler_.current_scope();
    if (!scope) {
        return false;
    }

    auto expected_type = TypeParser::parse_type(var_type_str);
    std::string value_for_validation = EncodedTypeWriter::wrap_value_for_validation(raw_value, expected_type);
    bool type_matched = TypeValidator::validate_value_against_type(value_for_validation, expected_type);

    if (!type_matched && resolve_expression_type_match(raw_value, expected_type, scope)) {
        type_matched = true;
    }

    std::string actual_type_str = type_matched ? var_type_str : "string";
    bool is_primitive_decl =
        (!expected_type || expected_type->type == Type::Primitive || !type_matched);
    std::string primitive_type_name =
        (expected_type && expected_type->type == Type::Primitive && type_matched && !expected_type->name.empty())
            ? expected_type->name
            : actual_type_str;

    std::shared_ptr<TypeInfo> pass_type = type_matched ? expected_type : nullptr;
    if (!scope->declare(var_name, kind, pass_type)) {
        return false;
    }

    BytecodeEmitter value_writer;
    bool handled_as_call = false;
    if (!function_compiler_.try_emit_func_call_for_type(raw_value, pass_type, value_writer, handled_as_call)) {
        return false;
    }
    if (!handled_as_call) {
        parse_complex_value(raw_value, value_writer, is_primitive_decl, primitive_type_name, pass_type);
    }

    writer.write_byte(opcode);
    writer.write_raw_string(var_name);

    if (type_matched && expected_type && expected_type->type == Type::Primitive &&
        EncodedTypeWriter::is_basic_primitive_type_name(actual_type_str)) {
        writer.write_byte(ConstValueEncoder::primitive_type_to_code(actual_type_str));
    } else {
        EncodedTypeWriter::write_encoded_type(writer, pass_type, actual_type_str);
    }

    ConstValueEncoder::write_u16_le(writer, static_cast<uint16_t>(value_writer.size()));
    for (size_t k = 0; k < value_writer.size(); ++k) {
        writer.write_byte(value_writer.data()[k]);
    }

    return true;
}

bool ConstCompiler::try_parse_const(const std::vector<std::string>& lines, int& index, BytecodeEmitter& writer) {
    ParsedConstStatement parsed;
    if (!ConstSyntaxUtils::parse_const_statement(lines[index], parsed)) {
        return false;
    }

    if (!emit_declaration(
            parsed.var_name,
            parsed.var_type_str,
            parsed.raw_value,
            VariableKind::Const,
            static_cast<uint8_t>(OpCode::ConstDecl),
            writer)) {
        return false;
    }

    index++;
    return true;
}

bool ConstCompiler::try_parse_let(const std::vector<std::string>& lines, int& index, BytecodeEmitter& writer) {
    ParsedConstStatement parsed;
    if (!ConstSyntaxUtils::parse_let_statement(lines[index], parsed)) {
        return false;
    }

    if (!emit_declaration(
            parsed.var_name,
            parsed.var_type_str,
            parsed.raw_value,
            VariableKind::Let,
            static_cast<uint8_t>(OpCode::LetDecl),
            writer)) {
        return false;
    }

    index++;
    return true;
}

bool ConstCompiler::try_parse_reassign(const std::vector<std::string>& lines, int& index, BytecodeEmitter& writer) {
    ParsedReassignStatement parsed;
    if (!ConstSyntaxUtils::parse_reassign_statement(lines[index], parsed)) {
        return false;
    }

    auto scope = function_compiler_.current_scope();
    if (!scope) return false;

    const VariableEntry* entry = scope->find_for_reassign(parsed.var_name);
    if (!entry) {
        return false;
    }

    std::shared_ptr<TypeInfo> expected_type = entry->type_info;
    std::string value_for_validation = EncodedTypeWriter::wrap_value_for_validation(parsed.raw_value, expected_type);
    bool type_matched = expected_type
        ? TypeValidator::validate_value_against_type(value_for_validation, expected_type)
        : true;

    if (!type_matched && resolve_expression_type_match(parsed.raw_value, expected_type, scope)) {
        type_matched = true;
    }

    std::string actual_type_str = "string";
    if (expected_type && expected_type->type == Type::Primitive && !expected_type->name.empty()) {
        actual_type_str = expected_type->name;
    }

    bool is_primitive_decl = (!expected_type || expected_type->type == Type::Primitive || !type_matched);
    std::string primitive_type_name =
        (expected_type && expected_type->type == Type::Primitive && !expected_type->name.empty())
            ? expected_type->name
            : actual_type_str;

    std::shared_ptr<TypeInfo> pass_type = type_matched ? expected_type : nullptr;

    BytecodeEmitter value_writer;
    bool handled_as_call = false;
    if (!function_compiler_.try_emit_func_call_for_type(parsed.raw_value, pass_type, value_writer, handled_as_call)) {
        return false;
    }
    if (!handled_as_call) {
        parse_complex_value(parsed.raw_value, value_writer, is_primitive_decl, primitive_type_name, pass_type);
    }

    writer.write_byte(static_cast<uint8_t>(OpCode::Reassign));
    writer.write_raw_string(parsed.var_name);

    ConstValueEncoder::write_u16_le(writer, static_cast<uint16_t>(value_writer.size()));
    for (size_t k = 0; k < value_writer.size(); ++k) {
        writer.write_byte(value_writer.data()[k]);
    }

    index++;
    return true;
}