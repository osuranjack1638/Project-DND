#pragma once

#include <string>

namespace dnd::config {
    std::string getEnvOrDefault(const char* name, const std::string& fallback = "");
    int getPort(int fallback = 8080);
    std::string getDmApiKey();
}