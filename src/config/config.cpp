#include "config/config.hpp"

namespace dnd::config {
    std::string getEnvOrDefault(const char* name, const std::string& fallback) {
        const char* val = std::getenv(name);
        return (val != nullptr) ? std::string(val) : fallback;
    }

    int getPort(int fallback) {
        std::string raw = getEnvOrDefault("PORT", "");
        if (raw.empty()) {
            return fallback;
        }
        try {
            return std::stoi(raw);
        } catch (...) {
            return fallback;
        }
    }

    std::string getDmApiKey() {
        const char* envKey = std::getenv("DM_API_KEY");
        return envKey ? std::string(envKey) : std::string();
    }
}