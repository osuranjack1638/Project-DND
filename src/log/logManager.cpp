#include "log/logManager.hpp"
#include "json/jsonParser.hpp"
#include "supabase/supabaseClient.hpp"
#include "http/httpUtils.hpp"

#include <string>
#include <vector>
#include <sstream>

namespace dnd::log {

    namespace {
        std::string forwardSupabase(const dnd::supabase::RestResponse& supa) {
            if (supa.statusCode == 0) {
                return dnd::http::buildJsonResponse(502, "Bad Gateway", R"({"error": "supabase_unreachable"})");
            }
            std::string statusText = supa.ok ? "OK" : "Error";
            return dnd::http::buildJsonResponse(supa.statusCode, statusText, supa.body);
        }
    }

    std::string logAction(const long long& happenedOnTurn, const std::string& description, const std::vector<std::string>& canSee){
        if (happenedOnTurn < 0){
            return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"Invalid_credentials_format"})");
        }

        if (description.empty()){
            return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"Invalid_credentials_format"})");
        }

        if (canSee.empty()){
            return dnd::http::buildJsonResponse(400, "Bad Request", R"({"error":"Invalid_credentials_format"})");
        }

        std::ostringstream canSeeJson;
        canSeeJson << "[";
        for (size_t idx = 0; idx < canSee.size(); ++idx) {
            if (idx > 0) {
                canSeeJson << ",";
            }
            canSeeJson << "\"" << dnd::json::escapeJsonString(canSee[idx]) << "\"";
        }
        canSeeJson << "]";

        std::ostringstream payload;
        payload << R"({"happenedOnTurn":)" << happenedOnTurn << R"(,"canSee":)" << canSeeJson.str() << R"(,"description":")" << dnd::json::escapeJsonString(description) << R"("})";

        return forwardSupabase(dnd::supabase::request("POST", "/rest/v1/logs", payload.str(), "return=representation"));
    }
}