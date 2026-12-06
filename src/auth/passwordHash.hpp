#pragma once

#include <string>

namespace dnd::auth::passwordHash {
    std::string hashPassword(const std::string& plainPassword, int iterations = 100000);
    bool verifyPassword(const std::string& plainPassword, const std::string& storedHash);
}