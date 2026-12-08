#include "value_evaluator.h"
#include <sstream>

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

std::string ValueEvaluator::resolve_key_token(
    const std::string& token,
    const std::map<std::string, ConstValue>& constants
) {
    size_t first = token.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = token.find_last_not_of(" \t\n\r");
    std::string trimmed = token.substr(first, (last - first + 1));

    auto it = constants.find(trimmed);
    if (it != constants.end() && it->second.type == ValueType::Primitive) {
        return it->second.primitive_value;
    }
    return trimmed;
}

namespace {
    bool is_primitive_type_name(const std::string& t) {
        return t == "string" || t == "number" || t == "boolean" || t == "bool";
    }

    std::string flatten_to_primitive_string(const ConstValue& v) {
        if (v.type == ValueType::Primitive) {
            return v.primitive_value;
        }
        if (v.type == ValueType::Array) {
            std::ostringstream oss;
            oss << "[";
            for (size_t i = 0; i < v.array_elements.size(); ++i) {
                if (i > 0) oss << ", ";
                oss << flatten_to_primitive_string(v.array_elements[i]);
            }
            oss << "]";
            return oss.str();
        }
        if (v.type == ValueType::Object) {
            std::ostringstream oss;
            oss << "{";
            bool first = true;
            for (const auto& kv : v.object_fields) {
                if (!first) oss << ", ";
                first = false;
                oss << kv.first << ": " << flatten_to_primitive_string(kv.second);
            }
            oss << "}";
            return oss.str();
        }
        return "";
    }
}

ConstValue ValueEvaluator::normalize_primitive_if_needed(
    const ConstValue& val,
    const std::string& declared_type
) {
    if (!is_primitive_type_name(declared_type)) {
        return val;
    }
    if (val.type == ValueType::Primitive) {
        return val;
    }
    ConstValue prim;
    prim.type = ValueType::Primitive;
    prim.primitive_value = flatten_to_primitive_string(val);
    return prim;
}

ConstValue ValueEvaluator::evaluate_complex_value(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    size_t end_offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node
) {
    ConstValue val;
    if (!data || offset >= end_offset || offset >= size) return val;

    uint8_t marker = data[offset++];
    if (marker == 0x51) {
        val.type = ValueType::Array;
        if (offset + 2 > size || offset + 2 > end_offset) return val;
        uint16_t count = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
        offset += 2;

        for (uint16_t i = 0; i < count && offset < end_offset && offset < size; ++i) {
            val.array_elements.push_back(
                evaluate_complex_value(design_color, data, size, offset, end_offset, constants, render_node)
            );
        }
    }
    else if (marker == 0x52) {
        val.type = ValueType::Object;
        if (offset + 2 > size || offset + 2 > end_offset) return val;
        uint16_t count = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
        offset += 2;

        for (uint16_t i = 0; i < count && offset < end_offset && offset < size; ++i) {
            std::string key = read_string(data, size, offset);
            ConstValue fieldVal = evaluate_complex_value(
                design_color, data, size, offset, end_offset, constants, render_node
            );
            val.object_fields[key] = fieldVal;
        }
    }
    else if (marker == 0x53) {
        val.type = ValueType::Primitive;
        if (offset < end_offset && offset < size) {
            val.primitive_value = render_node(design_color, data, size, offset, constants);
        }
    }
    else {
        offset--;
    }

    return val;
}

ConstValue ValueEvaluator::resolve_path(
    const ConstValue& root,
    const std::string& path,
    const std::map<std::string, ConstValue>& constants
) {
    ConstValue current = root;
    size_t i = 0;

    while (i < path.size()) {
        while (i < path.size() && (path[i] == ' ' || path[i] == '.')) i++;
        if (i >= path.size()) break;

        if (path[i] == '[') {
            i++;
            size_t close_idx = path.find(']', i);
            if (close_idx == std::string::npos) return ConstValue{};
            std::string raw_idx = path.substr(i, close_idx - i);
            i = close_idx + 1;

            std::string resolved_idx = resolve_key_token(raw_idx, constants);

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