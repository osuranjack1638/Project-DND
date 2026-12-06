#pragma once

#include "http/httpUtils.hpp"

#include <string>
#include <chrono>
#include <mutex>
#include <unordered_map>

namespace dnd::auth::sessionManager {

    struct playerSession {
        std::string playerId;
        std::string username;
        std::chrono::steady_clock::time_point expiresAt;
    };

    std::mutex g_sessionMutex;
    std::unordered_map<std::string, playerSession> g_sessions;

    std::string generateSessionToken();
    bool isPlayerSessionValid(const dnd::http::ParsedRequest& req, playerSession& outSession);
    void createSession(const std::string username, const std::string dbId, const std::string dbUser, const std::string token);
}