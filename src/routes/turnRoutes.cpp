#include "routes/turnRoutes.hpp"
#include "http/httpUtils.hpp"
#include "supabase/supabaseClient.hpp"
#include "json/jsonParser.hpp"
#include "events/eventsManager.hpp"

#include <string>
#include <sstream>

namespace dnd::routes::turn {

    namespace {
        const std::string gamePrefix = "/game/";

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

        if (req.method == "GET" && cleanPath == "/game") {
            return true;
        } else if (req.method == "POST" && cleanPath == "/nextTurn"){
            return true;
        }

        return false;
    }


    std::string dispatch(const dnd::http::ParsedRequest& req){
        const std::string cleanPath = dnd::http::stripQueryString(req.path);

        if (req.method == "GET" && cleanPath == "/game"){
            std::string query = std::string("/rest/v1/game?select=id,createdAt,turn,nextPlayer,currentPlayer");
            return forwardSupabase(dnd::supabase::request("GET", query));
        } else if (req.method == "POST" && cleanPath == "/nextTurn"){
            if (req.body.empty()) {
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"empty_body"})");
            }

            if (!dnd::http::isDmAuthorized(req)) {
                return dnd::http::buildJsonResponse(401, "Unauthorized", R"({"error":"dm_auth_required"})");
            }

            const std::string nextPlayer = dnd::json::extractJsonStringField(req.body, "nextPlayer");
            if (nextPlayer.empty() || !dnd::http::isSafeId(nextPlayer)){
                return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"invalid_credentials_format"})");
            }

            const auto getSupa = dnd::supabase::request("GET", "/rest/v1/game?select=*");
            if (getSupa.statusCode == 0) {
                return dnd::http::buildJsonResponse(502, "Bad Gateway", R"({"error":"supabase_unreachable"})");
            }
            if (!getSupa.ok) {
                return forwardSupabase(getSupa);
            }

            const std::string rowId = dnd::json::extractJsonStringField(getSupa.body, "id");
            const std::string dbNextPlayer = dnd::json::extractJsonStringField(getSupa.body, "nextPlayer");

            long long dbTurn = 0;
            if (!dnd::json::extractJsonIntField(getSupa.body, "turn", dbTurn)) {
                return dnd::http::buildJsonResponse(500, "Internal Server Error", R"({"error":"invalid_turn_value"})");
            }

            const std::string newCurrentPlayer = dbNextPlayer.empty() ? nextPlayer : dbNextPlayer;
            const std::string newNextPlayer = nextPlayer;
            const long long newTurn = dbTurn + 1;

            std::ostringstream patchBody;
            patchBody << R"({"currentPlayer":")" << dnd::json::escapeJsonString(newCurrentPlayer) << R"(","nextPlayer":")" << dnd::json::escapeJsonString(newNextPlayer) << R"(","turn":)" << newTurn << "}";

            std::string patchPath = "/rest/v1/game";
            if (!rowId.empty() && dnd::http::isSafeId(rowId)) {
                patchPath += "?id=eq." + rowId;
            }

            const auto patchSupa = dnd::supabase::request("PATCH", patchPath, patchBody.str(), "return=representation");
            return forwardSupabase(patchSupa);
        }

        return dnd::http::buildJsonResponse(404, "Not Found", R"({"error":"not_found"})");
    }

}