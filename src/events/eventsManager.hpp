#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>

namespace dnd::eventsManager {

    enum class eventType{
        PlayerLoggedIn
    };

    struct gameEvent {
        eventType type;
        std::string playerId;
        std::unordered_map<std::string, std::string> data;
    };

    uint64_t subscribe(eventType type, std::function<void(const gameEvent&)> listener);
    void unsubscribe(eventType type, uint64_t id);
    void dispatch(const gameEvent& event);
    void clearListeners();
}