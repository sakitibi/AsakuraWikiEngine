#include "function_syntax_parser.h"
#include "const_syntax_utils.h"
#include <cctype>

namespace {
    void set_syntax_error(std::string* error_out, const std::string& msg) {
        if (error_out) {
            *error_out = msg;
        }
    }
}

bool FunctionSyntaxParser::is_function_header_line(
    const std::string& line,
    ParsedFunctionHeader& out_header,
    int& out_brace_level
) {
    return is_function_header_line(line, out_header, out_brace_level, nullptr);
}

bool FunctionSyntaxParser::is_function_header_line(
    const std::string& line,
    ParsedFunctionHeader& out_header,
    int& out_brace_level,
    std::string* error_out
) {
    std::string trimmed = ConstSyntaxUtils::trim(line);
    const std::string prefix = "#function(";
    if (trimmed.rfind(prefix, 0) != 0) {
        return false;
    }

    size_t pos = prefix.size();
    int paren_depth = 1;
    int brace_depth = 0;
    int bracket_depth = 0;
    size_t paren_close = std::string::npos;

    for (; pos < trimmed.size(); ++pos) {
        char c = trimmed[pos];
        if (c == '(') paren_depth++;
        else if (c == ')') {
            if (brace_depth == 0 && bracket_depth == 0) {
                paren_depth--;
                if (paren_depth == 0) {
                    paren_close = pos;
                    break;
                }
            }
        } else if (c == '{') brace_depth++;
        else if (c == '}') {
            if (brace_depth > 0) brace_depth--;
        } else if (c == '[') bracket_depth++;
        else if (c == ']') {
            if (bracket_depth > 0) bracket_depth--;
        }
    }

    if (paren_close == std::string::npos) {
        set_syntax_error(error_out, "Unclosed '(' in #function header");
        return false;
    }

    size_t b = paren_close + 1;
    while (b < trimmed.size() && (trimmed[b] == ' ' || trimmed[b] == '\t')) b++;
    size_t brace_count = 0;
    while (b + brace_count < trimmed.size() && trimmed[b + brace_count] == '{') {
        brace_count++;
    }
    if (brace_count < 2) {
        set_syntax_error(error_out, "#function header must open with at least '{{'");
        return false;
    }
    std::string trailing = ConstSyntaxUtils::trim(trimmed.substr(b + brace_count));
    if (!trailing.empty()) {
        set_syntax_error(error_out, "Unexpected trailing characters after #function opening braces");
        return false;
    }

    std::string header_args = trimmed.substr(prefix.size(), paren_close - prefix.size());
    auto args = ConstSyntaxUtils::split_top_level_args(header_args);
    if (args.size() < 2) {
        set_syntax_error(error_out, "#function requires at least function name and return type");
        return false;
    }

    out_header.func_name = ConstSyntaxUtils::trim(args[0]);
    out_header.return_type_str = ConstSyntaxUtils::trim(args[1]);
    out_header.params.clear();

    if (out_header.func_name.empty() || out_header.return_type_str.empty()) {
        set_syntax_error(error_out, "#function name and return type must not be empty");
        return false;
    }

    for (size_t idx = 2; idx < args.size(); ++idx) {
        std::string p_str = ConstSyntaxUtils::trim(args[idx]);
        int p_paren = 0, p_brace = 0, p_bracket = 0;
        size_t colon_pos = std::string::npos;
        for (size_t k = 0; k < p_str.size(); ++k) {
            char ch = p_str[k];
            if (ch == '(') p_paren++;
            else if (ch == ')') { if (p_paren > 0) p_paren--; }
            else if (ch == '{') p_brace++;
            else if (ch == '}') { if (p_brace > 0) p_brace--; }
            else if (ch == '[') p_bracket++;
            else if (ch == ']') { if (p_bracket > 0) p_bracket--; }
            else if (ch == ':' && p_paren == 0 && p_brace == 0 && p_bracket == 0) {
                colon_pos = k;
                break;
            }
        }
        if (colon_pos == std::string::npos) {
            set_syntax_error(error_out, "Parameter missing ':' type annotation in #function: " + p_str);
            return false;
        }
        ParsedFunctionParamSyntax param;
        param.name = ConstSyntaxUtils::trim(p_str.substr(0, colon_pos));
        param.type_str = ConstSyntaxUtils::trim(p_str.substr(colon_pos + 1));
        if (param.name.empty() || param.type_str.empty()) {
            set_syntax_error(error_out, "Invalid parameter name or type in #function: " + p_str);
            return false;
        }
        out_header.params.push_back(param);
    }

    out_brace_level = static_cast<int>(brace_count);
    return true;
}

bool FunctionSyntaxParser::parse_return_statement(const std::string& line, std::string& out_target) {
    return parse_return_statement(line, out_target, nullptr);
}

bool FunctionSyntaxParser::parse_return_statement(
    const std::string& line,
    std::string& out_target,
    std::string* error_out
) {
    std::string trimmed = ConstSyntaxUtils::trim(line);
    const std::string prefix = "#return(";
    if (trimmed.rfind(prefix, 0) != 0) {
        return false;
    }

    int depth = 1;
    size_t close_pos = std::string::npos;
    for (size_t i = prefix.size(); i < trimmed.size(); ++i) {
        if (trimmed[i] == '(') depth++;
        else if (trimmed[i] == ')') {
            depth--;
            if (depth == 0) {
                close_pos = i;
                break;
            }
        }
    }

    if (close_pos == std::string::npos) {
        set_syntax_error(error_out, "Unclosed '(' in #return statement");
        return false;
    }

    std::string trailing = ConstSyntaxUtils::trim(trimmed.substr(close_pos + 1));
    if (!trailing.empty() && trailing != ";") {
        set_syntax_error(error_out, "Unexpected trailing characters after #return(...)");
        return false;
    }

    std::string target = ConstSyntaxUtils::trim(trimmed.substr(prefix.size(), close_pos - prefix.size()));
    if (target.empty()) {
        set_syntax_error(error_out, "#return target must not be empty");
        return false;
    }
    if (target.front() == '"' || target.front() == '\'' ||
        target.front() == '[' || target.front() == '{') {
        set_syntax_error(error_out, "#return target must not be a literal: " + target);
        return false;
    }
    bool all_digits_or_dot = true;
    for (char c : target) {
        if (!std::isdigit(static_cast<unsigned char>(c)) && c != '.' && c != '-') {
            all_digits_or_dot = false;
            break;
        }
    }
    if (all_digits_or_dot) {
        set_syntax_error(error_out, "#return target must not be a numeric literal: " + target);
        return false;
    }

    out_target = target;
    return true;
}

bool FunctionSyntaxParser::parse_func_call_expr(const std::string& expr, ParsedFuncCallSyntax& out_call) {
    std::string trimmed = ConstSyntaxUtils::trim(expr);
    if (!trimmed.empty() && trimmed.back() == ';') {
        trimmed = ConstSyntaxUtils::trim(trimmed.substr(0, trimmed.size() - 1));
    }

    const std::string prefix = "&func-call(";
    if (trimmed.size() < prefix.size() + 1) return false;

    for (size_t i = 0; i < prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(trimmed[i])) !=
            std::tolower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    if (trimmed.back() != ')') return false;

    std::string inner = trimmed.substr(prefix.size(), trimmed.size() - prefix.size() - 1);
    auto parts = ConstSyntaxUtils::split_top_level_args(inner);
    if (parts.empty()) return false;

    out_call.func_name = ConstSyntaxUtils::trim(parts[0]);
    if (out_call.func_name.empty()) return false;

    out_call.args.clear();
    for (size_t i = 1; i < parts.size(); ++i) {
        std::string arg = ConstSyntaxUtils::trim(parts[i]);
        if (arg.empty()) return false;
        out_call.args.push_back(arg);
    }
    return true;
}