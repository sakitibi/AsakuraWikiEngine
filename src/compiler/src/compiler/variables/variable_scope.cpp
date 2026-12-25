#include "variable_scope.h"
#include "const_syntax_utils.h"
#include <cctype>

namespace {
    std::string normalize_prim_name(const std::string& s) {
        std::string lower = ConstSyntaxUtils::trim(s);
        for (char& c : lower) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (lower == "bool") return "boolean";
        return lower;
    }
}

bool VariableScope::declare(
    const std::string& name,
    VariableKind kind,
    const std::shared_ptr<TypeInfo>& type_info
) {
    if (variables_.find(name) != variables_.end()) {
        last_error_ = "Duplicate variable declaration in scope: " + name;
        return false;
    }
    variables_[name] = VariableEntry{kind, type_info};
    return true;
}

const VariableEntry* VariableScope::find_variable(const std::string& name) const {
    auto it = variables_.find(name);
    if (it != variables_.end()) {
        return &it->second;
    }
    if (parent_) {
        return parent_->find_variable(name);
    }
    return nullptr;
}

const VariableEntry* VariableScope::find_for_reassign(const std::string& name) {
    auto it = variables_.find(name);
    if (it != variables_.end()) {
        if (it->second.kind == VariableKind::Const) {
            last_error_ = "Cannot reassign to const variable: " + name;
            return nullptr;
        }
        return &it->second;
    }
    if (parent_) {
        const VariableEntry* parent_entry = parent_->find_for_reassign(name);
        if (parent_entry) {
            return parent_entry;
        }
        if (!parent_->last_error().empty()) {
            last_error_ = parent_->last_error();
            return nullptr;
        }
    }
    last_error_ = "Undeclared variable in reassign: " + name;
    return nullptr;
}

bool VariableScope::declare_function(const FunctionEntry& fn) {
    if (functions_.find(fn.name) != functions_.end()) {
        last_error_ = "Duplicate function declaration in scope: " + fn.name;
        return false;
    }
    functions_[fn.name] = fn;
    return true;
}

const FunctionEntry* VariableScope::find_function(const std::string& name) const {
    auto it = functions_.find(name);
    if (it != functions_.end()) {
        return &it->second;
    }
    if (parent_) {
        return parent_->find_function(name);
    }
    return nullptr;
}

std::shared_ptr<TypeInfo> VariableScope::resolve_target_type(const std::string& expr) const {
    std::string trimmed = ConstSyntaxUtils::trim(expr);
    if (trimmed.empty()) return nullptr;

    size_t first_sep = trimmed.find_first_of(".[");
    std::string root_name = (first_sep == std::string::npos)
        ? trimmed
        : ConstSyntaxUtils::trim(trimmed.substr(0, first_sep));
    if (root_name.empty()) return nullptr;

    const VariableEntry* entry = find_variable(root_name);
    if (!entry || !entry->type_info) {
        return nullptr;
    }

    std::shared_ptr<TypeInfo> cur = entry->type_info;
    size_t i = (first_sep == std::string::npos) ? trimmed.size() : first_sep;

    while (i < trimmed.size()) {
        if (!cur) return nullptr;

        if (trimmed[i] == '.') {
            i++;
            while (i < trimmed.size() && (trimmed[i] == ' ' || trimmed[i] == '\t')) i++;
            size_t next_sep = trimmed.find_first_of(".[", i);
            std::string key = (next_sep == std::string::npos)
                ? ConstSyntaxUtils::trim(trimmed.substr(i))
                : ConstSyntaxUtils::trim(trimmed.substr(i, next_sep - i));
            i = (next_sep == std::string::npos) ? trimmed.size() : next_sep;

            if (key.empty() || cur->type != Type::Object) return nullptr;
            auto it = cur->object_fields.find(key);
            if (it != cur->object_fields.end()) {
                cur = it->second;
            } else if (cur->index_value_type) {
                cur = cur->index_value_type;
            } else {
                return nullptr;
            }
        } else if (trimmed[i] == '[') {
            i++;
            size_t close_pos = trimmed.find(']', i);
            if (close_pos == std::string::npos) return nullptr;
            std::string inner = ConstSyntaxUtils::trim(trimmed.substr(i, close_pos - i));
            i = close_pos + 1;

            if (inner.empty()) return nullptr;
            if (cur->type == Type::Array) {
                cur = cur->element_type;
            } else if (cur->type == Type::Object) {
                // 引用符付きキーがあれば外す
                std::string key = inner;
                if (key.size() >= 2 &&
                    ((key.front() == '"' && key.back() == '"') ||
                     (key.front() == '\'' && key.back() == '\''))) {
                    key = key.substr(1, key.size() - 2);
                }
                auto it = cur->object_fields.find(key);
                if (it != cur->object_fields.end()) {
                    cur = it->second;
                } else if (cur->index_value_type) {
                    cur = cur->index_value_type;
                } else {
                    return nullptr;
                }
            } else {
                return nullptr;
            }
        } else {
            return nullptr;
        }
    }

    return cur;
}

bool VariableScope::are_types_equal(
    const std::shared_ptr<TypeInfo>& a,
    const std::shared_ptr<TypeInfo>& b
) {
    if (!a || !b) return false;
    if (a->type != b->type) return false;

    switch (a->type) {
        case Type::Primitive:
            return normalize_prim_name(a->name) == normalize_prim_name(b->name);
        case Type::Array:
            return are_types_equal(a->element_type, b->element_type);
        case Type::Object: {
            if (a->object_fields.size() != b->object_fields.size()) return false;
            for (const auto& kv : a->object_fields) {
                auto it = b->object_fields.find(kv.first);
                if (it == b->object_fields.end()) return false;
                if (!are_types_equal(kv.second, it->second)) return false;
            }
            bool has_idx_a = (a->index_value_type != nullptr);
            bool has_idx_b = (b->index_value_type != nullptr);
            if (has_idx_a != has_idx_b) return false;
            if (has_idx_a && !are_types_equal(a->index_value_type, b->index_value_type)) {
                return false;
            }
            return true;
        }
        case Type::Union: {
            if (a->union_types.size() != b->union_types.size()) return false;
            for (size_t idx = 0; idx < a->union_types.size(); ++idx) {
                if (!are_types_equal(a->union_types[idx], b->union_types[idx])) return false;
            }
            return true;
        }
        default:
            return false;
    }
}