#include "jsonParser.hpp"

#include <string>

namespace dnd::json {

    std::string extractJsonStringField(const std::string& json, const std::string& key) {
        const std::string needle = "\"" + key + "\"";
        auto keyPos = json.find(needle);
        if (keyPos == std::string::npos) {
            return {};
        }

        auto colonPos = json.find(':', keyPos + needle.size());
        if (colonPos == std::string::npos) {
            return {};
        }

        auto firstQuote = json.find('"', colonPos + 1);
        if (firstQuote == std::string::npos) {
            return {};
        }

        std::string out;
        for (size_t i = firstQuote + 1; i < json.size(); ++i) {
            char c = json[i];
            if (c == '\\' && i + 1 < json.size()) {
                ++i;
                out.push_back(json[i]);
            } else if (c == '"') {
                return out;
            } else {
                out.push_back(c);
            }
        }

        return {};
    }

    bool extractJsonIntField(const std::string& json, const std::string& key, long long& outValue){
        const std::string needle = "\"" + key + "\"";
        auto keyPos = json.find(needle);
        if (keyPos == std::string::npos) {
            return false;
        }

        auto colonPos = json.find(':', keyPos + needle.size());
        if (colonPos == std::string::npos) {
            return false;
        }

        size_t i = colonPos + 1;
        while (i < json.size() && std::isspace(static_cast<unsigned char>(json[i]))) {
            ++i;
        }

        if (i < json.size() && json[i] == '"') {
            ++i;
        }

        size_t start = i;
        if (i < json.size() && (json[i] == '-' || json[i] == '+')) {
            ++i;
        }

        while (i < json.size() && std::isdigit(static_cast<unsigned char>(json[i]))) {
            ++i;
        }

        if (i == start) {
            return false;
        }

        try {
            outValue = std::stoll(json.substr(start, i - start));
            return true;
        } catch (...) {
            return false;
        }
    }

    std::string escapeJsonString(const std::string& value) {
        std::string out;
        out.reserve(value.size());
        for (char c : value) {
            if (c == '\\' || c == '"') {
                out.push_back('\\');
            }
            out.push_back(c);
        }
        return out;
    }
}