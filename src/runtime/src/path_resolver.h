#pragma once

#include "const_value.h"
#include <string>
#include <map>

class PathResolver {
    public:
        static ConstValue resolve(
            const ConstValue& root,
            const std::string& path,
            const std::map<std::string, ConstValue>& constants
        );

    private:
        static std::string trim_ws(const std::string& s);
        static std::string resolve_key_token(
            const std::string& token,
            const std::map<std::string, ConstValue>& constants
        );
};