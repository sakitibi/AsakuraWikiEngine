#include "path_resolver.h"

std::string PathResolver::trim_ws(const std::string& s) {
    size_t first = s.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = s.find_last_not_of(" \t\n\r");
    return s.substr(first, (last - first + 1));
}

std::string PathResolver::resolve_key_token(
    const std::string& token,
    const std::map<std::string, ConstValue>& constants
) {
    std::string trimmed = trim_ws(token);
    if (trimmed.empty()) return "";

    std::string lookup_name = trimmed;
    if (!lookup_name.empty() && lookup_name.front() == '$') {
        lookup_name = trim_ws(lookup_name.substr(1));
    }

    auto it = constants.find(lookup_name);
    if (it != constants.end() && it->second.type == ValueType::Primitive) {
        return trim_ws(it->second.primitive_value);
    }
    return trimmed;
}

ConstValue PathResolver::resolve(
    const ConstValue& root,
    const std::string& path,
    const std::map<std::string, ConstValue>& constants
) {
    const ConstValue* current = &root;
    size_t i = 0;

    while (i < path.size()) {
        while (i < path.size() && (path[i] == ' ' || path[i] == '\t' || path[i] == '.')) i++;
        if (i >= path.size()) break;

        if (path[i] == '[') {
            i++;
            size_t close_idx = path.find(']', i);
            if (close_idx == std::string::npos) return ConstValue{};
            std::string raw_idx = path.substr(i, close_idx - i);
            i = close_idx + 1;

            std::string resolved_idx = resolve_key_token(raw_idx, constants);
            if (resolved_idx.empty()) return ConstValue{};

            if (current->type == ValueType::Array) {
                bool is_digits = !resolved_idx.empty() && resolved_idx.size() <= 18;
                for (char ch : resolved_idx) {
                    if (ch < '0' || ch > '9') {
                        is_digits = false;
                        break;
                    }
                }
                if (!is_digits) {
                    return ConstValue{};
                }
                try {
                    size_t parsed_len = 0;
                    long long signed_index = std::stoll(resolved_idx, &parsed_len, 10);
                    if (parsed_len != resolved_idx.size() || signed_index < 0) {
                        return ConstValue{};
                    }
                    size_t index = static_cast<size_t>(signed_index);
                    if (index < current->array_elements.size()) {
                        current = &current->array_elements[index];
                    } else {
                        return ConstValue{};
                    }
                } catch (...) {
                    return ConstValue{};
                }
            } else if (current->type == ValueType::Object) {
                auto it = current->object_fields.find(resolved_idx);
                if (it != current->object_fields.end()) {
                    current = &it->second;
                } else {
                    return ConstValue{};
                }
            } else {
                return ConstValue{};
            }
        } else {
            size_t next_dot = path.find('.', i);
            size_t next_bracket = path.find('[', i);
            size_t end = path.size();
            if (next_dot != std::string::npos && next_dot < end) end = next_dot;
            if (next_bracket != std::string::npos && next_bracket < end) end = next_bracket;

            std::string raw_key = path.substr(i, end - i);
            i = end;

            std::string key = trim_ws(raw_key);
            if (key.empty()) return ConstValue{};

            if (current->type == ValueType::Object) {
                auto it = current->object_fields.find(key);
                if (it != current->object_fields.end()) {
                    current = &it->second;
                } else {
                    return ConstValue{};
                }
            } else {
                return ConstValue{};
            }
        }
    }

    return current ? *current : ConstValue{};
}