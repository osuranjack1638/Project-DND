#pragma once

#include <string>

#include "http/httpUtils.hpp"

namespace dnd::routes::auth {

    bool matches(const dnd::http::ParsedRequest& req);
    std::string dispatch(const dnd::http::ParsedRequest& req);
}