#include "eventsManager.hpp"

#include <mutex>
#include <vector>
#include <utility>

namespace dnd::eventsManager {

    namespace {
        struct listenerEntry{
            uint64_t id;
            std::function<void(const gameEvent&)> callback;
        };

        std::mutex g_eventsMutex;
        uint64_t g_nextListenerId = 1;
        std::unordered_map<eventType, std::vector<listenerEntry>> g_listeners;
    }

    uint64_t subscribe(eventType type, std::function<void(const gameEvent&)> listener){
        if (!listener) {
            return 0;
        }

        std::lock_guard<std::mutex> lock(g_eventsMutex);
        const uint64_t id = g_nextListenerId++;
        g_listeners[type].push_back(listenerEntry{id, std::move(listener)});
        return id;
    }

    void unsubscribe(eventType type, uint64_t id){
        std::lock_guard<std::mutex> lock(g_eventsMutex);
        auto it = g_listeners.find(type);
        if (it == g_listeners.end()){
            return;
        }

        auto& vec = it->second;
        for (auto vecIt = vec.begin(); vecIt != vec.end(); ++vecIt){
            if (vecIt->id == id){
                vec.erase(vecIt);
                break;
            }
        } 
    }

    void dispatch(const gameEvent& event){
        std::vector<std::function<void(const gameEvent&)>> snapshot;
        {
            std::lock_guard<std::mutex> lock(g_eventsMutex);
            auto it = g_listeners.find(event.type);
            if (it == g_listeners.end()){
                return;
            }

            snapshot.reserve(it->second.size());
            for (const auto& entry : it->second){
                snapshot.push_back(entry.callback);
            }
        }

        for (const auto& cb : snapshot){
            if (cb){
                cb(event);
            }
        }
    }

    void clearListeners(){
        std::lock_guard<std::mutex> lock(g_eventsMutex);
        g_listeners.clear();
    }
}