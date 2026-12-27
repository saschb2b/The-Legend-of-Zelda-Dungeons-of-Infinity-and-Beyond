// The game's shaders where no recording shows them: the filters of effect layers and the palettes of the lighting shader. Compares
// the pictures with what the formulas in the shaders say.
//
//   test_draw_shaders REFERENCE [OUT]
//
// REFERENCE is the folder that docs/TESTS.md describes, OUT a folder for a picture of the title screen's layers. All of it is done twice, the second
// time as if this were a chip whose driver mixes up the uniforms of a shader (OpenGL::mixes_uniforms), and in the worst way.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "data/game.h"
#include "draw/drawing.h"
#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

constexpr int kWhite = 0xffffff;

const char* chip = nullptr;  // in place of the real one's name
GlText(BEYOND_GL_CALL* real_text)(uint32_t) = nullptr;
GlText BEYOND_GL_CALL tell(uint32_t what) { return chip && what == gl::kRenderer ? reinterpret_cast<GlText>(chip) : real_text(what); }

// The driver of that chip, made worse: each vector and each matrix that a program is told spoils all that is smaller there.
OpenGL real;
void spoil(int parts) {
    constexpr struct {
        uint32_t type;
        int parts;
        bool whole;
    } kSmall[] = {{0x1406, 1, false}, {0x8B50, 2, false}, {0x8B51, 3, false}, {0x1404, 1, true}, {0x8B56, 1, true}, {0x8B57, 2, true}};
    constexpr uint32_t kPresentProgram = 0x8B8D;
    const float numbers[] = {0.7f, 0.7f, 0.7f};
    const int wholes[] = {1, 1};
    int program = 0, count = 0;
    real.GetIntegerv(kPresentProgram, &program);
    const uint32_t of = static_cast<uint32_t>(program);
    real.GetProgramiv(of, gl::kActiveUniforms, &count);
    for (int i = 0; i < count; i++) {
        char name[128] = "";
        int size = 0;
        uint32_t type = 0;
        real.GetActiveUniform(of, static_cast<uint32_t>(i), sizeof name, nullptr, &size, &type, name);
        for (const auto& small : kSmall) {
            if (small.type != type || small.parts >= parts || size > 1) continue;
            const int place = real.GetUniformLocation(of, name);
            if (small.whole) (small.parts == 1 ? real.Uniform1iv : real.Uniform2iv)(place, 1, wholes);
            else (small.parts == 1 ? real.Uniform1fv : small.parts == 2 ? real.Uniform2fv : real.Uniform3fv)(place, 1, numbers);
        }
    }
}
void BEYOND_GL_CALL tell_two(int place, int count, const float* values) { real.Uniform2fv(place, count, values), spoil(2); }
void BEYOND_GL_CALL tell_three(int place, int count, const float* values) { real.Uniform3fv(place, count, values), spoil(3); }
void BEYOND_GL_CALL tell_four(int place, int count, const float* values) { real.Uniform4fv(place, count, values), spoil(4); }
void BEYOND_GL_CALL tell_matrices(int place, int count, uint8_t turned, const float* values) { real.UniformMatrix4fv(place, count, turned, values), spoil(4); }

void* find_function(const char* name) {
    void* const found = test::find(name);
    const std::string_view one = name;
    if (one == "glGetString") {
        real_text = reinterpret_cast<GlText(BEYOND_GL_CALL*)(uint32_t)>(found);
        return reinterpret_cast<void*>(tell);
    }
    if (!chip) return found;
    return one == "glUniform2fv" ? reinterpret_cast<void*>(tell_two) : one == "glUniform3fv" ? reinterpret_cast<void*>(tell_three) :
        one == "glUniform4fv" ? reinterpret_cast<void*>(tell_four) : one == "glUniformMatrix4fv" ? reinterpret_cast<void*>(tell_matrices) : found;
}

struct Tester {
    const Game& game;
    Drawing drawing;
    Failures failures;
    int surface = 0;
    std::vector<uint8_t> settings = {};  // what all_settings() has drawn
    int asked = 0;                       // and so often a driver that knew the shader was told about a switch for it
    static constexpr int kWidth = 96, kHeight = 64;

    std::vector<uint8_t> pixels() {
        const int width = drawing.graphics.width(surface), height = drawing.graphics.height(surface);
        std::vector<uint8_t> all(static_cast<size_t>(width * height) * 4);
        drawing.graphics.read(surface, {0, 0, width, height}, all.data());
        return all;
    }

    // Something with many colours in squares of 2 pixels, and a view of a part of it in the surface's middle.
    void begin() {
        surface = drawing.graphics.add_surface(kWidth, kHeight);
        drawing.graphics.set_target(surface);
        drawing.graphics.clear(0xff604020);
        drawing.sprite_part_ext(find("sLinkCharacter_Link"), 0, 0, 0, kWidth / 2, kHeight / 2, 0, 0, 2, 2, kWhite, 1);
        drawing.graphics.set_view(100, 50, 32, 24, {16, 8, 64, 48});
    }
    std::vector<uint8_t> end() {
        drawing.graphics.reset_target();
        std::vector<uint8_t> all = pixels();
        drawing.graphics.remove_texture(surface);
        return all;
    }

    int find(std::string_view name) const {
        for (size_t i = 0; i < game.sprites.size(); i++) {
            if (game.sprites[i].name == name) return static_cast<int>(i);
        }
        return -1;
    }

    template <typename Formula>
    void expect(const char* what, const std::vector<uint8_t>& before, const std::vector<uint8_t>& after, Formula formula) {
        for (int y = 0; y < kHeight; y++) {
            for (int x = 0; x < kWidth; x++) {
                const bool inside = x >= 16 && x < 80 && y >= 8 && y < 56;
                for (int channel = 0; channel < 4; channel++) {
                    const size_t at = static_cast<size_t>((y * kWidth + x) * 4 + channel);
                    const double wanted = inside ? std::clamp(formula(x, y, channel), 0.0, 255.0) : before[at];
                    if (std::fabs(after[at] - wanted) <= 1.01) continue;
                    failures.check(false, std::string(what) + " at " + std::to_string(x) + "," + std::to_string(y) + ": " +
                                   std::to_string(after[at]) + " and not " + std::to_string(wanted));
                    return;
                }
            }
        }
    }

    void filters();
    void palettes();
    void all_settings(int shader, int source);
    void title(const std::string& out);
};

void Tester::filters() {
    begin();
    const std::vector<uint8_t> before = end();
    const auto was = [&](int x, int y, int channel) { return static_cast<double>(before[static_cast<size_t>((y * kWidth + x) * 4 + channel)]); };

    Effect grey = drawing.make_effect("_filter_greyscale");
    begin();
    drawing.apply(grey, 0);
    const auto all_grey = [&](int x, int y, int channel) {
        return channel == 3 ? was(x, y, 3) : 0.299 * was(x, y, 0) + 0.587 * was(x, y, 1) + 0.114 * was(x, y, 2);
    };
    expect("greyscale", before, end(), all_grey);
    const float quarter = 0.25f;
    grey.set("g_Intensity", &quarter, 1);
    grey.set("g_Nothing", &quarter, 1);
    begin();
    drawing.apply(grey, 0);
    expect("greyscale, a quarter", before, end(), [&](int x, int y, int channel) { return 0.75 * was(x, y, channel) + 0.25 * all_grey(x, y, channel); });

    Effect contrast = drawing.make_effect("_filter_contrast");
    begin();
    drawing.apply(contrast, 0);
    expect("contrast as it is", before, end(), was);
    const float strong = 1.5f, dark = 0.8f;
    contrast.set("g_ContrastIntensity", &strong, 1);
    contrast.set("g_ContrastBrightness", &dark, 1);
    begin();
    drawing.apply(contrast, 0);
    expect("contrast", before, end(), [&](int x, int y, int channel) {
        return channel == 3 ? was(x, y, 3) : 255 * (0.5 + (was(x, y, channel) / 255 + 0.8 - 1.5) * 1.5);
    });

    begin();
    drawing.apply(drawing.make_effect("_filter_pixelate", {{0, "g_CellSize", "4"}}), 0);
    expect("pixelate", before, end(), [&](int x, int y, int channel) {
        const int left = x / 4 * 4, top = y / 4 * 4;  // The view begins at a multiple of 4. The filter reads 4 places in each square
        double sum = 0;
        for (const int i : {1, 3}) {
            for (const int j : {1, 3}) sum += was(left + i, top + j, channel);
        }
        return sum / 4;
    });

    // A texture's middle grey has no effect, and with a whole number of turns the noise is at the same place again.
    const std::vector<Game::Property> still = {{0, "g_Distort1Amount", "0"}, {0, "g_Distort2Amount", "0"}};
    begin();
    drawing.apply(drawing.make_effect("_filter_heathaze", still), 12.5);
    expect("heat haze without strength", before, end(), was);
    const Effect haze = drawing.make_effect("_filter_heathaze", {{0, "g_Distort1Speed", "0.5"}, {0, "g_Distort2Speed", "0.25"},
                                            {0, "g_Distort1Scale", "2"}, {0, "g_Distort1Scale", "1"}, {0, "g_Distort2Scale", "1"},
                                            {0, "g_Distort2Scale", "1"}, {0, "g_Distort1Amount", "20"}, {0, "g_ChromaSpreadAmount", "0"}});
    failures.check(haze.settings.size() == 9 && haze.settings[0].timed && haze.settings[2].numbers[0] == 2 && haze.settings[2].numbers[1] == 1 &&
                   haze.settings[8].sprite == find("_filter_heathaze_noise_sprite") && haze.settings[8].sampling == 3, "settings of the heat haze");
    std::vector<std::vector<uint8_t>> hazes;
    for (const double seconds : {0.0, 4.0, 1.0}) {
        begin();
        drawing.apply(haze, seconds);
        hazes.push_back(end());
    }
    failures.check(hazes[0] == hazes[1] && hazes[0] != hazes[2] && hazes[0] != before, "heat haze over time");

    begin();
    drawing.apply(drawing.make_effect("_filter_nothing"), 0);
    expect("no such filter", before, end(), was);
}

// The lighting shader looks for a pixel's colour in the first column of a palette and takes the one beside it.
void Tester::palettes() {
    Graphics& graphics = drawing.graphics;
    begin();
    const std::vector<uint8_t> before = end();
    Pixels colours{3, 20, std::vector<uint8_t>(3 * 20 * 4, 255)};
    for (size_t row = 0, at = (12 * kWidth + 20) * 4; row < 20; row++, at += 12) {
        std::memcpy(colours.rgba.data() + row * 12, before.data() + at, 4);
        for (size_t i = 4; i < 11; i++) colours.rgba[row * 12 + i] = static_cast<uint8_t>(row * 10 + i);
    }
    const int palette = drawing.add_sprite(colours, 1, 0, 0);
    const Drawing::Picture& picture = Drawing::picture_of(*drawing.find_sprite(palette), 0);
    const float wide = 1 / static_cast<float>(graphics.width(picture.texture)), high = 1 / static_cast<float>(graphics.height(picture.texture));

    int shader = 0;
    while (game.shaders[static_cast<size_t>(shader)].name != "shd_PixelRender") shader++;
    while (graphics.prepare_shader(shader)) {}
    const size_t late = graphics.late_shaders().size();
    const auto set = [&](const char* name, std::initializer_list<float> numbers) {
        graphics.set_uniform(graphics.find_uniform(shader, name), numbers.begin(), numbers.size());
    };
    const int source = graphics.add_surface(kWidth, kHeight);
    graphics.set_target(source);
    drawing.sprite_part_ext(find("sLinkCharacter_Link"), 0, 0, 0, kWidth / 2, kHeight / 2, 0, 0, 2, 2, kWhite, 1);
    graphics.reset_target();
    for (const int column : {1, 2}) {
        surface = graphics.add_surface(kWidth, kHeight);
        graphics.set_target(surface);
        graphics.clear(0xff604020);
        graphics.set_blending(false);
        drawing.surface(source, 0, 0);
        const std::vector<uint8_t> plain = pixels();
        graphics.set_shader(shader);
        set("Alpha", {1});
        set("PaletteStatus", {1});
        graphics.set_stage(graphics.find_sampler(shader, "u_palTexture"), picture.texture);
        set("u_pixelSize", {wide, high});
        set("u_Uvs", {picture.u1 + wide / 2, picture.v1 + high / 2, picture.u2, picture.v2});
        set("u_paletteId", {static_cast<float>(column)});
        drawing.surface(source, 0, 0);
        graphics.set_shader(-1);
        graphics.set_blending(true);
        const std::vector<uint8_t> after = end();
        int changed = 0, wrong = 0;
        for (size_t at = 0; at < after.size(); at += 4) {
            size_t row = 0;
            while (row < 20 && std::memcmp(plain.data() + at, colours.rgba.data() + row * 12, 4) != 0) row++;
            const bool found = row < 20;
            changed += found;
            for (size_t i = 0; i < 3; i++) wrong += after[at + i] != (found ? colours.rgba[row * 12 + static_cast<size_t>(column) * 4 + i] : plain[at + i]);
        }
        failures.check(wrong == 0 && changed > 100, "palette " + std::to_string(column) + ": " + std::to_string(changed) +
                       " pixels changed, " + std::to_string(wrong) + " wrong");
    }
    for (int time = 0; time < 2; time++) all_settings(shader, source);
    failures.check(graphics.is_prepared(shader) && graphics.late_shaders().size() == late, "whoever has prepared the shader waits for none of its settings");
    graphics.remove_texture(source);
    drawing.remove_sprite(palette);
}

// Palette and tint on and off in turns, as when an enemy is hit, in one picture.
void Tester::all_settings(int shader, int source) {
    Graphics& graphics = drawing.graphics;
    const auto set = [&](const char* name, std::initializer_list<float> numbers) {
        graphics.set_uniform(graphics.find_uniform(shader, name), numbers.begin(), numbers.size());
    };
    constexpr int kTint = 2, kPalette = 1;
    const std::vector<int> all = {kTint, 0, kTint + kPalette, 0, kPalette, kTint, kPalette, kTint + kPalette, kTint};
    surface = graphics.add_surface(static_cast<int>(all.size()) * kWidth, kHeight);
    graphics.set_target(surface);
    graphics.clear(0xff604020);
    graphics.set_shader(shader);
    const int before = test::calls["Uniform1iv"];
    for (size_t i = 0; i < all.size(); i++) {
        set("PaletteStatus", {all[i] & kPalette ? 1.0f : 0.0f});
        set("Color_Status", {all[i] & kTint ? 1.0f : 0.0f});
        set("Color_Tint", {0.1f, 0.3f, all[i] & kTint ? 0.9f : 0.5f, 1});
        drawing.surface(source, static_cast<int>(i) * kWidth, 0);
    }
    graphics.set_shader(-1);
    settings = end();
    asked = test::calls["Uniform1iv"] - before;
    const auto part = [&](size_t number) {
        std::vector<uint8_t> pixels;
        for (size_t y = 0; y < kHeight; y++) {
            const auto from = settings.begin() + static_cast<ptrdiff_t>((y * all.size() + number) * kWidth * 4);
            pixels.insert(pixels.end(), from, from + kWidth * 4);
        }
        return pixels;
    };
    failures.check(part(1) == part(3) && part(4) == part(6) && part(0) == part(5) && part(0) == part(8) && part(2) == part(7), "the same setting is the same picture, whatever came before");
    failures.check(part(0) != part(1) && part(1) != part(4) && part(4) != part(2), "and another one is another picture");
}

// The layers of the title screen, as far as they stand in the room, to look at.
void Tester::title(const std::string& out) {
    surface = drawing.graphics.add_surface(1200, 900);
    drawing.graphics.set_target(surface);
    drawing.graphics.set_view(50, 0, 300, 225, {0, 0, 1200, 900});
    for (const Game::Room& room : game.rooms) {
        if (room.name != "Room_Title") continue;
        for (auto layer = room.layers.rbegin(); layer != room.layers.rend(); ++layer) {
            if (layer->kind == Game::Layer::kBackground) drawing.graphics.clear(layer->background.colour);
            for (const Game::LayerSprite& sprite : layer->sprites) {
                drawing.sprite_ext(sprite.sprite, sprite.picture, sprite.x, sprite.y, sprite.scale_x, sprite.scale_y, sprite.angle,
                                   static_cast<int>(sprite.colour & 0xffffff), (sprite.colour >> 24) / 255.0);
            }
            if (!layer->effect.empty()) drawing.apply(drawing.make_effect(layer->effect, layer->properties), 3);
        }
    }
    drawing.graphics.reset_target();
    write_file(out + "/title.png", write_png({1200, 900, pixels()}));
    drawing.graphics.remove_texture(surface);
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 2) return printf("test_draw_shaders REFERENCE [OUT]\n"), 0;
    unsetenv("BEYOND_CHIP");
    Game game;
    std::string error;
    if (!load_game(std::string(arguments[1]) + "/game/pictures.droid", game, error)) return printf("%s\n", error.c_str()), 1;
    if (!test::open_context(64, 64) || real.load(test::find)) return 1;
    int wrong = 0;
    std::vector<uint8_t> usual;
    for (const char* const its_name : {static_cast<const char*>(nullptr), "Adreno (TM) 740"}) {
        chip = its_name;
        Tester tester{game, {}, {}};
        if (!tester.drawing.start(game, find_function, error)) return printf("%s\n", error.c_str()), 1;
        tester.filters();
        tester.palettes();
        if (chip) {
            tester.failures.check(tester.settings == usual, "a chip that mixes up uniforms shows the same to the last bit");
            tester.failures.check(tester.asked == 0, "and nobody tells its driver about a switch, not " + std::to_string(tester.asked) + " times");
        } else {
            tester.failures.check(tester.asked > 0, "all others are told");
            if (count > 2) tester.title(arguments[2]);
        }
        usual = tester.settings;
        wrong += tester.failures.count;
        tester.drawing.stop();
    }
    test::close_context();
    printf("%s, %d wrong\n", wrong ? "FAILED" : "good", wrong);
    return wrong ? 1 : 0;
}
