#include "routes/authRoutes.hpp"
#include "http/httpUtils.hpp"
#include "json/jsonParser.hpp"
#include "supabase/supabaseClient.hpp"
#include "auth/passwordHash.hpp"
#include "auth/sessionManager.hpp"
#include "events/eventsManager.hpp"

#include <string>
#include <sstream>

namespace dnd::routes::auth {

    bool matches(const dnd::http::ParsedRequest& req){
        const std::string cleanPath = dnd::http::stripQueryString(req.path);

        if (req.method == "POST" && cleanPath == "/login"){
            return true;
        }

        return false;
    }

    std::string dispatch(const dnd::http::ParsedRequest& req){
        const std::string cleanPath = dnd::http::stripQueryString(req.path);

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

            dnd::auth::sessionManager::createSession(username, dbId, dbUser, token);
            dnd::eventsManager::dispatch(dnd::eventsManager::gameEvent{dnd::eventsManager::eventType::PlayerLoggedIn, dbId, {{"username", dbUser.empty() ? username : dbUser}}});

            std::ostringstream body;
            body << R"({"token":")" << token << R"(","player_id":")" << dbId << R"(","expires_in":86400})";
            return dnd::http::buildJsonResponse(200, "OK", body.str());
        }

        return dnd::http::buildJsonResponse(404, "Not Found", R"({"error":"not_found"})");
    }
}