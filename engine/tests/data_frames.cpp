// A pack can put the player's own frames in a different order, even after changing their source sprite.
#include "data/additions.h"

#include <utility>

#include "core/png.h"
#include "tests/archives.h"

using namespace beyond;

namespace {

bool load(const std::string& list, Game& game, std::string& error) {
    Pixels sheet{3, 1, {10, 0, 0, 255, 20, 0, 0, 255, 30, 0, 0, 255}};
    game.textures.emplace_back();
    game.textures[0].width = 3;
    game.textures[0].height = 1;
    game.textures[0].patches.push_back({0, 0, std::move(sheet)});
    game.texture_items.resize(3);
    int x = 0;
    for (auto& item : game.texture_items) {
        item.source_x = x++;
        item.source_width = item.target_width = 1;
        item.source_height = item.target_height = 1;
        item.target_x = 2;
        item.target_y = 1;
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

// The menu shader samples beyond the edge. The empty pixels must be on the new page, too.
std::vector<int> frames(const Game& game, size_t sprite) {
    std::vector<int> colours;
    for (const int number : game.sprites[sprite].pictures) {
        const auto& item = game.texture_items[static_cast<size_t>(number)];
        Pixels pixels;
        if (!read_page(game.textures[static_cast<size_t>(item.page)], pixels) || pixels.width != 4 || pixels.height != 3) return {};
        const int colour = pixels.rgba[4 * (4 + 2)];
        if (colour != 255 && (pixels.rgba[3] || pixels.rgba.back() || item.empty_left != 2 || item.empty_top != 1 || item.empty_right != 1 ||
                              item.empty_bottom != 1)) return {};
        colours.push_back(colour);
    }
    return colours;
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
        failures.check(frames(game, 0) == std::vector<int>{20}, "shorter animation with its margins");
        failures.check(frames(game, 1) == std::vector<int>{255, 10, 20, 10, 30}, "mixed animation in order");
        failures.check(frames(game, 2) == std::vector<int>{30}, "new sprite reads the unchanged source");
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
