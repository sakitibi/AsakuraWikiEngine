#include "inline_syntax_utils.h"
#include <algorithm>
#include <cctype>

std::string InlineSyntaxUtils::trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

std::string InlineSyntaxUtils::to_lower_ascii(std::string str) {
    std::transform(str.begin(), str.end(), str.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return str;
}

size_t InlineSyntaxUtils::find_matching_paren(const std::string& str, size_t open_pos) {
    if (open_pos >= str.size() || str[open_pos] != '(') return std::string::npos;
    int depth = 0;
    for (size_t j = open_pos; j < str.size(); ++j) {
        if (str[j] == '(') depth++;
        else if (str[j] == ')') {
            depth--;
            if (depth == 0) return j;
        }
    }
    return std::string::npos;
}

size_t InlineSyntaxUtils::find_matching_brace(const std::string& str, size_t open_pos) {
    if (open_pos >= str.size() || str[open_pos] != '{') return std::string::npos;
    int depth = 0;
    for (size_t j = open_pos; j < str.size(); ++j) {
        if (str[j] == '{') depth++;
        else if (str[j] == '}') {
            depth--;
            if (depth == 0) return j;
        }
    }
    return std::string::npos;
}

std::vector<std::string> InlineSyntaxUtils::split_top_level_args(const std::string& str) {
    std::vector<std::string> args;
    if (str.empty()) return args;

    int paren_depth = 0;
    int brace_depth = 0;
    int bracket_depth = 0;
    size_t start = 0;

    for (size_t j = 0; j < str.size(); ++j) {
        char c = str[j];
        if (c == '(') paren_depth++;
        else if (c == ')') {
            if (paren_depth > 0) paren_depth--;
        } else if (c == '{') brace_depth++;
        else if (c == '}') {
            if (brace_depth > 0) brace_depth--;
        } else if (c == '[') bracket_depth++;
        else if (c == ']') {
            if (bracket_depth > 0) bracket_depth--;
        } else if (c == ',' && paren_depth == 0 && brace_depth == 0 && bracket_depth == 0) {
            args.push_back(str.substr(start, j - start));
            start = j + 1;
        }
    }

    args.push_back(str.substr(start));
    return args;
}