#include "http/httpUtils.hpp"
#include "config/config.hpp"

#include <sstream>

namespace dnd::http {

    namespace {
        std::string toLower(std::string s){
            for (char& c : s) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return s;
        }

        std::string trim(const std::string s){
            size_t start = 0;
            while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))){
                ++start;
            }
            size_t end = s.size();
            while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
                --end;
            }
            return s.substr(start, end - start);
        }

        bool constantTimeEquals(const std::string& a, const std::string& b) {
            if (a.size() != b.size()) {
                return false;
            }
            unsigned char diff = 0;
            for (size_t i = 0; i < a.size(); ++i) {
                diff |= static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i]);
            }
            return diff == 0;
        }
    }

    ParsedRequest parseRawRequest(const std::string& raw) {
        ParsedRequest req;
        auto headerEnd = raw.find("\r\n\r\n");
        std::string head = (headerEnd == std::string::npos) ? raw : raw.substr(0, headerEnd);
        if (headerEnd != std::string::npos) {
            req.body = raw.substr(headerEnd + 4);
        }

        std::istringstream stream(head);
        std::string requestLine;
        if (std::getline(stream, requestLine)) {
            if (!requestLine.empty() && requestLine.back() == '\r') {
                requestLine.pop_back();
            }
            std::istringstream firstLine(requestLine);
            std::string version;
            firstLine >> req.method >> req.path >> version;
        }

        std::string line;
        while (std::getline(stream, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            auto colon = line.find(':');
            if (colon != std::string::npos) {
                std::string key = toLower(trim(line.substr(0, colon)));
                std::string val = trim(line.substr(colon + 1));
                req.headers[key] = val;
            }
    }

    return req;
}

    std::string buildJsonResponse(int statusCode, const std::string& statusText, const std::string& jsonBody){
        std::ostringstream oss;
        oss << "HTTP/1.1 " << statusCode << " " << statusText << "\r\n"
            << "Content-Type: application/json\r\n"
            << "Content-Length: " << jsonBody.size() << "\r\n"
            << "Connection: close\r\n\r\n"
            << jsonBody;

        return oss.str();
    }

    std::string stripQueryString(const std::string& path){
        auto pos = path.find('?');
        return (pos == std::string::npos) ? path : path.substr(0, pos);
    }

    bool isSafeId(const std::string& value){
        if (value.empty() || value.size() > 128){
            return false;
        }

        for (char c : value){
            bool ok = (c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z' || c >= '0' && c <= '9' || c == '-' || c == '_');
            if (!ok){
                return false;
            }
        }

        return true;
    }
    
    bool startsWith(const std::string& str, const std::string& prefix) {
        return str.size() >= prefix.size() && str.compare(0, prefix.size(), prefix) == 0;
    }

    std::string extractQueryParam(const std::string& pathWithQuery, const std::string& key) {
        auto qPos = pathWithQuery.find('?');
        if (qPos == std::string::npos) {
            return {};
        }

        std::string query = pathWithQuery.substr(qPos + 1);
        size_t pos = 0;
        while (pos < query.size()) {
            size_t amp = query.find('&', pos);
            std::string pair = (amp == std::string::npos) ? query.substr(pos) : query.substr(pos, amp - pos);
            size_t eq = pair.find('=');
            if (eq != std::string::npos) {
                if (pair.substr(0, eq) == key) {
                    return pair.substr(eq + 1);
                }
            }
            if (amp == std::string::npos) {
                break;
            }
            pos = amp + 1;
        }
        return {};
    }

    bool isDmAuthorized(const dnd::http::ParsedRequest& req) {
        const std::string expectedKey = dnd::config::getDmApiKey();
        if (expectedKey.empty()) {
            return false;
        }

        auto it = req.headers.find("authorization");
        if (it == req.headers.end()) {
                return false;
        }

        const std::string prefix = "Bearer ";
        if (!startsWith(it->second, prefix)) {
            return false;
        }

        const std::string providedToken = it->second.substr(prefix.size());
        return constantTimeEquals(providedToken, expectedKey);
    }
}