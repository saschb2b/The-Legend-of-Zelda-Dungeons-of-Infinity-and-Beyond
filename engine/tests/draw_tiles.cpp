// Draws tile maps and compares them with pictures that this test puts together itself, pixel by pixel from the page with the tiles.
//
//   test_draw_tiles REFERENCE
//
// REFERENCE is the folder that docs/TESTS.md describes.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "data/game.h"
#include "draw/drawing.h"
#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

constexpr int kWidth = 192, kHeight = 128, kWhite = 0xffffff;

struct Tester {
    const Game& game;
    Drawing drawing;
    Failures failures;
    TestDice dice;
    Pixels page;

    uint32_t random_tile() {
        const Game::Tileset& set = game.tilesets[0];
        if (dice.below(4) == 0) return 0;
        uint32_t tile = 1 + static_cast<uint32_t>(dice.below(static_cast<size_t>(set.tiles) - 1));
        if (dice.below(3) == 0) {  // one that moves
            const std::vector<bool>& moving = drawing.find_tile_set(0)->moving;
            while (!moving[tile]) tile = 1 + tile % (static_cast<uint32_t>(set.tiles) - 1);
        }
        return tile | static_cast<uint32_t>(dice.below(8)) << 28;
    }

    // What one pixel of the map shows, as GameMaker's rules say it.
    const uint8_t* pixel(const TileMap& map, int x, int y, int64_t time) const {
        const Game::Tileset& set = game.tilesets[0];
        const int tile = map.get(x / 8, y / 8);
        if (x < 0 || y < 0 || tile <= 0 || (tile & 0x7ffff) == 0) return nullptr;
        int inside_x = x % 8, inside_y = y % 8;
        if (tile >> 30 & 1) {  // turned clockwise: what was at the left is at the top now
            const int turned = inside_x;
            inside_x = inside_y;
            inside_y = 7 - turned;
        }
        if (tile >> 28 & 1) inside_x = 7 - inside_x;
        if (tile >> 29 & 1) inside_y = 7 - inside_y;
        const int64_t frame = time / set.frame_length_us % set.frames;
        const int picture = static_cast<int>(set.tile_ids[static_cast<size_t>((tile & 0x7ffff) * set.frames + frame)]);
        const Game::TextureItem& item = game.texture_items[static_cast<size_t>(set.picture)];
        const int from_x = picture % set.columns * 12 + 2 + inside_x - item.target_x + item.source_x;
        const int from_y = picture / set.columns * 12 + 2 + inside_y - item.target_y + item.source_y;
        return page.rgba.data() + static_cast<size_t>(from_y * page.width + from_x) * 4;
    }

    void compare(TileMap& map, int view_x, int view_y, int size, int64_t time, const std::string& what) { compare(map, {}, map, view_x, view_y, size, time, what); }
    // A choice of its tiles looks like another map.
    void compare(TileMap& map, const TileChoice& choice, const TileMap& wanted_map, int view_x, int view_y, int size, int64_t time, const std::string& what) {
        Graphics& graphics = drawing.graphics;
        const int surface = graphics.add_surface(kWidth, kHeight);
        graphics.set_target(surface);
        graphics.set_view(static_cast<float>(view_x), static_cast<float>(view_y), static_cast<float>(kWidth) / static_cast<float>(size),
                          static_cast<float>(kHeight) / static_cast<float>(size), {0, 0, kWidth, kHeight});
        graphics.set_blending(false);
        map.draw(0, 0, time, choice);
        graphics.set_blending(true);
        graphics.reset_target();
        std::vector<uint8_t> ours(static_cast<size_t>(kWidth * kHeight) * 4);
        graphics.read(surface, {0, 0, kWidth, kHeight}, ours.data());
        graphics.remove_texture(surface);
        int wrong = 0;
        for (int i = 0; i < kWidth * kHeight; i++) {
            const uint8_t* wanted = pixel(wanted_map, view_x + i % kWidth / size, view_y + i / kWidth / size, time);
            for (size_t channel = 0; channel < 4; channel++) {
                if (std::abs(ours[static_cast<size_t>(i) * 4 + channel] - (wanted ? wanted[channel] : 0)) > 1) { wrong++; break; }
            }
        }
        failures.check(wrong == 0, what + ": " + std::to_string(wrong) + " pixels");
    }

    void pictures();
    void choices();
    void sending();
    void large();
    void background();
    void beside();
    void filter();
};

void Tester::pictures() {
    std::vector<uint32_t> tiles(100 * 80);
    for (uint32_t& tile : tiles) tile = random_tile();
    TileMap map(drawing.graphics, *drawing.find_tile_set(0), 100, 80, tiles);
    int x = 40, y = 300;
    int64_t time = 0;
    for (int step = 0; step < 150; step++) {
        const std::string name = "step " + std::to_string(step);
        compare(map, x, y, 1 + step % 3, time, name);
        if (step % 5 == 0) compare(map, 700, 20, 2, time, name + ", second view");
        x += static_cast<int>(dice.below(41)) - 20 + (x < 0) * 200 - (x > 800) * 700;
        y += static_cast<int>(dice.below(41)) - 20 + (y < -50) * 200 - (y > 600) * 500;
        time += static_cast<int64_t>(dice.below(100000));
        for (size_t i = dice.below(4); i > 0; i--) {
            map.put((x + static_cast<int>(dice.below(300))) / 8, (y + static_cast<int>(dice.below(200))) / 8, random_tile());
        }
    }
    compare(map, -5000, 0, 1, time, "beside the map");
    map.fill(5 | kTileTurned);
    compare(map, 100, 100, 1, time, "one tile everywhere");
    map.fill(0);
    compare(map, 100, 100, 1, time, "empty");
    failures.check(map.get(-1, 0) == -1 && map.get(100, 0) == -1 && map.get(0, 80) == -1 && map.get(99, 79) == 0, "get");
}

// Shows only the tiles of some columns, and another one between them.
struct Stripes {
    uint32_t between = 0;
    int first = 0;

    static uint32_t choose(const void* self, int column, int, uint32_t tile) {
        const Stripes& own = *static_cast<const Stripes*>(self);
        return (column + own.first) % 3 ? tile : own.between;
    }
    TileChoice choice() const { return {this, choose, static_cast<uint32_t>(first)}; }
};

// The HD-2D view shows parts of a map one after the other. Each of them keeps what it has sent.
void Tester::choices() {
    constexpr int kColumns = 60, kRows = 40, kParts = 6;
    std::vector<uint32_t> tiles(kColumns * kRows);
    for (uint32_t& tile : tiles) tile = random_tile() & ~(1u << 31);
    TileMap map(drawing.graphics, *drawing.find_tile_set(0), kColumns, kRows, tiles);
    Stripes stripes[kParts];
    for (int part = 0; part < kParts; part++) stripes[part].between = part % 2 ? 5 | kTileTurned : 0;
    int64_t time = 0;
    for (int step = 0; step < 24; step++) {
        for (Stripes& part : stripes) {
            part.first = step / 8;  // a new version of the same choice
            std::vector<uint32_t> chosen(tiles.size());
            for (int i = 0; i < kColumns * kRows; i++) {
                const size_t at = static_cast<size_t>(i);
                chosen[at] = Stripes::choose(&part, i % kColumns, i / kColumns, static_cast<uint32_t>(map.get(i % kColumns, i / kColumns)));
            }
            const TileMap wanted(drawing.graphics, *drawing.find_tile_set(0), kColumns, kRows, chosen);
            compare(map, part.choice(), wanted, 20 + step, 30, 1 + step % 2, time, "a part of a map in step " + std::to_string(step));
        }
        map.put(8 + step, 6, random_tile() & ~(1u << 31));
        time += 40000;
    }

    map.fill(200);  // one that does not move
    Graphics& graphics = drawing.graphics;
    const int surface = graphics.add_surface(kWidth, kHeight);
    graphics.set_target(surface);
    for (int step = 0; step < 20; step++) {
        if (step == 2) test::forget_calls();
        graphics.set_view(20 + static_cast<float>(step), 30, kWidth, kHeight, {0, 0, kWidth, kHeight});
        for (const Stripes& part : stripes) map.draw(0, 0, 0, part.choice());
        graphics.submit();
    }
    failures.check(test::calls["BufferData"] == 0, "six parts of a map send " + std::to_string(test::calls["BufferData"]) + " buffers");

    Stripes more[20];  // five parts for each of four who play
    for (int step = 0; step < 20; step++) {
        if (step == 2) test::forget_calls();
        for (int part = 0; part < 20; part++) {
            graphics.set_view(20 + static_cast<float>(step + part / 5 * 40), 30, kWidth, kHeight, {0, 0, kWidth, kHeight});
            map.draw(0, 0, 0, more[part].choice());
        }
        graphics.submit();
    }
    failures.check(test::calls["BufferData"] == 0, "twenty parts of a map send " + std::to_string(test::calls["BufferData"]) + " buffers");
    const size_t blocks = graphics.count_blocks();
    for (int version = 1; version <= 10; version++) {
        for (int part = 0; part < 20; part++) {
            more[part].first = version;
            graphics.set_view(20 + static_cast<float>(part / 5 * 40), 30, kWidth, kHeight, {0, 0, kWidth, kHeight});
            map.draw(0, 0, 0, more[part].choice());
        }
        graphics.submit();
    }
    failures.check(graphics.count_blocks() == blocks, "new versions reuse old blocks (" + std::to_string(graphics.count_blocks()) + " after " + std::to_string(blocks) + ")");
    graphics.reset_target();
    graphics.remove_texture(surface);
}

// Two views that stay near their places need no new vertices, and one call each.
void Tester::sending() {
    std::vector<uint32_t> tiles(256 * 256);
    for (uint32_t& tile : tiles) tile = 200;
    failures.check(!drawing.find_tile_set(0)->moving[200], "tile 200 should not move");
    TileMap map(drawing.graphics, *drawing.find_tile_set(0), 256, 256, tiles);
    Graphics& graphics = drawing.graphics;
    const int surface = graphics.add_surface(kWidth, kHeight);
    graphics.set_target(surface);
    for (int step = 0; step < 60; step++) {
        if (step == 2) test::forget_calls();
        graphics.set_view(300 + static_cast<float>(step), 400, 96, 64, {0, 0, 96, 64});
        map.draw(0, 0, step * 16667);
        graphics.set_view(1000, 900 + static_cast<float>(step) / 2, 96, 64, {96, 0, 96, 64});
        map.draw(0, 0, step * 16667);
        graphics.submit();
    }
    failures.check(test::calls["BufferData"] == 0 && test::calls["DrawElements"] == 2 * 58, "a view that moves a little sends " +
                   std::to_string(test::calls["BufferData"]) + " buffers and draws " + std::to_string(test::calls["DrawElements"]) + " times");
    graphics.reset_target();
    graphics.remove_texture(surface);
}

// More tiles at once than one call can draw.
void Tester::large() {
    std::vector<uint32_t> tiles(400 * 300);
    for (uint32_t& tile : tiles) tile = random_tile();
    TileMap map(drawing.graphics, *drawing.find_tile_set(0), 400, 300, tiles);
    Graphics& graphics = drawing.graphics;
    const int surface = graphics.add_surface(3200, 2400);
    graphics.set_target(surface);
    graphics.set_blending(false);
    map.draw(0, 0, 0);
    graphics.set_blending(true);
    graphics.reset_target();
    std::vector<uint8_t> ours(3200 * 2400 * 4);
    graphics.read(surface, {0, 0, 3200, 2400}, ours.data());
    graphics.remove_texture(surface);
    int wrong = 0;
    for (int i = 0; i < 3200 * 2400; i++) {
        const uint8_t* wanted = pixel(map, i % 3200, i / 3200, 0);
        wrong += std::abs(ours[static_cast<size_t>(i) * 4 + 1] - (wanted ? wanted[1] : 0)) > 1;
    }
    failures.check(wrong == 0, "120000 tiles: " + std::to_string(wrong) + " pixels");
}

// A sprite over the whole view, as the menu has it behind everything.
void Tester::background() {
    int sprite = 0;
    while (game.sprites[static_cast<size_t>(sprite)].name != "sMenuBG") sprite++;
    Graphics& graphics = drawing.graphics;
    std::vector<uint8_t> pictures[2];
    for (const bool tiled : {false, true}) {
        const int surface = graphics.add_surface(kWidth, kHeight);
        graphics.set_target(surface);
        for (int view = 0; view < 4; view++) {
            const int half_width = kWidth / 2, half_height = kHeight / 2;
            graphics.set_view(-20, 50, 48, 32, {view % 2 * half_width, view / 2 * half_height, half_width, half_height});
            const bool across = view % 2 == 1, down = view / 2 == 1;
            if (tiled) drawing.sprite_tiled(sprite, 0, -5, 59, across, down, kWhite, 1);
            for (int i = 0; i < 81 && !tiled; i++) {
                const int column = i % 9 - 4, row = i / 9 - 4;
                if ((across || column == 0) && (down || row == 0)) drawing.sprite(sprite, 0, -5 + column * 16, 59 + row * 16);
            }
        }
        graphics.reset_target();
        pictures[tiled].resize(static_cast<size_t>(kWidth * kHeight) * 4);
        graphics.read(surface, {0, 0, kWidth, kHeight}, pictures[tiled].data());
        graphics.remove_texture(surface);
    }
    failures.check(pictures[0] == pictures[1], "a background of a repeated sprite");
}

// Nothing is sent of what lies past an edge of the view, unless it is kept for another view.
void Tester::beside() {
    int sprite = 0;
    while (game.sprites[static_cast<size_t>(sprite)].name != "sMenuBG") sprite++;
    Graphics& graphics = drawing.graphics;
    TileMap map(graphics, *drawing.find_tile_set(0), 12, 8, std::vector<uint32_t>(12 * 8, 200));
    const int surface = graphics.add_surface(kWidth, kHeight);
    graphics.set_target(surface);
    const auto count_sent = [&](float x, float y) {
        test::forget_calls();
        graphics.set_view(x, y, 96, 64, {0, 0, 96, 64});
        map.draw(0, 0, 0);
        drawing.sprite(sprite, 0, 0, 0);
        graphics.submit();
        return test::calls["DrawElements"];
    };
    failures.check(count_sent(0, 0) == 2 && count_sent(-95, -63) == 2, "a map and a sprite are sent where one pixel of them can be seen");
    failures.check(count_sent(-96, 0) + count_sent(96, 0) + count_sent(0, -64) + count_sent(0, 64) == 0, "and not where the view only touches them");
    graphics.set_view(-96, 0, 96, 64, {0, 0, 96, 64});
    graphics.begin_recording();
    drawing.sprite(sprite, 0, 0, 0);
    const Graphics::Recording kept = graphics.end_recording();
    graphics.set_view(0, 0, 96, 64, {0, 0, 96, 64});
    graphics.draw_recording(kept, {});
    graphics.release_recordings();
    test::forget_calls();
    graphics.submit();
    failures.check(test::calls["DrawElements"] == 1, "what is kept for later is whole");
    graphics.reset_target();
    graphics.remove_texture(surface);
}

// The HD-2D view leaves out sprites that it shows itself.
void Tester::filter() {
    int sprite = 0;
    while (game.sprites[static_cast<size_t>(sprite)].name != "sMenuBG") sprite++;
    Graphics& graphics = drawing.graphics;
    struct Asked {
        int sprite = -1, count = 0;
        double x = 0, y = 0;
        bool leaves_out = false;
    } asked;
    const auto count_painted = [&] {
        const int surface = graphics.add_surface(kWidth, kHeight);
        graphics.set_target(surface);
        drawing.sprite(sprite, 0, 40, 30);
        drawing.sprite_ext(sprite, 0, 90, 60, 1, 1, 0, kWhite, 1);
        graphics.reset_target();
        std::vector<uint8_t> pixels(static_cast<size_t>(kWidth * kHeight) * 4);
        graphics.read(surface, {0, 0, kWidth, kHeight}, pixels.data());
        graphics.remove_texture(surface);
        int painted = 0;
        for (size_t at = 3; at < pixels.size(); at += 4) painted += pixels[at] != 0;
        return painted;
    };
    const int all = count_painted();
    drawing.filter = {[](void* self, int which, double x, double y) {
        Asked& own = *static_cast<Asked*>(self);
        own.sprite = which;
        own.x = x;
        own.y = y;
        own.count++;
        return own.leaves_out;
    }, &asked};
    failures.check(all > 0 && count_painted() == all && asked.count == 2, "a filter is asked before a sprite is drawn");
    failures.check(asked.sprite == sprite && asked.x == 90 && asked.y == 60, "and knows which one and where");
    asked.leaves_out = true;
    failures.check(count_painted() == 0, "it can leave it out");
    drawing.filter = {};
    failures.check(count_painted() == all, "without it all of them are there again");
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 2) return printf("test_draw_tiles REFERENCE\n"), 0;
    Game game;
    std::string error;
    if (!load_game(std::string(arguments[1]) + "/game/pictures.droid", game, error)) return printf("%s\n", error.c_str()), 1;
    if (!test::open_context(64, 64)) return 1;
    int wrong = 0;
    {
        Tester tester{game, {}, {}, {}, {}};
        if (!tester.drawing.start(game, test::find, error)) return printf("%s\n", error.c_str()), 1;
        const Game::Tileset& set = game.tilesets[0];
        read_png(game.textures[static_cast<size_t>(game.texture_items[static_cast<size_t>(set.picture)].page)].file, tester.page);
        tester.pictures();
        tester.choices();
        tester.sending();
        tester.large();
        tester.background();
        tester.beside();
        tester.filter();
        wrong = tester.failures.count;
        tester.drawing.stop();
    }
    test::close_context();
    printf("%s, %d wrong\n", wrong ? "FAILED" : "good", wrong);
    return wrong ? 1 : 0;
}
