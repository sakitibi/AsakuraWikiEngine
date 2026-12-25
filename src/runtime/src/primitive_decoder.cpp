#include "primitive_decoder.h"
#include <sstream>
#include <cstring>
#include <cmath>

std::string PrimitiveDecoder::format_number(double d) {
    if (((d - d) == 0.0) && std::floor(d) == d && std::fabs(d) < 1e15) {
        std::ostringstream oss;
        oss << static_cast<long long>(d);
        return oss.str();
    }
    std::ostringstream oss;
    oss << d;
    return oss.str();
}

std::string PrimitiveDecoder::flatten_to_string(const ConstValue& v) {
    if (v.type == ValueType::Primitive) {
        return v.primitive_value;
    }
    if (v.type == ValueType::Array) {
        std::ostringstream oss;
        oss << "[";
        for (size_t i = 0; i < v.array_elements.size(); ++i) {
            if (i > 0) oss << ", ";
            oss << flatten_to_string(v.array_elements[i]);
        }
        oss << "]";
        return oss.str();
    }
    if (v.type == ValueType::Object) {
        std::ostringstream oss;
        oss << "{";
        bool first = true;
        if (!v.object_field_order.empty()) {
            for (const auto& key : v.object_field_order) {
                auto it = v.object_fields.find(key);
                if (it != v.object_fields.end()) {
                    if (!first) oss << ", ";
                    first = false;
                    oss << it->first << ": " << flatten_to_string(it->second);
                }
            }
        }
        for (const auto& kv : v.object_fields) {
            bool already = false;
            for (const auto& ordered_key : v.object_field_order) {
                if (ordered_key == kv.first) {
                    already = true;
                    break;
                }
            }
            if (!already) {
                if (!first) oss << ", ";
                first = false;
                oss << kv.first << ": " << flatten_to_string(kv.second);
            }
        }
        oss << "}";
        return oss.str();
    }
    return "";
}

ConstValue PrimitiveDecoder::normalize_if_needed(
    const ConstValue& val,
    const std::string& declared_type
) {
    (void)declared_type;
    if (val.type == ValueType::Array || val.type == ValueType::Object) {
        return val;
    }
    ConstValue prim;
    prim.type = ValueType::Primitive;
    prim.primitive_value = val.primitive_value;
    return prim;
}

ConstValue PrimitiveDecoder::decode(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    size_t end_offset,
    std::map<std::string, ConstValue>& constants,
    const NodeRenderer& render_node
) {
    ConstValue val;
    val.type = ValueType::Primitive;
    if (!data || offset >= end_offset || offset >= size) return val;

    uint8_t type_code = data[offset++];
    if (type_code == 0x02) {
        if (offset + 8 <= size && offset + 8 <= end_offset) {
            uint64_t bits = 0;
            for (int b = 0; b < 8; ++b) {
                bits |= (static_cast<uint64_t>(data[offset + b]) << (b * 8));
            }
            offset += 8;
            double d = 0.0;
            std::memcpy(&d, &bits, sizeof(d));
            val.primitive_value = format_number(d);
        } else {
            offset = (end_offset < size) ? end_offset : size;
        }
    }
    else if (type_code == 0x03) {
        if (offset + 1 <= size && offset + 1 <= end_offset) {
            uint8_t b = data[offset++];
            val.primitive_value = (b != 0) ? "true" : "false";
        } else {
            offset = (end_offset < size) ? end_offset : size;
        }
    }
    else if (type_code == 0x04 || type_code == 0x05) {
        val.primitive_value = "";
    }
    else {
        if (offset + 2 <= size && offset + 2 <= end_offset) {
            uint16_t inline_size = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
            offset += 2;
            size_t inline_end = offset + inline_size;
            if (inline_end > size) inline_end = size;
            if (inline_end > end_offset) inline_end = end_offset;

            std::ostringstream prim_ss;
            while (offset < inline_end) {
                size_t before = offset;
                if (render_node) {
                    prim_ss << render_node(design_color, data, size, offset, constants);
                }
                if (offset <= before) {
                    offset = inline_end;
                    break;
                }
            }
            offset = inline_end;
            val.primitive_value = prim_ss.str();
        } else {
            offset = (end_offset < size) ? end_offset : size;
        }
    }

    return val;
}