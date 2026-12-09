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

    std::string lookup_key = trimmed;
    if (!lookup_key.empty() && lookup_key.front() == '$') {
        lookup_key = trim_ws(lookup_key.substr(1));
    }

    auto it = constants.find(lookup_key);
    if (it != constants.end() && it->second.type == ValueType::Primitive) {
        std::string resolved = trim_ws(it->second.primitive_value);
        return resolved.empty() ? it->second.primitive_value : resolved;
    }
    return trimmed;
}

ConstValue PathResolver::resolve(
    const ConstValue& root,
    const std::string& path,
    const std::map<std::string, ConstValue>& constants
) {
    ConstValue current = root;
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

            if (current.type == ValueType::Array) {
                try {
                    size_t parsed_len = 0;
                    long long signed_index = std::stoll(resolved_idx, &parsed_len, 10);
                    if (parsed_len != resolved_idx.size() || signed_index < 0) {
                        return ConstValue{};
                    }
                    size_t index = static_cast<size_t>(signed_index);
                    if (index < current.array_elements.size()) {
                        current = current.array_elements[index];
                    } else {
                        return ConstValue{};
                    }
                } catch (...) {
                    return ConstValue{};
                }
            } else if (current.type == ValueType::Object) {
                auto it = current.object_fields.find(resolved_idx);
                if (it != current.object_fields.end()) {
                    current = it->second;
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

            std::string key = resolve_key_token(raw_key, constants);
            if (key.empty()) return ConstValue{};

            if (current.type == ValueType::Object) {
                auto it = current.object_fields.find(key);
                if (it != current.object_fields.end()) {
                    current = it->second;
                } else {
                    return ConstValue{};
                }
            } else {
                return ConstValue{};
            }
        }
    }

    return current;
}