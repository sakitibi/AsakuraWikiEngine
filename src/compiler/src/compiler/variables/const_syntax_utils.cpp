#include "const_syntax_utils.h"

namespace {
    bool parse_prefixed_brace_block(
        const std::string& line,
        const std::string& prefix,
        std::string& header_args_out,
        std::string& raw_value_out
    ) {
        std::string trimmed = ConstSyntaxUtils::trim(line);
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
            }
            else if (c == '{') brace_depth++;
            else if (c == '}') {
                if (brace_depth > 0) brace_depth--;
            }
            else if (c == '[') bracket_depth++;
            else if (c == ']') {
                if (bracket_depth > 0) bracket_depth--;
            }
        }

        if (paren_close == std::string::npos) {
            return false;
        }

        size_t val_start_brace = paren_close + 1;
        while (val_start_brace < trimmed.size() &&
               (trimmed[val_start_brace] == ' ' || trimmed[val_start_brace] == '\t')) {
            val_start_brace++;
        }
        if (val_start_brace >= trimmed.size() || trimmed[val_start_brace] != '{') {
            return false;
        }

        brace_depth = 0;
        size_t val_end_brace = std::string::npos;
        for (size_t j = val_start_brace; j < trimmed.size(); ++j) {
            if (trimmed[j] == '{') brace_depth++;
            else if (trimmed[j] == '}') {
                brace_depth--;
                if (brace_depth == 0) {
                    val_end_brace = j;
                    break;
                }
            }
        }

        if (val_end_brace == std::string::npos) {
            return false;
        }

        std::string trailing = ConstSyntaxUtils::trim(trimmed.substr(val_end_brace + 1));
        if (!trailing.empty() && trailing != ";") {
            return false;
        }

        header_args_out = trimmed.substr(prefix.size(), paren_close - prefix.size());
        raw_value_out = trimmed.substr(val_start_brace + 1, val_end_brace - val_start_brace - 1);
        return true;
    }
}

bool ConstSyntaxUtils::parse_let_statement(const std::string& line, ParsedConstStatement& out) {
    std::string header_args;
    std::string raw_val;
    if (!parse_prefixed_brace_block(line, "#let(", header_args, raw_val)) {
        return false;
    }
    auto args = split_top_level_args(header_args);
    if (args.size() < 2) {
        return false;
    }
    out.var_name = trim(args[0]);
    out.var_type_str = trim(args[1]);
    out.raw_value = raw_val;
    return !out.var_name.empty() && !out.var_type_str.empty();
}

bool ConstSyntaxUtils::parse_reassign_statement(const std::string& line, ParsedReassignStatement& out) {
    std::string header_args;
    std::string raw_val;
    if (!parse_prefixed_brace_block(line, "#reassign(", header_args, raw_val)) {
        return false;
    }
    out.var_name = trim(header_args);
    out.raw_value = raw_val;
    return !out.var_name.empty();
}

std::string ConstSyntaxUtils::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

std::vector<std::string> ConstSyntaxUtils::split_top_level_args(const std::string& input) {
    std::vector<std::string> result;
    if (input.empty()) return result;

    int paren_depth = 0;
    int brace_depth = 0;
    int bracket_depth = 0;
    size_t start = 0;

    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (c == '(') paren_depth++;
        else if (c == ')') {
            if (paren_depth > 0) paren_depth--;
        }
        else if (c == '{') brace_depth++;
        else if (c == '}') {
            if (brace_depth > 0) brace_depth--;
        }
        else if (c == '[') bracket_depth++;
        else if (c == ']') {
            if (bracket_depth > 0) bracket_depth--;
        }
        else if (c == ',' && paren_depth == 0 && brace_depth == 0 && bracket_depth == 0) {
            result.push_back(input.substr(start, i - start));
            start = i + 1;
        }
    }

    result.push_back(input.substr(start));
    return result;
}

bool ConstSyntaxUtils::is_array_or_object_literal(const std::string& val) {
    std::string trimmed = trim(val);
    if (trimmed.empty()) return false;
    char first = trimmed.front();
    char last = trimmed.back();
    return (first == '[' && last == ']') || (first == '{' && last == '}');
}

bool ConstSyntaxUtils::parse_const_statement(const std::string& line, ParsedConstStatement& out) {
    std::string trimmed = trim(line);
    const std::string prefix = "#const(";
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
        }
        else if (c == '{') brace_depth++;
        else if (c == '}') {
            if (brace_depth > 0) brace_depth--;
        }
        else if (c == '[') bracket_depth++;
        else if (c == ']') {
            if (bracket_depth > 0) bracket_depth--;
        }
    }

    if (paren_close == std::string::npos) {
        return false;
    }

    std::string header_args = trimmed.substr(prefix.size(), paren_close - prefix.size());
    auto args = split_top_level_args(header_args);
    if (args.size() < 2) {
        return false;
    }

    size_t val_start_brace = paren_close + 1;
    while (val_start_brace < trimmed.size() &&
           (trimmed[val_start_brace] == ' ' || trimmed[val_start_brace] == '\t')) {
        val_start_brace++;
    }
    if (val_start_brace >= trimmed.size() || trimmed[val_start_brace] != '{') {
        return false;
    }

    brace_depth = 0;
    size_t val_end_brace = std::string::npos;
    for (size_t j = val_start_brace; j < trimmed.size(); ++j) {
        if (trimmed[j] == '{') brace_depth++;
        else if (trimmed[j] == '}') {
            brace_depth--;
            if (brace_depth == 0) {
                val_end_brace = j;
                break;
            }
        }
    }

    if (val_end_brace == std::string::npos) {
        return false;
    }

    std::string trailing = trim(trimmed.substr(val_end_brace + 1));
    if (!trailing.empty() && trailing != ";") {
        return false;
    }

    out.var_name = trim(args[0]);
    out.var_type_str = trim(args[1]);
    out.raw_value = trimmed.substr(val_start_brace + 1, val_end_brace - val_start_brace - 1);

    return !out.var_name.empty() && !out.var_type_str.empty();
}