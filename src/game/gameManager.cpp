#include "game/gameManager.hpp"
#include "json/jsonParser.hpp"
#include "supabase/supabaseClient.hpp"

#include <string>

namespace dnd::game {

    long long getTurn() {
        const std::string query = "/rest/v1/game?select=turn";
        const auto supa = dnd::supabase::request("GET", query);

        if (supa.statusCode == 0 || !supa.ok || supa.body.empty()) {
            return -1;
        }

        long long turn = 0;
        if (!dnd::json::extractJsonIntField(supa.body, "turn", turn)) {
            return -1;
        }

        return turn;
    }

}