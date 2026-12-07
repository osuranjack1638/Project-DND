#pragma once

#include <string>
#include <vector>

namespace dnd::log {

    std::string logAction(const long long& happenedOnTurn, const std::string& description, const std::vector<std::string>& canSee);
}