#include "variable_scope.h"

bool VariableScope::declare(
    const std::string& name,
    VariableKind kind,
    const std::shared_ptr<TypeInfo>& type_info
) {
    if (variables_.find(name) != variables_.end()) {
        last_error_ = "Duplicate variable declaration: " + name;
        return false;
    }
    variables_[name] = VariableEntry{kind, type_info};
    return true;
}

const VariableEntry* VariableScope::find_for_reassign(const std::string& name) {
    auto it = variables_.find(name);
    if (it == variables_.end()) {
        last_error_ = "Undeclared variable in reassign: " + name;
        return nullptr;
    }
    if (it->second.kind != VariableKind::Let) {
        last_error_ = "Cannot reassign to const variable: " + name;
        return nullptr;
    }
    return &it->second;
}