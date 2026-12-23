// The game's assets by their name, as asset_get_index looks for them. Scripts are found with Scripts::find_function.
#pragma once

#include <string_view>
#include <unordered_map>

#include "data/game.h"
#include "script/value.h"

namespace beyond {

class Assets {
public:
    // The names lie in the game, which has to stay.
    explicit Assets(const Game& game);

    // nullptr if there is none.
    const Reference* find(std::string_view name) const {
        const auto found = by_name_.find(name);
        return found != by_name_.end() ? &found->second : nullptr;
    }

private:
    std::unordered_map<std::string_view, Reference> by_name_;
};

}  // namespace beyond
