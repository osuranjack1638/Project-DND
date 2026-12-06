#pragma once

#include <string>
#include <unordered_map>

namespace dnd::http {
    struct ParsedRequest {
        std::string method;
        std::string path;
        std::unordered_map<std::string, std::string> headers;
        std::string body;
    };

    ParsedRequest parseRawRequest(const std::string& raw);
    std::string buildJsonResponse(int statusCode, const std::string& statusText, const std::string& jsonBody);
    std::string stripQueryString(const std::string& path);
    bool isSafeId(const std::string& value);
    bool startsWith(const std::string& str, const std::string& prefix);
    std::string extractQueryParam(const std::string& pathWithQuery, const std::string& key);
    bool isDmAuthorized(const dnd::http::ParsedRequest& req);
}