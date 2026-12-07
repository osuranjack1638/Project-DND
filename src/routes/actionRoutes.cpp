#include "routes/actionRoutes.hpp"
#include "http/httpUtils.hpp"
#include "json/jsonParser.hpp"
#include "auth/sessionManager.hpp"
#include "supabase/supabaseClient.hpp"
#include "log/logManager.hpp"
#include "game/gameManager.hpp"

#include <string>
#include <sstream>
#include <vector>

namespace dnd::routes::action {

    namespace {
        std::string forwardSupabase(const dnd::supabase::RestResponse& supa) {
            if (supa.statusCode == 0) {
                return dnd::http::buildJsonResponse(502, "Bad Gateway", R"({"error":"supabase_unreachable"})");
            }
            std::string statusText = supa.ok ? "OK" : "Error";
            return dnd::http::buildJsonResponse(supa.statusCode, statusText, supa.body);
        }
    }

    bool matches(const dnd::http::ParsedRequest& req) {
        const std::string cleanPath = dnd::http::stripQueryString(req.path);

        if (req.method == "POST" && cleanPath == "/submitAction"){
            return true;
        } else if (req.method == "POST" && cleanPath == "/reviewAction") {
            return true;
        }

        return false;
    }

    std::string dispatch(const dnd::http::ParsedRequest& req){
        const std::string cleanPath = dnd::http::stripQueryString(req.path);
        
        if (req.method == "POST" && cleanPath == "/submitAction"){
            if (req.body.empty()) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"empty_body"})");
            }

            const std::string description = dnd::json::extractJsonStringField(req.body, "description");
            if (description.empty()){
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_credentials_format"})");
            }

            dnd::auth::sessionManager::playerSession session;
            if (!dnd::auth::sessionManager::isPlayerSessionValid(req, session)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"invalid_or_expired_token"})");
            }

            if (!dnd::http::isSafeId(session.playerId)) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_session_player_id"})");
            }

            const auto gameSupa = dnd::supabase::request("GET", "/rest/v1/game?select=currentPlayer");
            if (gameSupa.statusCode == 0) {
                return dnd::http::buildJsonResponse(502, "Bad Gateway", R"({"error":"supabase_unreachable"})");
            }
            if (!gameSupa.ok) {
                return forwardSupabase(gameSupa);
            }

            const std::string currentPlayer = dnd::json::extractJsonStringField(gameSupa.body, "currentPlayer");
            if (currentPlayer.empty()) {
                return dnd::http::buildJsonResponse(500, "Internal Server Error", R"({"error":"missing_current_player"})");
            }

            if (currentPlayer != session.playerId) {
                return dnd::http::buildJsonResponse(403, "Forbidden", R"({"error":"not_player_turn"})");
            }

            std::ostringstream payload;
            payload << R"({"description":")" << dnd::json::escapeJsonString(description) << R"(","submittedBy":")" << dnd::json::escapeJsonString(session.playerId) << R"("})";

            const auto insertSupa = dnd::supabase::request("POST", "/rest/v1/actions", payload.str(), "return=representation");
            return forwardSupabase(insertSupa);
        } else if (req.method == "POST" && cleanPath == "/reviewAction"){
            if (!dnd::http::isDmAuthorized(req)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"dm_auth_required"})");
            }

            if (req.body.empty()) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"empty_body"})");
            }

            const std::string status = dnd::json::extractJsonStringField(req.body, "status");
            const std::string narrative = dnd::json::extractJsonStringField(req.body, "narrative");
            if (status.empty() || narrative.empty()) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_credentials_format"})");
            }

            std::string idFilter;
            const std::string actionIdStr = dnd::json::extractJsonStringField(req.body, "id");
            long long actionIdNum = 0;
            if (!actionIdStr.empty() && dnd::http::isSafeId(actionIdStr)) {
                idFilter = "id=eq." + actionIdStr;
            } else if (dnd::json::extractJsonIntField(req.body, "id", actionIdNum)) {
                idFilter = "id=eq." + std::to_string(actionIdNum);
            } else {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_action_id"})");
            }

            const auto actionSupa = dnd::supabase::request("GET", "/rest/v1/actions?select=submittedBy&" + idFilter);
            if (actionSupa.statusCode == 0) {
                return dnd::http::buildJsonResponse(502, "Bad Gateway", R"({"error":"supabase_unreachable"})");
            }
            if (!actionSupa.ok) {
                return forwardSupabase(actionSupa);
            }

            const long long turn = dnd::game::getTurn();
            if (turn < 0) {
                return dnd::http::buildJsonResponse(500, "Internal Server Error", R"({"error":"invalid_turn_value"})");
            }

            std::vector<std::string> canSee;
            const std::string submittedBy = dnd::json::extractJsonStringField(actionSupa.body, "submittedBy");
            if (!submittedBy.empty() && dnd::http::isSafeId(submittedBy)) {
                canSee.push_back(submittedBy);
            }
            if (!canSee.empty()) {
                dnd::log::logAction(turn, narrative, canSee);
            }

            std::ostringstream payload;
            if (status == "true" || status == "false") {
                payload << R"({"status":)" << status << "}";
            } else {
                payload << R"({"status":")" << dnd::json::escapeJsonString(status) << R"("})";
            }

            const std::string patchPath = "/rest/v1/actions?" + idFilter;
            const auto patchSupa = dnd::supabase::request("PATCH", patchPath, payload.str(), "return=representation");
            return forwardSupabase(patchSupa);
        }

        return dnd::http::buildJsonResponse(404, "Not Found", R"({"error":"not_found"})");
    }
}