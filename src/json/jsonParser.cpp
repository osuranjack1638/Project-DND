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
}