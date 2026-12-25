#pragma once

#include <string>
#include <unordered_map>
#include <memory>
#include "type/type_info.h"

enum class VariableKind {
    Const,
    Let
};

struct VariableEntry {
    VariableKind kind;
    std::shared_ptr<TypeInfo> type_info;
};

class VariableScope {
    public:
        bool declare(const std::string& name, VariableKind kind, const std::shared_ptr<TypeInfo>& type_info);
        const VariableEntry* find_for_reassign(const std::string& name);
        const std::string& last_error() const { return last_error_; }
        void clear_error() { last_error_.clear(); }

    private:
        std::unordered_map<std::string, VariableEntry> variables_;
        std::string last_error_;
};