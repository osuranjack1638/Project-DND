#include "routes/routes.hpp"
#include "supabase/supabaseClient.hpp"
#include "auth/passwordHash.hpp"
#include "auth/sessionManager.hpp"
#include "json/jsonParser.hpp"
#include "events/eventsManager.hpp"

#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace dnd::routes {

    namespace {
        constexpr const char* kPublicPlayerColumns = "id,username,name,level,currency";

        bool isAllowedPlayerField(const std::string& field) {
            static constexpr const char* kAllowedFields[] = {
                "id",
                "username",
                "name",
                "level",
                "currency"
            };
            for (const char* allowed : kAllowedFields) {
                if (field == allowed) {
                    return true;
                }
            }
            return false;
        }

        bool startsWith(const std::string& str, const std::string& prefix) {
            return str.size() >= prefix.size() && str.compare(0, prefix.size(), prefix) == 0;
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

        std::string forwardSupabase(const dnd::supabase::RestResponse& supa) {
            if (supa.statusCode == 0) {
                return dnd::http::buildJsonResponse(502, "Bad Gateway", R"({"error": "supabase_unreachable"})");
            }
            std::string statusText = supa.ok ? "OK" : "Error";
            return dnd::http::buildJsonResponse(supa.statusCode, statusText, supa.body);
        }
    }

    std::string dispatch(const dnd::http::ParsedRequest& req) {
        const std::string cleanPath = dnd::http::stripQueryString(req.path);
        const std::string playerPrefix = "/players/";

        if (req.method == "GET" && cleanPath == "/ping") {
            return dnd::http::buildJsonResponse(200, "OK", R"({"status":"ok","message":"pong"})");
        }

        if (req.method == "GET" && cleanPath == "/players") {
            if (!isDmAuthorized(req)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"dm_auth_required"})");
            }
            std::string query = std::string("/rest/v1/players?select=") + kPublicPlayerColumns;
            return forwardSupabase(dnd::supabase::request("GET", query));
        }

        if (req.method == "POST" && cleanPath == "/players") {
            if (!isDmAuthorized(req)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"dm_auth_required"})");
            }
            if (req.body.empty()) {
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

        if (req.method == "POST" && cleanPath == "/login") {
            if (req.body.empty()) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"empty_body"})");
            }

            const std::string username = dnd::json::extractJsonStringField(req.body, "username");
            const std::string password = dnd::json::extractJsonStringField(req.body, "password");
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

            const std::string dbId = dnd::json::extractJsonStringField(supa.body, "id");
            const std::string dbUser = dnd::json::extractJsonStringField(supa.body, "username");
            const std::string dbPasswordHash = dnd::json::extractJsonStringField(supa.body, "password");
            if (dbId.empty() || dbPasswordHash.empty() || !dnd::auth::passwordHash::verifyPassword(password, dbPasswordHash)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"invalid_login"})");
            }

            const std::string token = dnd::auth::sessionManager::generateSessionToken();
            if (token.empty()) {
                return dnd::http::buildJsonResponse(500, "Internal Server Error", R"({"error":"token_generation_failed"})");
            }

            {
                std::lock_guard<std::mutex> lock(dnd::auth::sessionManager::g_sessionMutex);
                dnd::auth::sessionManager::g_sessions[token] = dnd::auth::sessionManager::playerSession{
                    dbId,
                    dbUser.empty() ? username : dbUser,
                    std::chrono::steady_clock::now() + std::chrono::hours(24)
                };
            }

            dnd::eventsManager::dispatch(dnd::eventsManager::gameEvent{dnd::eventsManager::eventType::PlayerLoggedIn, dbId, {{"username", dbUser.empty() ? username : dbUser}}});

            std::ostringstream body;
            body << R"({"token":")" << token << R"(","player_id":")" << dbId << R"(","expires_in":86400})";
            return dnd::http::buildJsonResponse(200, "OK", body.str());
        }

        if (req.method == "GET" && cleanPath == "/me") {
            dnd::auth::sessionManager::playerSession session;
            if (!dnd::auth::sessionManager::isPlayerSessionValid(req, session)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"invalid_or_expired_token"})");
            }

            if (!dnd::http::isSafeId(session.playerId)) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_session_player_id"})");
            }

            const std::string field = dnd::http::extractQueryParam(req.path, "field");
            std::string selectClause = kPublicPlayerColumns;

            if (!field.empty()) {
                if (!isAllowedPlayerField(field)) {
                    return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_or_disallowed_field"})");
                }
                if (field == "id"){
                    selectClause = "id";
                } else {
                    selectClause = "id," + field;
                }
            }

            std::string query = "/rest/v1/players?id=eq." + session.playerId + "&select=" + selectClause;
            return forwardSupabase(dnd::supabase::request("GET", query));
        }

        return dnd::http::buildJsonResponse(404, "Not Found", R"({"error":"not_found"})");
    }
}