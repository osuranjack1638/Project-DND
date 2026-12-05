#include "routes/routes.hpp"
#include "supabase/supabaseClient.hpp"

#include <string>

namespace dnd::routes {

    namespace {
        bool startsWith(const std::string& str, const std::string& prefix){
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

        if (req.method == "GET" && cleanPath == "/players"){
            return forwardSupabase(dnd::supabase::request("GET", "/rest/v1/players?select=*"));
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

        if (req.method == "GET" && startsWith(cleanPath, playerPrefix) && cleanPath.size() > playerPrefix.size()){
            std::string playerId = cleanPath.substr(playerPrefix.size());
            if (!dnd::http::isSafeId(playerId)){
                return dnd::http::buildJsonResponse(400, "Bad Request", "/rest/v1/players?id=eq." + playerId + "&select=*");
            }
            return forwardSupabase(dnd::supabase::request("GET", "/rest/v1/players?id=eq." + playerId + "&select=*"));
        }

        return dnd::http::buildJsonResponse(404, "Not Found", R"({"error":"not_found"})");
    }
}