// Draws what our additions bring: sprites, fonts made of them, and tiles.
//
//   test_draw_additions REFERENCE OLD NEW    as for test_data_additions, where tests/data_compare.py makes the two packs
//
// The original with OLD has to draw the same pixels as the game file that was changed on a PC. NEW replaces tiles.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "core/archive.h"
#include "data/additions.h"
#include "draw/drawing.h"
#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

constexpr int kSide = 256, kWhite = 0xffffff;
constexpr int kColumns = kSide / 8;  // of tiles

using Picture = std::vector<uint8_t>;

// One game with everything that draws it. Only one at a time: Graphics remembers what it has set in OpenGL.
class Player {
public:
    Player(const std::string& path, const std::string& pack, bool together) {
        std::string error;
        good = load_game(path, game, error) && (pack.empty() || add_additions(read_file(pack), game, error)) &&
               drawing.start(game, test::find, error, together);
        if (!good) printf("%s\n", error.c_str());
    }
    ~Player() { drawing.stop(); }
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    void begin() {
        surface_ = drawing.graphics.add_surface(kSide, kSide);
        drawing.graphics.set_target(surface_);
        drawing.graphics.clear(0xff604020);
        drawing.graphics.submit();
        test::forget_calls();
    }
    Picture end() {
        drawing.graphics.submit();
        calls = test::calls["DrawElements"];
        drawing.graphics.reset_target();
        Picture pixels(kSide * kSide * 4);
        drawing.graphics.read(surface_, {0, 0, kSide, kSide}, pixels.data());
        drawing.graphics.remove_texture(surface_);
        return pixels;
    }

    Game game;
    Drawing drawing;
    bool good = false;
    int calls = 0;  // of the last picture

private:
    int surface_ = 0;
};

// --- Sprites and fonts --------------------------------------------------------------------------------------------------------------

// Never exactly between two pixels of a texture, because chance decides there. So nothing is stretched to an even part of its size.
Picture draw_sprite(Player& player, int number, int picture) {
    Drawing& drawing = player.drawing;
    const Drawing::Sprite& sprite = *drawing.find_sprite(number);
    player.begin();
    drawing.sprite(number, picture, 40, 40);
    drawing.sprite_ext(number, picture, 128, 40, 3, -1, 0, 0x80ff40, 0.7);
    drawing.sprite_ext(number, picture, 60, 128, -1.3, 1.7, 33, kWhite, 1);
    drawing.sprite_part(number, picture, 3, 2, 9, 7, 128, 128);
    drawing.sprite_stretched(number, picture, 100, 150, 3 * sprite.width, 5 * sprite.height);
    // As the game shows its buttons in a corner of the screen: the visible part ends just behind the middle of a pixel of the screen.
    // If the picture ended there as well, this row and column would be missing.
    drawing.sprite_stretched(number, picture, 9.8345, 9.8345, 14 * 8 / 3.0, 14 * 8 / 3.0);
    return player.end();
}

// A picture as a character: of a font where each has a width of its own, and of one where all are as wide as the sprite.
Picture draw_character(Player& player, int sprite, int picture, float& width) {
    Drawing& drawing = player.drawing;
    const std::string text(1, static_cast<char>('!' + picture));
    player.begin();
    drawing.set_font(drawing.add_sprite_font(sprite, '!', false, 1));
    drawing.text(3, 128, text);
    drawing.set_font(drawing.add_sprite_font(sprite, '!', true, 1));
    drawing.text(3, 3, text);
    width = drawing.text_width(text);
    drawing.set_font(-1);
    return player.end();
}

// The same without a font, if one knows what can be seen of the picture.
Picture draw_part(Player& player, int sprite, int picture, const Rectangle& seen) {
    const float width = seen.right - seen.left, height = seen.bottom - seen.top;
    player.begin();
    player.drawing.sprite_part(sprite, picture, seen.left, seen.top, width, height, 3 + seen.left, 128 + seen.top);
    player.drawing.sprite_part(sprite, picture, seen.left, seen.top, width, height, 3, 3 + seen.top);
    return player.end();
}

struct Drawn {
    int sprite, number;
    Rectangle seen;  // what is not empty at the edges
    Picture picture, character;
};

size_t different_pixels(const Picture& one, const Picture& other) {
    size_t count = 0;
    for (size_t at = 0; at < one.size(); at += 4) count += memcmp(one.data() + at, other.data() + at, 4) != 0;
    return count;
}

// A font may have a picture of a space. It is never drawn, for the two spaces at which no line ends either.
void look_at_spaces(Player& player, int sprite, Failures& failures) {
    player.begin();
    const Picture nothing = player.end();
    const int font = player.drawing.add_sprite_font(sprite, "x ", true, 1), all_spaces = player.drawing.add_sprite_font(sprite, " ", true, 1);
    const auto draw = [&](int with, const char* text) {
        player.begin();
        player.drawing.set_font(with);
        player.drawing.text(40, 40, text);
        player.drawing.set_font(-1);
        return player.end();
    };
    failures.check(draw(font, "x") != nothing, "a letter is not drawn");
    for (const char* space : {" ", "\u00a0", "\u202f"}) failures.check(draw(all_spaces, space) == nothing, "a space is drawn");
    failures.check(draw(font, "x\u00adx") == draw(font, "xx"), "one sees where a word may break");
}

void compare(const std::string& reference, const std::string& pack, bool together, Failures& failures) {
    std::vector<Drawn> all;  // the pictures of all sprites that have one from the pack: those lie on pages behind the ones of the original
    int sprites = 0, narrow = 0;
    {
        Player player(reference + "/original/game.droid", pack, together);
        Game original;
        std::string error;
        if (!failures.check(player.good && load_game(reference + "/original/game.droid", original, error), "a game cannot be read")) return;
        for (size_t i = 0; i < player.game.sprites.size(); i++) {
            const std::vector<int>& pictures = player.game.sprites[i].pictures;
            const bool added = std::any_of(pictures.begin(), pictures.end(), [&](int item) {
                return static_cast<size_t>(player.game.texture_items[static_cast<size_t>(item)].page) >= original.textures.size();
            });
            const int number = static_cast<int>(i);
            for (int one = 0; added && one < static_cast<int>(pictures.size()); one++) {
                const Drawing::Picture& from = player.drawing.find_sprite(number)->pictures[static_cast<size_t>(one)];
                const Rectangle seen{from.left + from.empty.left, from.top + from.empty.top, from.left + from.width - from.empty.right,
                                     from.top + from.height - from.empty.bottom};
                float width = 0;
                all.push_back({number, one, seen, draw_sprite(player, number, one), draw_character(player, number, one, width)});
                failures.check(width == seen.right - seen.left + 1, "width of a character");
                narrow += width < static_cast<float>(player.game.sprites[i].width + 1);
            }
            sprites += added;
        }
        if (!all.empty()) look_at_spaces(player, all.front().sprite, failures);
    }
    Player player(reference + "/game/game.droid", "", together);
    if (!failures.check(player.good, "a game cannot be read")) return;
    for (const Drawn& one : all) {
        const std::string name = std::string(player.game.sprites[static_cast<size_t>(one.sprite)].name) + " " + std::to_string(one.number);
        // A turned picture may meet the border between two pixels by chance.
        failures.check(different_pixels(one.picture, draw_sprite(player, one.sprite, one.number)) <= 1, name);
        failures.check(one.character == draw_part(player, one.sprite, one.number, one.seen), name + " as a character");
    }
    failures.check(sprites > 20 && narrow > 20, "too little was compared");
    printf("%d sprites with %zu pictures, also as characters (%d are narrower than their sprite), %s\n", sprites, all.size(), narrow,
           together ? "one texture" : "pages apart");
}

// --- Tiles --------------------------------------------------------------------------------------------------------------------------

std::vector<uint32_t> tiles_of_picture(uint32_t number, uint32_t count) {
    std::vector<uint32_t> tiles(kColumns * kColumns);
    const uint32_t first = number * kColumns * kColumns;
    for (uint32_t i = 0; i < tiles.size() && first + i < count * 8; i++) tiles[i] = (first + i) / 8 | (first + i) % 8 << 28;
    return tiles;
}

// Every tile turned in all ways.
std::vector<Picture> draw_tiles(Player& player, uint32_t count, Failures& failures) {
    std::vector<Picture> pictures;
    for (uint32_t number = 0; number * kColumns * kColumns < count * 8; number++) {
        TileMap map(player.drawing.graphics, *player.drawing.find_tile_set(0), kColumns, kColumns, tiles_of_picture(number, count));
        player.begin();
        player.drawing.graphics.set_blending(false);
        map.draw(0, 0, 0);
        pictures.push_back(player.end());
        player.drawing.graphics.set_blending(true);
        failures.check(player.calls == 1, "a map takes " + std::to_string(player.calls) + " calls");
    }
    return pictures;
}

// Whether a tile shows the piece of this number in a file where they lie in rows from left to right.
bool shows(const Picture& picture, size_t place, uint32_t tile, const Pixels& file, size_t piece) {
    const size_t wide = static_cast<size_t>(file.width), left = place % kColumns * 8, top = place / kColumns * 8;
    for (size_t y = 0; y < 8; y++) {
        for (size_t x = 0; x < 8; x++) {
            size_t from_x = tile & kTileTurned ? y : x, from_y = tile & kTileTurned ? 7 - x : y;
            if (tile & kTileMirrored) from_x = 7 - from_x;
            if (tile & kTileFlipped) from_y = 7 - from_y;
            const uint8_t* now = picture.data() + ((top + y) * kSide + left + x) * 4;
            const uint8_t* wanted = file.rgba.data() + ((piece / (wide / 8) * 8 + from_y) * wide + piece % (wide / 8) * 8 + from_x) * 4;
            if (now[3] != wanted[3] || (wanted[3] != 0 && memcmp(now, wanted, 3) != 0)) return false;
        }
    }
    return true;
}

bool same_tile(const Picture& one, const Picture& other, size_t place) {
    bool same = true;
    for (size_t y = 0, at = (place / kColumns * 8 * kSide + place % kColumns * 8) * 4; y < 8; y++, at += kSide * 4) {
        same = same && memcmp(one.data() + at, other.data() + at, 8 * 4) == 0;
    }
    return same;
}

// The replaced tiles are those of the file, and nothing else changes.
void tiles(const std::string& reference, const std::string& pack, Failures& failures) {
    const std::vector<uint32_t> replaced = {321, 322, 477, 478};  // as additions.txt says
    Archive archive;
    Pixels file;
    std::vector<uint8_t> contents;
    std::string error;
    const std::vector<uint8_t> bytes = read_file(pack);
    archive.open(bytes.size(), [&](uint64_t at, uint8_t* to, size_t count) { return memcpy(to, bytes.data() + at, count) != nullptr; }, error);
    const ArchiveEntry* entry = archive.find("pictures/Tileset_Pot_Xmas.png");
    if (!failures.check(entry && archive.read(*entry, contents, error) && read_png(view(contents), file), "the picture with the tiles")) return;

    std::vector<Picture> before, after;
    size_t old_sprites = 0;
    uint32_t count = 0;
    {
        Player player(reference + "/original/game.droid", "", true);
        if (!failures.check(player.good, "the original cannot be read")) return;
        old_sprites = player.game.sprites.size();
        count = static_cast<uint32_t>(player.game.tilesets[0].tiles);
        before = draw_tiles(player, count, failures);
    }
    Player player(reference + "/original/game.droid", pack, true);
    if (!failures.check(player.good, "the original with the pack cannot be read")) return;
    after = draw_tiles(player, count, failures);
    int changed = 0;
    for (size_t i = 0; i < before.size(); i++) {
        const std::vector<uint32_t> shown = tiles_of_picture(static_cast<uint32_t>(i), count);
        for (size_t place = 0; place < shown.size(); place++) {
            const uint32_t number = shown[place] & kTileNumber;
            const auto found = std::find(replaced.begin(), replaced.end(), number);
            const bool same = same_tile(before[i], after[i], place);
            changed += !same;
            failures.check(found == replaced.end() ? same : shows(after[i], place, shown[place], file, static_cast<size_t>(found - replaced.begin())),
                           "tile " + std::to_string(number));
        }
    }
    failures.check(changed == 8 * static_cast<int>(replaced.size()), std::to_string(changed) + " tiles changed");
    printf("%u tiles, each turned in 8 ways, %d changed\n", count, changed);

    // Every new sprite and an old one in turn: they should lie on one texture.
    player.begin();
    for (size_t i = old_sprites; i < player.game.sprites.size(); i++) {
        player.drawing.sprite(static_cast<int>(i), 0, 100, 100);
        player.drawing.sprite(static_cast<int>(i - old_sprites), 0, 100, 100);
    }
    player.end();
    failures.check(player.calls == 1, "new and old sprites in turn take " + std::to_string(player.calls) + " calls");
    printf("%zu new sprites, each before an old one: %d calls\n", player.game.sprites.size() - old_sprites, player.calls);
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 4) return printf("test_draw_additions REFERENCE OLD NEW\n"), 0;
    if (!test::open_context(64, 64)) return 1;
    Failures failures;
    compare(arguments[1], arguments[2], false, failures);
    compare(arguments[1], arguments[2], true, failures);
    tiles(arguments[1], arguments[3], failures);
    test::close_context();
    printf("%s, %d wrong\n", failures.count ? "FAILED" : "good", failures.count);
    return failures.count ? 1 : 0;
}
