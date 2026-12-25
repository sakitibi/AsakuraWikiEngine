#include "value_evaluator.h"
#include "primitive_decoder.h"
#include "path_resolver.h"
#include "function_runtime.h"
#include "../../shared_include/opcode.h"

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
    if (!data || size == 0) return val;
    if (end_offset > size) end_offset = size;
    if (offset >= end_offset) return val;

    uint8_t marker = data[offset++];
    if (marker == 0x51) {
        val.type = ValueType::Array;
        if (offset + 2 > end_offset) {
            offset = end_offset;
            return val;
        }
        uint16_t count = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
        offset += 2;

        for (uint16_t i = 0; i < count && offset < end_offset; ++i) {
            size_t before = offset;
            val.array_elements.push_back(
                evaluate_complex_value(design_color, data, size, offset, end_offset, constants, render_node)
            );
            if (offset <= before) {
                offset = end_offset;
                break;
            }
        }
    }
    else if (marker == 0x52) {
        val.type = ValueType::Object;
        if (offset + 2 > end_offset) {
            offset = end_offset;
            return val;
        }
        uint16_t count = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
        offset += 2;

        for (uint16_t i = 0; i < count && offset < end_offset; ++i) {
            size_t before = offset;
            std::string key = read_string(data, end_offset, offset);
            ConstValue fieldVal = evaluate_complex_value(
                design_color, data, size, offset, end_offset, constants, render_node
            );
            val.object_fields[key] = fieldVal;
            if (offset <= before) {
                offset = end_offset;
                break;
            }
        }
    }
    else if (marker == 0x53) {
        return PrimitiveDecoder::decode(
            design_color, data, size, offset, end_offset, constants, render_node
        );
    }
    else if (marker == static_cast<uint8_t>(OpCode::FunctionCall)) {
        return FunctionRuntime::invoke_function_call(
            design_color, data, size, offset, constants, nullptr, nullptr, nullptr
        );
    }
    else {
        if (offset > 0) {
            offset--;
        }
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