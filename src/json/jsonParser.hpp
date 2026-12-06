#pragma once

#include <string>

namespace dnd::json{

    std::string extractJsonStringField(const std::string& json, const std::string& key);
    bool extractJsonIntField(const std::string& json, const std::string& key, long long& outValue);
    std::string escapeJsonString(const std::string& value);
}