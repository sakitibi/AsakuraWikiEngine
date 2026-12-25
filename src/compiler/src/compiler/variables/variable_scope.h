#pragma once

#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include <utility>
#include "type/type_info.h"

enum class VariableKind {
    Const,
    Let,
    Param
};

struct VariableEntry {
    VariableKind kind;
    std::shared_ptr<TypeInfo> type_info;
};

struct FunctionParam {
    std::string name;
    std::shared_ptr<TypeInfo> type_info;
};

struct FunctionEntry {
    std::string name;
    std::shared_ptr<TypeInfo> return_type;
    std::vector<FunctionParam> params;
};

class VariableScope {
    public:
        explicit VariableScope(std::shared_ptr<VariableScope> parent = nullptr)
            : parent_(std::move(parent)) {}

        bool declare(const std::string& name, VariableKind kind, const std::shared_ptr<TypeInfo>& type_info);
        const VariableEntry* find_variable(const std::string& name) const;
        const VariableEntry* find_for_reassign(const std::string& name);

        bool declare_function(const FunctionEntry& fn);
        const FunctionEntry* find_function(const std::string& name) const;

        std::shared_ptr<TypeInfo> resolve_target_type(const std::string& expr) const;
        std::shared_ptr<TypeInfo> resolve_target_type_with_reason(
            const std::string& expr,
            std::string& out_reason
        ) const;

        static bool are_types_equal(
            const std::shared_ptr<TypeInfo>& a,
            const std::shared_ptr<TypeInfo>& b
        );

        std::shared_ptr<VariableScope> parent() const { return parent_; }
        const std::string& last_error() const { return last_error_; }
        void set_error(const std::string& err) { last_error_ = err; }
        void clear_error() { last_error_.clear(); }

    private:
        std::shared_ptr<VariableScope> parent_;
        std::unordered_map<std::string, VariableEntry> variables_;
        std::unordered_map<std::string, FunctionEntry> functions_;
        std::string last_error_;
};