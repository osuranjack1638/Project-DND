#include "auth/sessionManager.hpp"
#include "http/httpUtils.hpp"

#include <openssl/rand.h>
#include <iomanip>
#include <cstdint>
#include <vector>
#include <sstream>

namespace dnd::auth::sessionManager {

    namespace {
        bool startsWith(const std::string& str, const std::string& prefix) {
            return str.size() >= prefix.size() && str.compare(0, prefix.size(), prefix) == 0;
        }
    }

    std::mutex g_sessionMutex;
    std::unordered_map<std::string, playerSession> g_sessions;

    std::string generateSessionToken() {
        constexpr int kTokenBytes = 32;
        std::vector<uint8_t> buf(kTokenBytes);

        if (RAND_bytes(buf.data(), kTokenBytes) != 1) {
            return {};
        }

        std::ostringstream oss;
        oss << std::hex << std::setfill('0');
        for (uint8_t byte : buf) {
            oss << std::setw(2) << static_cast<unsigned int>(byte);
        }
        return oss.str();
    }

    bool isPlayerSessionValid(const dnd::http::ParsedRequest& req, playerSession& outSession) {
        auto it = req.headers.find("authorization");
        if (it == req.headers.end()) {
            return false;
        }

        const std::string prefix = "Bearer ";
        if (!startsWith(it->second, prefix)) {
            return false;
        }

        const std::string token = it->second.substr(prefix.size());
        if (token.empty()) {
            return false;
        }

        const auto now = std::chrono::steady_clock::now();
        std::lock_guard<std::mutex> lock(g_sessionMutex);
        auto sessIt = g_sessions.find(token);
        if (sessIt == g_sessions.end()) {
            return false;
        }

        if (now >= sessIt->second.expiresAt) {
            g_sessions.erase(sessIt);
            return false;
        }
        outSession = sessIt->second;
        return true;
    }

    void createSession(const std::string& username, const std::string& dbId, const std::string& dbUser, const std::string& token){
        {
            std::lock_guard<std::mutex> lock(dnd::auth::sessionManager::g_sessionMutex);
            dnd::auth::sessionManager::g_sessions[token] = dnd::auth::sessionManager::playerSession{
                dbId,
                dbUser.empty() ? username : dbUser,
                std::chrono::steady_clock::now() + std::chrono::hours(24)
            };
        }
    }
}