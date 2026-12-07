#pragma once

#include "http/httpUtils.hpp"

#include <string>

namespace dnd::routes::action {

    bool matches(const dnd::http::ParsedRequest& req);
    std::string dispatch(const dnd::http::ParsedRequest& req);
}