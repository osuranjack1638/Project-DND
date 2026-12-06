#include "routes/routes.hpp"
#include "supabase/supabaseClient.hpp"
#include "auth/passwordHash.hpp"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <random>
#include <sstream>
#include <iomanip>
#include <string>
#include <unordered_map>
#include <openssl/rand.h>

namespace dnd::routes {

    namespace {
        constexpr const char* kPublicPlayerColumns = "id,username,name,level,currency";

        struct PlayerSession{
            std::string playerId;
            std::string username;
            std::chrono::steady_clock::time_point expiresAt;
        };

        std::mutex g_sessionMutex;
        std::unordered_map<std::string, PlayerSession> g_sessions;

        std::string generateSessionToken() {
            constexpr int kTokenBytes = 32;
            std::vector<uint8_t> buf(kTokenBytes);

            if (RAND_bytes(buf.data(), kTokenBytes) != 1) {
                return {};
            }

            std::ostringstream oss;
            oss << std::hex << std::setfill('0');
            for (uint8_t byte : buf) {
                oss << std::setw(2) << static_cast<unsigned int>(byte);
            }
            return oss.str();
        }

        std::string extractJsonStringField(const std::string& json, const std::string& key){
            const std::string needle = "\"" + key + "\"";
            auto keyPos = json.find(needle);
            if (keyPos == std::string::npos){
                return {};
            }

            auto colonPos = json.find(':', keyPos + needle.size());
            if (colonPos == std::string::npos){
                return {};
            }

            auto firstQuote = json.find('"', colonPos + 1);
            if (firstQuote == std::string::npos){
                return {};
            }

            std::string out;
            for (size_t i = firstQuote + 1; i < json.size(); ++i){
                char c = json[i];
                if (c == '\\' && i + 1 < json.size()){
                    ++i;
                    out.push_back(json[i]);
                } else if (c == '"'){
                    return out;
                } else {
                    out.push_back(c);
                }
            }

            return {};
        }

        bool startsWith(const std::string& str, const std::string& prefix){
            return str.size() >= prefix.size() && str.compare(0, prefix.size(), prefix) == 0;
        }

        bool isPlayerSessionValid(const dnd::http::ParsedRequest& req, PlayerSession& outSession){
            auto it = req.headers.find("authorization");
            if (it == req.headers.end()){
                return false;
            }

            const std::string prefix = "Bearer ";
            if (!startsWith(it->second, prefix)){
                return false;
            }

            const std::string token = it->second.substr(prefix.size());
            if (token.empty()) {
                return false;
            }

            const auto now = std::chrono::steady_clock::now();
            std::lock_guard<std::mutex> lock(g_sessionMutex);
            auto seesIt = g_sessions.find(token);
            if (seesIt == g_sessions.end()){
                return false;
            }

            if (now >= seesIt->second.expiresAt){
                g_sessions.erase(seesIt);
                return false;
            }
            outSession = seesIt->second;
            return true;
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

        std::string getDmApiKey() {
            const char* envKey = std::getenv("DM_API_KEY");
            return envKey ? std::string(envKey) : std::string();
        }

        bool isDmAuthorized(const dnd::http::ParsedRequest& req) {
            const std::string expectedKey = getDmApiKey();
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

        std::string forwardSupabase(const dnd::supabase::RestResponse& supa){
            if (supa.statusCode == 0){
                return dnd::http::buildJsonResponse(502, "Bad Gateway", R"({"error": "supabase_unreachable"})");
            }
            std::string statusText = supa.ok ? "OK" : "Error";
            return dnd::http::buildJsonResponse(supa.statusCode, statusText, supa.body);
        }
    }

    std::string dispatch(const dnd::http::ParsedRequest& req){
        const std::string cleanPath = dnd::http::stripQueryString(req.path);
        const std::string playerPrefix = "/players/";

        if (req.method == "GET" && cleanPath == "/ping"){
            return dnd::http::buildJsonResponse(200, "OK", R"({"status":"ok","message":"pong"})");
        }

        if (req.method == "GET" && cleanPath == "/players") {
            if (!isDmAuthorized(req)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"dm_auth_required"})");
            }
            std::string query = std::string("/rest/v1/players?select=") + kPublicPlayerColumns;
            return forwardSupabase(dnd::supabase::request("GET", query));
        }

        if (req.method == "POST" && cleanPath == "/players"){
            if (!isDmAuthorized(req)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"dm_auth_required"})");
            }
            if (req.body.empty()){
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"empty_body"})");
            }
            return forwardSupabase(dnd::supabase::request("POST", "/rest/v1/players", req.body, "return=representation"));
        }

        if (req.method == "GET" && startsWith(cleanPath, playerPrefix) && cleanPath.size() > playerPrefix.size()) {
            if (!isDmAuthorized(req)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"dm_auth_required"})");
            }
            std::string playerId = cleanPath.substr(playerPrefix.size());
            if (!dnd::http::isSafeId(playerId)) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_id"})");
            }
            std::string query = "/rest/v1/players?id=eq." + playerId + "&select=" + kPublicPlayerColumns;
            return forwardSupabase(dnd::supabase::request("GET", query));
        }

        if (req.method == "POST" && cleanPath == "/login"){
            if (req.body.empty()){
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"empty_body"})");
            }

            const std::string username = extractJsonStringField(req.body, "username");
            const std::string password = extractJsonStringField(req.body, "password");
            if (username.empty() || password.empty() || !dnd::http::isSafeId(username)) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_credentials_format"})");
            }

            const std::string query = "/rest/v1/players?username=eq." + username + "&select=id,username,password";
            const auto supa = dnd::supabase::request("GET", query);
            if (supa.statusCode == 0) {
                return dnd::http::buildJsonResponse(502, "Bad Gateway", R"({"error":"supabase_unreachable"})");
            }
            if (!supa.ok) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"invalid_login"})");
            }

            const std::string dbId = extractJsonStringField(supa.body, "id");
            const std::string dbUser = extractJsonStringField(supa.body, "username");
            const std::string dbPasswordHash = extractJsonStringField(supa.body, "password");
            if (dbId.empty() || dbPasswordHash.empty() || !dnd::auth::verifyPassword(password, dbPasswordHash)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"invalid_login"})");
            }

            const std::string token = generateSessionToken();
            if (token.empty()){
                return dnd::http::buildJsonResponse(500, "Internal Server Error", R"({"error":"token_generation_failed"})");
            }

            {
                std::lock_guard<std::mutex> lock(g_sessionMutex);
                g_sessions[token] = PlayerSession{dbId, dbUser.empty() ? username : dbUser, std::chrono::steady_clock::now() + std::chrono::hours(24)};
            }

            std::ostringstream body;
            body << R"({"token":")" << token << R"(","player_id":")" << dbId << R"(","expires_in":86400})";
            return dnd::http::buildJsonResponse(200, "OK", body.str());
        }

        return dnd::http::buildJsonResponse(404, "Not Found", R"({"error":"not_found"})");
    }
}