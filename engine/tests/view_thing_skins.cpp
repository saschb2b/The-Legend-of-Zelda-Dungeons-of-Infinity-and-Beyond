// The skin of a solid thing is made from its drawing and not from the light on it (view/thing_skins.h). So the same thing looks the same to the last
// bit whether it was seen first by day, in the dark, beside a lamp, or after going on with a saved adventure. It has no black lines then, also
// while it shows another picture for the first time.
//
//   test_view_thing_skins
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "draw_context.h"
#include "system_checks.h"
#include "view/shader_set.h"
#include "view/shader_tools.h"
#include "view/thing_skins.h"

using namespace beyond;

namespace {

constexpr int kSide = 16, kFine = SkinPainter::kBestFine;
constexpr int kSkull = 1, kFlowers = 4;  // in kFormTable

// As the game's own shader darkens a thing in a dark room: what is there without lamps counts for bright pixels only.
constexpr const char* kPlaces = R"(
attribute vec3 in_Position;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 place;
void main() {
    place = in_TextureCoord;
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
}
)";
constexpr const char* kInTheDark = R"(
precision mediump float;
varying vec2 place;
uniform sampler2D gm_BaseTexture;
uniform vec3 Room, Lamps;
void main() {
    vec4 pixel = texture2D(gm_BaseTexture, place);
    gl_FragColor = vec4((Room * pixel.rgb + Lamps) * pixel.rgb, pixel.a);
}
)";

struct Light {
    const char* name;
    float room[3], lamps[3];
};
constexpr Light kDay = {"by day", {0, 0, 0}, {1, 1, 1}};
constexpr Light kLights[] = {{"in the dark", {0.1f, 0.1f, 0.12f}, {0.09f, 0.09f, 0.1f}},
                             {"where hardly anything is seen", {0, 0, 0}, {0.02f, 0.02f, 0.02f}},
                             {"beside a red lamp", {0.3f, 0.2f, 0.2f}, {0.8f, 0.25f, 0.1f}},
                             {"in a blue night", {0.1f, 0.1f, 0.3f}, {0.05f, 0.1f, 0.5f}}};

// A box in two browns with a black line around it, a dark one between both, a red cord and a lighter shade beside that: whether these are lines
// depends on how much light is on them. On its front there is a lamp of this colour.
constexpr uint8_t kLine[] = {24, 16, 16};
Pixels draw_box(uint8_t lamp) {
    Pixels picture{kSide, kSide, std::vector<uint8_t>(static_cast<size_t>(kSide * kSide * 4))};
    const auto fill = [&](int left, int top, int right, int bottom, uint8_t red, uint8_t green, uint8_t blue) {
        for (int y = top; y < bottom; y++) {
            for (int x = left; x < right; x++) {
                const uint8_t colour[] = {red, green, blue, 255};
                std::copy(std::begin(colour), std::end(colour), picture.rgba.begin() + (y * kSide + x) * 4);
            }
        }
    };
    fill(1, 1, 15, 15, kLine[0], kLine[1], kLine[2]);
    fill(2, 2, 14, 14, 168, 120, 72);
    fill(2, 7, 14, 8, 72, 40, 24);
    fill(2, 10, 14, 11, 136, 24, 24);
    fill(6, 2, 7, 7, 112, 72, 40);
    fill(9, 11, 12, 13, lamp, lamp, 0);
    return picture;
}

class Tester {
public:
    bool start() {
        std::string error;
        if (!test::open_context(kSide, kSide)) return false;
        if (!graphics_.start(test::find, error)) return printf("%s\n", error.c_str()), false;
        game_ = graphics_.add_shader("game", kPlaces, kInTheDark);
        shaders_.choose(Quality::kFull);
        for (int i = 0; i < 2; i++) drawings_[i] = graphics_.add_texture(draw_box(i ? 255 : 160));
        Pixels flower{kSide, kSide, std::vector<uint8_t>(static_cast<size_t>(kSide * kSide * 4), 200)};
        flower_ = graphics_.add_texture(flower);
        flat_ = graphics_.add_surface(Atlas::kCanvasWidth, Atlas::kCanvasHeight);
        skins_ = graphics_.add_surface(Atlas::kCanvasWidth * kFine, Atlas::kCellsHeight * kFine);
        bodies_.open(true);
        bodies_.enter(1, false, 0, 0);
        return game_ >= 0;
    }
    void stop() {
        bodies_.close();
        graphics_.stop();
        test::close_context();
    }

    // What one sees of it by day after some pictures in this light: its picture without lines, and its skin.
    std::vector<uint8_t> seen_first(const Light& light) {
        ThingSkins things(graphics_, shaders_);
        things.open(kFine, false);
        for (int i = 0; i < 4; i++) show(things, light, 0);
        const Area cell = show(things, kDay, 0);
        std::vector<uint8_t> picture = picture_in(cell), skin(picture.size() * kFine * kFine);
        graphics_.read(skins_, {cell.x * kFine, (cell.y - Atlas::kCells) * kFine, cell.width * kFine, cell.height * kFine}, skin.data());
        things.close();
        picture.insert(picture.end(), skin.begin(), skin.end());
        return picture;
    }

    // So many pixels of black lines there are in the first picture, after some, when its lamp goes on, and some pictures later.
    std::vector<int> lines_left() {
        ThingSkins things(graphics_, shaders_);
        things.open(kFine, false);
        std::vector<int> left;
        for (const int drawing : {0, 1}) {
            left.push_back(lines_in(show(things, kDay, drawing)));
            for (int i = 0; i < 3; i++) show(things, kDay, drawing);
            left.push_back(lines_in(show(things, kDay, drawing)));
        }
        things.close();
        return left;
    }

private:
    std::vector<uint8_t> picture_in(const Area& cell) {
        std::vector<uint8_t> picture(static_cast<size_t>(cell.width * cell.height * 4));
        graphics_.read(flat_, cell, picture.data());
        return picture;
    }
    int lines_in(const Area& cell) {
        const std::vector<uint8_t> picture = picture_in(cell);
        int count = 0;
        for (size_t i = 0; i < picture.size(); i += 4) count += std::equal(std::begin(kLine), std::end(kLine), picture.begin() + static_cast<std::ptrdiff_t>(i));
        return count;
    }
    Graphics::Recording draw(int texture, const Light& light) {
        graphics_.begin_recording();
        graphics_.set_shader(game_);
        put(graphics_, "Room", light.room);
        put(graphics_, "Lamps", light.lamps);
        put_part(graphics_, texture, {0, 0, kSide, kSide}, {0, 0, 1, 1});
        graphics_.set_shader(-1);
        return graphics_.end_recording();
    }
    // A flower stands before it. That needs no picture, and must not be taken for the thing.
    Area show(ThingSkins& things, const Light& light, int drawing) {
        std::vector<Stand> stands(2);
        for (Stand& stand : stands) stand.type = &type_;
        stands[0].form = &kFormTable[kFlowers];
        stands[0].drawing = draw(flower_, light);
        stands[1].form = &kFormTable[kSkull];
        stands[1].instance = 1;
        stands[1].drawing = draw(drawings_[drawing], light);
        graphics_.set_target(flat_);
        graphics_.clear(0);
        things.lay(stands, bodies_, camera_);
        graphics_.reset_target();
        things.draw(skins_);
        graphics_.submit();
        graphics_.release_recordings();
        return stands[1].cell;
    }

    Graphics graphics_;
    ShaderSet shaders_{graphics_};
    SolidThings bodies_{graphics_};
    TiltedCamera camera_;
    ThingType type_;
    int game_ = -1, drawings_[2] = {}, flower_ = 0, flat_ = 0, skins_ = 0;
};

void test_first_light(Tester& tester) {
    const std::vector<uint8_t> by_day = tester.seen_first(kDay);
    check(by_day == tester.seen_first(kDay), "a thing that is seen once more after a save has the same skin");
    for (const Light& light : kLights) {
        const std::vector<uint8_t> after = tester.seen_first(light);
        size_t others = 0;
        for (size_t i = 0; i < by_day.size(); i++) others += by_day[i] != after[i];
        check(others == 0, std::string("and so has one that was seen first ") + light.name + ": " + std::to_string(others) + " of " + std::to_string(by_day.size()) + " numbers are others");
    }
}

void test_lines(Tester& tester) {
    const std::vector<int> left = tester.lines_left();
    check(left[0] > 0, "nobody knows a thing's skin before it is seen");
    check(left[1] == 0, "and then it has no black lines: " + std::to_string(left[1]));
    check(left[2] == 0, "nor when it shows another picture for the first time: " + std::to_string(left[2]));
    check(left[3] == 0, "nor later: " + std::to_string(left[3]));
}

}  // namespace

int main() {
    Tester tester;
    if (!tester.start()) return 1;
    test_first_light(tester);
    test_lines(tester);
    tester.stop();
    return result();
}
