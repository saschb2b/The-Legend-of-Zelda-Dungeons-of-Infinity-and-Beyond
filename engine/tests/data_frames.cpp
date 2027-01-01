// A pack can put the player's own frames in a different order, even after changing their source sprite.
#include "data/additions.h"

#include "core/png.h"
#include "tests/archives.h"

using namespace beyond;

namespace {

bool load(const std::string& list, Game& game, std::string& error) {
    game.texture_items.resize(3);
    for (auto& item : game.texture_items) {
        item.bound_width = 4;
        item.bound_height = 3;
    }
    game.sprites.resize(2);
    for (auto& sprite : game.sprites) {
        sprite.width = 4;
        sprite.height = 3;
    }
    game.sprites[0].name = "first";
    game.sprites[0].pictures = {0, 1};
    game.sprites[1].name = "second";
    game.sprites[1].pictures = {2};
    const Pixels picture{4, 3, std::vector<uint8_t>(4 * 3 * 4, 255)};
    return add_additions(make_archive({{"additions.txt", bytes_of(list)}, {"a.png", write_png(picture)}}), game, error);
}

}  // namespace

int main() {
    Failures failures;
    Game game;
    std::string error;
    const std::string list =
        "sprite first\n  original first 1\n"
        "sprite second\n  picture 0 a.png\n  original first 0 1 0\n  original second 0\n"
        "sprite third\n  size 4 3\n  box 0 0 3 2\n  origin 1 2\n  original second 0\n";
    const bool loaded = load(list, game, error);
    if (failures.check(loaded, error)) {
        failures.check(game.sprites[0].pictures == std::vector<int32_t>{1}, "shorter animation");
        failures.check(game.sprites[1].pictures == std::vector<int32_t>{3, 0, 1, 0, 2}, "mixed animation in order");
        failures.check(game.sprites[2].pictures == std::vector<int32_t>{2}, "new sprite reads the unchanged source");
        failures.check(game.texture_items.size() == 4, "only the PNG needs another rectangle");
    }
    for (const char* setting : {"original", "original first", "original missing 0", "original first -1", "original first 2",
                                "original first 0.5", "original first 0\n  apart", "size 4 4\n  original first 1",
                                "original first 0\n  pictures 1 a.png"}) {
        Game bad;
        error.clear();
        const bool ok = load(std::string("sprite first\n  ") + setting + "\n", bad, error);
        failures.check(!ok && error.rfind("additions.txt:", 0) == 0, setting);
    }
    return failures.count ? 1 : 0;
}
