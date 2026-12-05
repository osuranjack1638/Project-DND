#pragma once

#include "http/httpUtils.hpp"
#include <string>

namespace dnd::routes {

std::string dispatch(const dnd::http::ParsedRequest& req);

}