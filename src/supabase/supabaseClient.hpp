#pragma once

#include <string>

namespace dnd::supabase {

    struct RestResponse {
        bool ok = false;
        int statusCode = 0;
        std::string body;
    };

    RestResponse request(
        const std::string& method,
        const std::string& restPath,
        const std::string& jsonBody = "",
        const std::string& preferHeader = ""
    );

}