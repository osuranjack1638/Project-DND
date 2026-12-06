#include "routes/logRoutes.hpp"
#include "http/httpUtils.hpp"
#include "auth/sessionManager.hpp"
#include "supabase/supabaseClient.hpp"
#include "json/jsonParser.hpp"

#include <string>
#include <sstream>

namespace dnd::routes::log {

    namespace {
        std::string forwardSupabase(const dnd::supabase::RestResponse& supa) {
            if (supa.statusCode == 0) {
                return dnd::http::buildJsonResponse(502, "Bad Gateway", R"({"error": "supabase_unreachable"})");
            }
            std::string statusText = supa.ok ? "OK" : "Error";
            return dnd::http::buildJsonResponse(supa.statusCode, statusText, supa.body);
        }
    }

    bool matches(const dnd::http::ParsedRequest& req) {
        const std::string cleanPath = dnd::http::stripQueryString(req.path);

        if (req.method == "GET" && cleanPath == "/log"){
            return true;
        } else if (req.method == "POST" && cleanPath == "/log"){
            return true;
        }

        return false;
    }

    std::string dispatch(const dnd::http::ParsedRequest& req){
        const std::string cleanPath = dnd::http::stripQueryString(req.path);

        if (req.method == "GET" && cleanPath == "/log") {
            if (dnd::http::isDmAuthorized(req)){
                const std::string query = "/rest/v1/logs?select=*";
                return forwardSupabase(dnd::supabase::request("GET", query));
            }

            dnd::auth::sessionManager::playerSession session;
            if (!dnd::auth::sessionManager::isPlayerSessionValid(req, session)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"invalid_or_expired_token"})");
            }

            if (!dnd::http::isSafeId(session.playerId)) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_session_player_id"})");
            }

            const std::string query = "/rest/v1/logs?select=*&canSee=cs.%5B%22" + session.playerId + "%22%5D";
            return forwardSupabase(dnd::supabase::request("GET", query));
        } else if (req.method == "POST" && cleanPath == "/log"){
            if (!dnd::http::isDmAuthorized(req)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"dm_auth_required"})");
            }

            if (req.body.empty()) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"empty_body"})");
            }

            long long happenedOnTurn = 0;
            if (!dnd::json::extractJsonIntField(req.body, "happenedOnTurn", happenedOnTurn) || happenedOnTurn < 0) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_happened_on_turn"})");
            }

            std::vector<std::string> canSeeIds;
            if (!dnd::json::extractJsonStringArrayField(req.body, "canSee", canSeeIds) || canSeeIds.empty()) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_can_see"})");
            }

            for (const std::string& id : canSeeIds) {
                if (!dnd::http::isSafeId(id)) {
                    return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_can_see_uuid"})");
                }
            }

            const std::string description = dnd::json::extractJsonStringField(req.body, "description");
            if (description.empty()) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_description"})");
            }

            std::ostringstream canSeeJson;
            canSeeJson << "[";
            for (size_t idx = 0; idx < canSeeIds.size(); ++idx) {
                if (idx > 0) {
                    canSeeJson << ",";
                }
                canSeeJson << "\"" << dnd::json::escapeJsonString(canSeeIds[idx]) << "\"";
            }
            canSeeJson << "]";

            std::ostringstream payload;
            payload << R"({"happenedOnTurn":)" << happenedOnTurn << R"(,"canSee":)" << canSeeJson.str() << R"(,"description":")" << dnd::json::escapeJsonString(description) << R"("})";

            return forwardSupabase(dnd::supabase::request("POST", "/rest/v1/logs", payload.str(), "return=representation"));
        }

        return dnd::http::buildJsonResponse(404, "Not Found", R"({"error":"not_found"})");
    }
}