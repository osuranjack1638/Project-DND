#pragma once

#include <string>
#include <vector>

namespace dnd::json{

    std::string extractJsonStringField(const std::string& json, const std::string& key);
    bool extractJsonIntField(const std::string& json, const std::string& key, long long& outValue);
    bool extractJsonStringArrayField(const std::string& json, const std::string& key, std::vector<std::string>& outItems);
    std::string escapeJsonString(const std::string& value);
}