#include "library/assets.h"

#include <vector>

namespace beyond {

Assets::Assets(const Game& game) {
    const auto add = [&](const auto& list, Thing thing) {
        for (size_t i = 0; i < list.size(); i++) by_name_.emplace(list[i].name, Reference{static_cast<int32_t>(i), thing});
    };
    add(game.objects, Thing::kObject);
    add(game.sprites, Thing::kSprite);
    add(game.sounds, Thing::kSound);
    add(game.rooms, Thing::kRoom);
    add(game.paths, Thing::kPath);
    add(game.fonts, Thing::kFont);
    add(game.shaders, Thing::kShader);
    add(game.sequences, Thing::kSequence);
    add(game.tilesets, Thing::kTileset);
}

}  // namespace beyond
