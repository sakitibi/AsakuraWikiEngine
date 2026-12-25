#include "vm_variable_executor.h"
#include "vm_stream_reader.h"

namespace {
    constexpr uint8_t TYPE_CODE_EXTENDED_NAME = 0xFE;
}

std::string VmVariableExecutor::type_code_to_string(uint8_t code) {
    switch (code) {
        case 0x02: return "number";
        case 0x03: return "boolean";
        case 0x04: return "null";
        case 0x05: return "undefined";
        case 0x01:
        default:   return "string";
    }
}

void VmVariableExecutor::skip_encoded_type_if_present(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    uint8_t first_code
) {
    if (first_code == 0x54) {
        uint8_t key_code = 0;
        if (VmStreamReader::read_u8(data, size, offset, key_code)) {
            skip_encoded_type_if_present(data, size, offset, key_code);
        }
        uint8_t val_code = 0;
        if (VmStreamReader::read_u8(data, size, offset, val_code)) {
            skip_encoded_type_if_present(data, size, offset, val_code);
        }
    } else if (first_code == 0x51) {
        uint16_t count = 0;
        if (!VmStreamReader::read_u16_le(data, size, offset, count)) return;
        for (uint16_t i = 0; i < count && offset < size; ++i) {
            uint8_t child_code = 0;
            if (!VmStreamReader::read_u8(data, size, offset, child_code)) return;
            skip_encoded_type_if_present(data, size, offset, child_code);
        }
    } else if (first_code == 0x52) {
        uint16_t count = 0;
        if (!VmStreamReader::read_u16_le(data, size, offset, count)) return;
        for (uint16_t i = 0; i < count && offset < size; ++i) {
            (void)VmStreamReader::read_string(data, size, offset);
            uint8_t field_code = 0;
            if (!VmStreamReader::read_u8(data, size, offset, field_code)) return;
            skip_encoded_type_if_present(data, size, offset, field_code);
        }
        uint8_t next_code = 0;
        if (VmStreamReader::read_u8(data, size, offset, next_code)) {
            if (next_code == 0x54) {
                skip_encoded_type_if_present(data, size, offset, next_code);
            } else if (offset > 0) {
                offset--;
            }
        }
    } else if (first_code == 0x53) {
        uint8_t prim_code = 0;
        (void)VmStreamReader::read_u8(data, size, offset, prim_code);
    }
}

std::string VmVariableExecutor::parse_decl_type(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    bool& ok
) {
    ok = false;
    uint8_t type_code = 0x01;
    if (!VmStreamReader::read_u8(data, size, offset, type_code)) {
        return "";
    }
    ok = true;

    if (type_code == TYPE_CODE_EXTENDED_NAME) {
        std::string extType = VmStreamReader::read_string(data, size, offset);
        return extType.empty() ? "string" : extType;
    }
    if (type_code == 0x51 || type_code == 0x52 || type_code == 0x53 || type_code == 0x54) {
        skip_encoded_type_if_present(data, size, offset, type_code);
        return "complex";
    }
    return type_code_to_string(type_code);
}

std::string VmVariableExecutor::handle_const_decl(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const ValueEvaluator::NodeRenderer& render_node,
    std::map<std::string, VmFunctionDef>* functions
) {
    std::string varName = VmStreamReader::read_string(data, size, offset);
    bool type_ok = false;
    std::string varType = parse_decl_type(data, size, offset, type_ok);
    if (!type_ok) return "";

    uint16_t val_size = 0;
    if (!VmStreamReader::read_u16_le(data, size, offset, val_size)) return "";

    size_t val_end = VmStreamReader::can_read(data, size, offset, val_size) ? (offset + val_size) : size;
    ConstValue evaluatedVal = ValueEvaluator::evaluate_complex_value(
        design_color, data, size, offset, val_end, constants, render_node, functions
    );
    constants[varName] = ValueEvaluator::normalize_primitive_if_needed(evaluatedVal, varType);

    offset = val_end;
    return "";
}

std::string VmVariableExecutor::handle_let_decl(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const ValueEvaluator::NodeRenderer& render_node,
    std::map<std::string, VmFunctionDef>* functions
) {
    std::string varName = VmStreamReader::read_string(data, size, offset);
    bool type_ok = false;
    std::string varType = parse_decl_type(data, size, offset, type_ok);
    if (!type_ok) return "";

    uint16_t val_size = 0;
    if (!VmStreamReader::read_u16_le(data, size, offset, val_size)) return "";

    size_t val_end = VmStreamReader::can_read(data, size, offset, val_size) ? (offset + val_size) : size;
    ConstValue evaluatedVal = ValueEvaluator::evaluate_complex_value(
        design_color, data, size, offset, val_end, constants, render_node, functions
    );
    constants[varName] = ValueEvaluator::normalize_primitive_if_needed(evaluatedVal, varType);

    offset = val_end;
    return "";
}

std::string VmVariableExecutor::handle_reassign(
    const std::string& design_color,
    const uint8_t* data,
    size_t size,
    size_t& offset,
    std::map<std::string, ConstValue>& constants,
    const ValueEvaluator::NodeRenderer& render_node,
    std::map<std::string, VmFunctionDef>* functions
) {
    std::string varName = VmStreamReader::read_string(data, size, offset);

    uint16_t val_size = 0;
    if (!VmStreamReader::read_u16_le(data, size, offset, val_size)) return "";

    size_t val_end = VmStreamReader::can_read(data, size, offset, val_size) ? (offset + val_size) : size;
    ConstValue evaluatedVal = ValueEvaluator::evaluate_complex_value(
        design_color, data, size, offset, val_end, constants, render_node, functions
    );

    auto it = constants.find(varName);
    if (it != constants.end()) {
        std::string prev_type = (it->second.type == ValueType::Primitive) ? "primitive" : "complex";
        constants[varName] = ValueEvaluator::normalize_primitive_if_needed(evaluatedVal, prev_type);
    } else {
        constants[varName] = evaluatedVal;
    }

    offset = val_end;
    return "";
}

std::string VmVariableExecutor::handle_var_use(
    const uint8_t* data,
    size_t size,
    size_t& offset,
    const std::map<std::string, ConstValue>& constants
) {
    std::string varName = VmStreamReader::read_string(data, size, offset);
    std::string varPath = VmStreamReader::read_string(data, size, offset);

    auto it = constants.find(varName);
    if (it == constants.end()) {
        return "";
    }

    if (varPath.empty()) {
        if (it->second.type == ValueType::Primitive) {
            return it->second.primitive_value;
        }
        return "[Complex Value]";
    }

    ConstValue resolved = ValueEvaluator::resolve_path(it->second, varPath, constants);
    if (resolved.type == ValueType::Primitive) {
        return resolved.primitive_value;
    }
    if (resolved.type == ValueType::Array || resolved.type == ValueType::Object) {
        return "[Complex Value]";
    }
    return "";
}