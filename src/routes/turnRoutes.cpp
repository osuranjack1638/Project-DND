#include "routes/turnRoutes.hpp"
#include "http/httpUtils.hpp"
#include "supabase/supabaseClient.hpp"

#include <string>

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
        }

        return false;
    }


    std::string dispatch(const dnd::http::ParsedRequest& req){
        const std::string cleanPath = dnd::http::stripQueryString(req.path);

        if (req.method == "GET" && cleanPath == "/game"){
            std::string query = std::string("/rest/v1/game?select=*");
            return forwardSupabase(dnd::supabase::request("GET", query));
        }

        return dnd::http::buildJsonResponse(404, "Not Found", R"({"error":"not_found"})");
    }

}