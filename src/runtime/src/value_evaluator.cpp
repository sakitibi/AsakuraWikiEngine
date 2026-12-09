#include "value_evaluator.h"
#include "primitive_decoder.h"
#include "path_resolver.h"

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

ConstValue ValueEvaluator::normalize_primitive_if_needed(
    const ConstValue& val,
    const std::string& declared_type
) {
    return PrimitiveDecoder::normalize_if_needed(val, declared_type);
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
            size_t before = offset;
            val.array_elements.push_back(
                evaluate_complex_value(design_color, data, size, offset, end_offset, constants, render_node)
            );
            if (offset <= before) break;
        }
    }
    else if (marker == 0x52) {
        val.type = ValueType::Object;
        if (offset + 2 > size || offset + 2 > end_offset) return val;
        uint16_t count = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
        offset += 2;

        for (uint16_t i = 0; i < count && offset < end_offset && offset < size; ++i) {
            size_t before = offset;
            std::string key = read_string(data, size, offset);
            ConstValue fieldVal = evaluate_complex_value(
                design_color, data, size, offset, end_offset, constants, render_node
            );
            val.object_fields[key] = fieldVal;
            if (offset <= before) break;
        }
    }
    else if (marker == 0x53) {
        return PrimitiveDecoder::decode(
            design_color, data, size, offset, end_offset, constants, render_node
        );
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
    return PathResolver::resolve(root, path, constants);
}