#pragma once

#include "http/httpUtils.hpp"

#include <string>

namespace dnd::routes::turn {

    bool matches(const dnd::http::ParsedRequest& req);
    std::string dispatch(const dnd::http::ParsedRequest& req);
}