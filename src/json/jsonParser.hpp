#pragma once

#include <string>

namespace dnd::json{

    std::string extractJsonStringField(const std::string& json, const std::string& key);
}