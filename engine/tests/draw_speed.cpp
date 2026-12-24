// Heavy pictures: how many calls of OpenGL they take, and how long everything but the drawing itself takes.
//
//   test_draw_speed REFERENCE
//
// REFERENCE is the folder that docs/TESTS.md describes. It fails if a picture takes more calls than it should.
#include <ctime>

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "data/game.h"
#include "draw/drawing.h"
#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

constexpr int kWhite = 0xffffff;

// The time that this thread really worked, whatever else the computer does.
double milliseconds() {
    timespec now;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now);
    return static_cast<double>(now.tv_sec) * 1e3 + static_cast<double>(now.tv_nsec) / 1e6;
}

struct Tester {
    const Game& game;
    Drawing drawing;
    Failures failures;
    int surface = 0;

    int find_sprite(std::string_view name) const {
        for (size_t i = 0; i < game.sprites.size(); i++) {
            if (game.sprites[i].name == name) return static_cast<int>(i);
        }
        return -1;
    }

    // Draws a picture some times and tells what one of them took.
    template <typename Draw>
    void measure(const char* what, int most_calls, Draw draw) {
        const auto picture = [&](int number) {
            drawing.graphics.set_target(surface);
            drawing.graphics.clear(0xff000000);
            draw(number);
            drawing.graphics.reset_target();
            drawing.graphics.submit();
        };
        for (int i = 0; i < 5; i++) picture(i);  // until the shaders are translated and all buffers have their size
        constexpr int kPictures = 100;
        test::forget_calls();
        test::draw_nothing = true;
        const double start = milliseconds();
        for (int i = 0; i < kPictures; i++) picture(5 + i);
        const double time = milliseconds() - start;
        test::draw_nothing = false;
        std::string list;
        for (const auto& [name, count] : test::calls) {
            if (count >= kPictures / 2) list += " " + name + " " + std::to_string((count + kPictures / 2) / kPictures);
        }
        const double calls = static_cast<double>(test::total_calls()) / kPictures;
        printf("%-42s %6.1f calls, %6.3f ms:%s\n", what, calls, time / kPictures, list.c_str());
        failures.check(calls <= most_calls, std::string(what) + " takes too many calls");
    }

    void sprites();
    void tiles();
};

void Tester::sprites() {
    TestDice dice;
    std::vector<int> all;
    for (size_t i = 0; i < game.sprites.size(); i++) {
        if (drawing.find_sprite(static_cast<int>(i))->width <= 64) all.push_back(static_cast<int>(i));
    }
    struct One {
        int sprite;
        double picture, x, y, angle;
    };
    std::vector<One> mixed, bombs;
    int sprite = 0;
    for (int i = 0; i < 10000; i++) {
        if (i % 10 == 0) sprite = all[dice.below(all.size())];
        const auto number = [&](size_t limit) { return static_cast<double>(dice.below(limit)); };
        mixed.push_back({sprite, number(8), number(400), number(225), i % 5 ? 0.0 : 30.0});
        bombs.push_back(mixed.back());
        bombs.back().sprite = find_sprite("sBomb");
    }
    measure("10000 times the same sprite", 12, [&](int) {
        for (const One& one : bombs) drawing.sprite(one.sprite, one.picture, one.x, one.y);
    });
    measure("10000 sprites, each one ten times", 20, [&](int) {
        for (const One& one : mixed) drawing.sprite_ext(one.sprite, one.picture, one.x, one.y, 1, 1, one.angle, kWhite, 1);
    });
}

void Tester::tiles() {
    Graphics& graphics = drawing.graphics;
    TestDice dice;
    const TileSet& set = *drawing.find_tile_set(0);
    std::vector<std::unique_ptr<TileMap>> layers;
    for (int layer = 0; layer < 14; layer++) {
        std::vector<uint32_t> tiles(256 * 256);
        for (uint32_t& tile : tiles) {
            tile = layer % 3 == 0 || dice.below(3) == 0 ? 1 + static_cast<uint32_t>(dice.below(2000)) : 0;
            while (set.moving[tile] && layer != 3) tile++;
        }
        layers.push_back(std::make_unique<TileMap>(graphics, set, 256, 256, tiles));
    }
    int shader = 0;
    while (game.shaders[static_cast<size_t>(shader)].name != "shd_PixelRender") shader++;
    std::vector<float> places(3 * 48), colours(3 * 48);
    for (size_t i = 0; i < places.size(); i++) {
        places[i] = i % 3 == 2 ? 4.0f : static_cast<float>(dice.below(256));
        colours[i] = static_cast<float>(dice.below(100)) / 100;
    }

    // The same settings in the same order as the game's script PixelRender makes them for every layer.
    const auto light = [&](bool upper, float link_x) {
        const auto place = [&](const char* name) { return graphics.find_uniform(shader, name); };
        const auto set_numbers = [&](const char* name, std::initializer_list<float> numbers) {
            graphics.set_uniform(place(name), numbers.begin(), numbers.size());
        };
        const auto set_whole = [&](const char* name, std::initializer_list<int> numbers) {
            graphics.set_uniform(place(name), numbers.begin(), numbers.size());
        };
        graphics.set_shader(shader);
        set_numbers("Alpha", {1});
        set_whole("Lighting_Status", {1, 1});
        set_numbers("Lighting_Link_Pos", {link_x, 100, 5});
        set_numbers("Lighting_Link_RGB", {0.4f, upper ? 0.3f : 0.2f, 0.1f});
        set_numbers("Lighting_RoomBoundary0", {0, 0, 512, 448});
        set_numbers("Lighting_RoomRGB0", {0, 0, 0, 10});
        graphics.set_uniform(place("Lighting_LightArray_Pos0"), places.data(), places.size());
        colours[5] = upper ? 0 : 0.5f;  // doors switch their lights off for some layers
        graphics.set_uniform(place("Lighting_LightArray_RGB0"), colours.data(), colours.size());
        set_whole("Lighting_RoomStatus", {1, 0});
        set_whole("PaletteStatus", {0});
        set_whole("Color_Status", {0});
    };
    const auto room = [&](float x, int number) {
        graphics.set_view(x, 100, 256, 224, {288, 0, 1024, 896});
        for (int layer = 13; layer >= 0; layer--) {
            light(layer < 7, 100 + static_cast<float>(number));
            layers[static_cast<size_t>(layer)]->draw(0, 0, static_cast<int64_t>(number) * 16667);
            graphics.set_shader(-1);
        }
    };
    measure("14 lit tile layers, the view stands", 90, [&](int number) { room(100, number); });
    measure("14 lit tile layers, the view moves", 90, [&](int number) { room(100 + static_cast<float>(number) * 2, number); });
    measure("14 lit tile layers, a tile changes", 90, [&](int number) {
        layers[4]->put(20, 20, 1 + static_cast<uint32_t>(number % 2));
        room(100, number);
    });
    std::vector<int> sprites;
    for (int i = 0; i < 200; i++) sprites.push_back(static_cast<int>(dice.below(600)));
    measure("14 lit tile layers, 200 objects lit alone", 120, [&](int number) {
        room(100, number);
        for (int i = 0; i < 200; i++) {
            light(i < 100, 100 + static_cast<float>(number));
            drawing.sprite(sprites[static_cast<size_t>(i)], number / 8, 100 + i % 20 * 12, 110 + i / 20 * 20);
            graphics.set_shader(-1);
        }
    });
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 2) return printf("test_draw_speed REFERENCE\n"), 0;
    Game game;
    std::string error;
    if (!load_game(std::string(arguments[1]) + "/game/pictures.droid", game, error)) return printf("%s\n", error.c_str()), 1;
    if (!test::open_context(64, 64)) return 1;
    int wrong = 0;
    {
        Tester tester{game, {}, {}};
        const double start = milliseconds();
        if (!tester.drawing.start(game, test::find, error)) return printf("%s\n", error.c_str()), 1;
        printf("start: %.0f ms\n", milliseconds() - start);
        tester.surface = tester.drawing.graphics.add_surface(1600, 900);
        tester.sprites();
        tester.tiles();
        wrong = tester.failures.count;
        tester.drawing.stop();
    }
    test::close_context();
    printf("%s, %d wrong\n", wrong ? "FAILED" : "good", wrong);
    return wrong ? 1 : 0;
}
