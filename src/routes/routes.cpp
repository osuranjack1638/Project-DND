#include "routes/routes.hpp"
#include "routes/authRoutes.hpp"
#include "routes/playerRoutes.hpp"
#include "routes/turnRoutes.hpp"
#include "routes/logRoutes.hpp"
#include "routes/actionRoutes.hpp"
#include "http/httpUtils.hpp"


namespace dnd::routes {

    std::string dispatch(const dnd::http::ParsedRequest& req) {
        if (dnd::routes::auth::matches(req)){
            return dnd::routes::auth::dispatch(req);
        } else if (dnd::routes::player::matches(req)){
            return dnd::routes::player::dispatch(req);
        } else if (dnd::routes::turn::matches(req)){
            return dnd::routes::turn::dispatch(req);
        } else if (dnd::routes::log::matches(req)){
            return dnd::routes::log::dispatch(req);
        } else if (dnd::routes::action::matches(req)){
            return dnd::routes::action::dispatch(req);
        }

        const std::string cleanPath = dnd::http::stripQueryString(req.path);

        if (req.method == "GET" && cleanPath == "/ping") {
            return dnd::http::buildJsonResponse(200, "OK", R"({"status":"ok","message":"pong"})");
        }

        return dnd::http::buildJsonResponse(404, "Not Found", R"({"error":"not_found"})");
    }
}