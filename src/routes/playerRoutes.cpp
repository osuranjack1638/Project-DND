#include "routes/playerRoutes.hpp"
#include "http/httpUtils.hpp"
#include "supabase/supabaseClient.hpp"
#include "auth/sessionManager.hpp"

#include <string>

namespace dnd::routes::player {

    namespace {
        constexpr const char* kPublicPlayerColumns = "id,username,name,level,currency";
        const std::string playerPrefix = "/players/";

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

        std::string forwardSupabase(const dnd::supabase::RestResponse& supa) {
            if (supa.statusCode == 0) {
                return dnd::http::buildJsonResponse(502, "Bad Gateway", R"({"error": "supabase_unreachable"})");
            }
            std::string statusText = supa.ok ? "OK" : "Error";
            return dnd::http::buildJsonResponse(supa.statusCode, statusText, supa.body);
        }
    }

    bool matches(const dnd::http::ParsedRequest& req){
        const std::string cleanPath = dnd::http::stripQueryString(req.path);

        if (req.method == "GET" && cleanPath == "/players"){
            return true;
        } else if (req.method == "GET" && dnd::http::startsWith(cleanPath, playerPrefix) && cleanPath.size() > playerPrefix.size()){
            return true;
        } else if (req.method == "GET" && cleanPath == "/me"){
            return true;
        }

        return false;
    }

    std::string dispatch(const dnd::http::ParsedRequest& req){
        const std::string cleanPath = dnd::http::stripQueryString(req.path);

        if (req.method == "GET" && cleanPath == "/players") {
            if (!dnd::http::isDmAuthorized(req)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"dm_auth_required"})");
            }
            std::string query = std::string("/rest/v1/players?select=") + kPublicPlayerColumns;
            return forwardSupabase(dnd::supabase::request("GET", query));
        } else if (req.method == "GET" && dnd::http::startsWith(cleanPath, playerPrefix) && cleanPath.size() > playerPrefix.size()) {
            if (!dnd::http::isDmAuthorized(req)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"dm_auth_required"})");
            }
            std::string playerId = cleanPath.substr(playerPrefix.size());
            if (!dnd::http::isSafeId(playerId)) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_id"})");
            }
            std::string query = "/rest/v1/players?id=eq." + playerId + "&select=" + kPublicPlayerColumns;
            return forwardSupabase(dnd::supabase::request("GET", query));
        } else if (req.method == "GET" && cleanPath == "/me") {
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