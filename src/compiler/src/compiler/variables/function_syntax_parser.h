#pragma once

#include <string>
#include <vector>

struct ParsedFunctionParamSyntax {
    std::string name;
    std::string type_str;
};

struct ParsedFunctionHeader {
    std::string func_name;
    std::string return_type_str;
    std::vector<ParsedFunctionParamSyntax> params;
};

struct ParsedFuncCallSyntax {
    std::string func_name;
    std::vector<std::string> args;
};

class FunctionSyntaxParser {
    public:
        static bool is_function_header_line(
            const std::string& line,
            ParsedFunctionHeader& out_header,
            int& out_brace_level
        );
        static bool is_function_header_line(
            const std::string& line,
            ParsedFunctionHeader& out_header,
            int& out_brace_level,
            std::string* error_out
        );
        static bool parse_return_statement(const std::string& line, std::string& out_target);
        static bool parse_return_statement(
            const std::string& line,
            std::string& out_target,
            std::string* error_out
        );
        static bool parse_func_call_expr(const std::string& expr, ParsedFuncCallSyntax& out_call);
};