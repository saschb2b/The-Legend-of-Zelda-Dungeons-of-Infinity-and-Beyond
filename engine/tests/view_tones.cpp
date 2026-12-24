// The colours of the areas (view/tones.h): what is lighter stays lighter, what tells things apart still does, and some things keep their own.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

#include "system_checks.h"
#include "view/lighting.h"
#include "view/mood.h"
#include "view/tones.h"

using namespace beyond;

namespace {

constexpr int kAreas = 14, kVillage = 6;
constexpr Colour kDrawn[] = {{1, 1, 1},          {0.5f, 0.5f, 0.5f},    {0.8f, 0.2f, 0.2f}, {0.2f, 0.7f, 0.3f}, {0.3f, 0.3f, 0.9f},
                             {0.9f, 0.7f, 0.2f}, {0.42f, 0.26f, 0.14f}, {0.3f, 0.6f, 0.6f}, {0.6f, 0.3f, 0.7f}, {0.1f, 0.1f, 0.15f}};

float grey_of(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }
float apart(const Colour& a, const Colour& b) { return std::max({std::fabs(a.red - b.red), std::fabs(a.green - b.green), std::fabs(a.blue - b.blue)}); }

template <typename Function>
void for_all_tones(Function use) {
    for (int floor = 1; floor < kAreas; floor++) use(tone_of(floor));
    use(tone_of_a_house());
}

void test_plain() {
    bool same = true;
    for (const Colour& colour : kDrawn) {
        for (int matter = 0; matter < Matter::kKinds; matter++) same = same && apart(toned(plain_tone(), colour, static_cast<Matter::Kind>(matter)), colour) == 0;
    }
    check(same, "the night before the castle keeps all colours");
}

void test_own_colours() {
    bool same = true;
    for_all_tones([&](const Tone& tone) {
        for (const Colour& colour : kDrawn) {
            for (const Matter::Kind matter : {Matter::kFigure, Matter::kArmour, Matter::kSlime, Matter::kFire, Matter::kGlass, Matter::kCrystal}) {
                same = same && apart(toned(tone, colour, matter), colour) < 0.001f;
            }
        }
    });
    check(same, "so do figures, flames, glass and crystals in every area");
}

void test_order() {
    bool rises = true, holds = true, calm = true;
    for_all_tones([&](const Tone& tone) {
        for (const Colour& colour : kDrawn) {
            float last = -1;
            for (int step = 1; step <= 20; step++) {
                const Colour now = toned(tone, colour * (static_cast<float>(step) / 20));
                rises = rises && grey_of(now) > last;
                last = grey_of(now);
            }
            // What is not pale keeps its hue however dark it is, so a shadow in a drawing is still one of the same thing.
            holds = holds && apart(toned(tone, colour * 0.2f) * 2, toned(tone, colour * 0.4f)) < 0.01f;
            const Colour full = toned(tone, colour);
            calm = calm && std::max({full.red, full.green, full.blue}) < 1.1f && std::min({full.red, full.green, full.blue}) >= -0.001f;
        }
    });
    check(rises, "what is lighter stays lighter");
    check(holds, "a darker one of the same colour stays the same colour");
    check(calm, "nothing gets lighter than white, nor darker than black");
}

// What the darkest wood of a shop and the lightest thing of a house are in the game's drawings, beside the boards between them
void test_house() {
    const Tone tone = tone_of_a_house();
    const Colour lacquer = toned(tone, {0.45f, 0.20f, 0.20f}, Matter::kLacquer), boards = toned(tone, {0.55f, 0.36f, 0.17f}, Matter::kVarnish), plaster = toned(tone, {0.84f, 0.81f, 0.71f}, Matter::kPlaster);
    check(grey_of(lacquer) < 0.7f * grey_of(boards), "lacquer is darker than the floor");
    check(lacquer.red > 2.2f * std::max(lacquer.green, lacquer.blue), "and of a deep red");
    check(grey_of(plaster) > 2 * grey_of(boards), "plaster is much lighter than both");
}

// What lies level: in the village the late sun is on it, between walls hardly more than the light from everywhere.
Colour light_on(int floor) {
    const Mood& mood = mood_of(floor);
    const Colour light = floor == kVillage ? mood.ambient + mood.key * Lighting::sun_on(floor, false).from[2] : mood.ambient;
    return light * (1 / grey_of(light));
}

// In the light of an area what a player can cut or lift is as brown as it is drawn, and tells itself from the wall behind it.
void test_for_players() {
    constexpr Colour kBrown = {0.45f, 0.30f, 0.16f}, kClay = {0.62f, 0.33f, 0.20f}, kWall = {0.36f, 0.38f, 0.42f};
    bool brown = true, lighter = true;
    for (int floor = 1; floor < kAreas; floor++) {
        const Tone tone = tone_of(floor);
        const Colour light = light_on(floor);
        const auto seen = [&](const Colour& colour, Matter::Kind matter) {
            const Colour shown = warmed(tone, toned(tone, colour, matter), light, matter);
            return Colour{shown.red * light.red, shown.green * light.green, shown.blue * light.blue};
        };
        const Colour roots = seen(kBrown, Matter::kRoots), clay = seen(kClay, Matter::kClay), wall = seen(kWall, Matter::kWet);
        for (const Colour& one : {roots, clay}) brown = brown && one.red > 1.15f * one.blue && one.red > 0.98f * one.green;
        lighter = lighter && apart(roots, wall) > 0.08f && apart(clay, wall) > 0.10f;
    }
    check(brown, "roots and clay are brown in the light of every area");
    check(lighter, "and are told from the wall behind them");
}

// The hue of a colour in degrees, as CIELAB has it: 25 is red, 90 yellow, 145 green, 225 slate, 290 violet.
double hue_of(const Colour& colour) {
    const auto linear = [](float part) { return part > 0.04045f ? std::pow((part + 0.055) / 1.055, 2.4) : part / 12.92; };
    const auto root = [](double part) { return part > 0.008856 ? std::cbrt(part) : 7.787 * part + 16.0 / 116; };
    const double red = linear(colour.red), green = linear(colour.green), blue = linear(colour.blue);
    const double x = root((0.4124 * red + 0.3576 * green + 0.1805 * blue) / 0.9505), y = root(0.2126 * red + 0.7152 * green + 0.0722 * blue), z = root((0.0193 * red + 0.1192 * green + 0.9505 * blue) / 1.089);
    return std::atan2(200 * (y - z), 500 * (x - y)) * 57.29578;
}

// What one knows an area by, as the game has drawn it: its walls, its floors and the borders around them. A row of tiles lies in the shade of the wall,
// so it may be fuller than it is drawn.
struct Known {
    int floor;
    uint32_t drawn;
    const char* name;
    float most = 1;
};
constexpr Known kKnown[] = {
    {1, 0x847329, "the sandstone of the castle"}, {1, 0x5a737b, "its slate"}, {1, 0x885858, "its rose tile"}, {1, 0x733939, "its brick"},
    {2, 0x504878, "the wall of the basement"}, {2, 0x203848, "its cobble"}, {2, 0x523021, "its row of bricks", 1.35f},
    {3, 0x505060, "the wall of the prison"}, {3, 0x605840, "its cobble"}, {3, 0x306030, "its row of green tiles", 1.25f},
    {4, 0x48584c, "the slabs of the catacombs"},
    {5, 0x504878, "the wall of the sewers"}, {5, 0x504030, "their earth"},
    {6, 0xa0e0a8, "the paving of the village"}, {6, 0x5a3831, "its earth"}, {6, 0x847339, "its paths"}, {6, 0x406888, "its blue roofs"},
    {6, 0x905050, "its red ones"}, {6, 0x489848, "its green ones"}, {6, 0xb8b088, "its fronts"},
    {7, 0xcebd94, "the sandstone of the lair"}, {7, 0x5a314a, "its plum"}, {7, 0x847939, "its sand"},
    {8, 0x407048, "the wall of the ruins"}, {8, 0x505070, "their cobble"},
    {9, 0x4850d0, "the glaze of the temple"}, {9, 0x47599b, "its slate"}, {9, 0x6c826c, "its sage"},
    {10, 0x524131, "the rock of the mines"}, {10, 0x478566, "their jade"},
    {11, 0x393a4d, "the basalt of the tower"},
    {12, 0x683030, "the tiles of the fortress"}, {12, 0x733939, "its carpet"}, {12, 0x505870, "its slate"},
    {13, 0x733939, "the carpet of the last fight"},
};

// In the light of its area each has the hue of the game. Weather has taken some of its paint, but not much, and what is as quiet as slate may keep all of it.
void test_hues() {
    constexpr double kNear = 25;
    constexpr float kQuiet = 0.15f;
    for (const Known& known : kKnown) {
        const auto part = [&](int shift) { return static_cast<float>(known.drawn >> shift & 255) / 255; };
        const auto paint = [](const Colour& one) { return std::max({one.red, one.green, one.blue}) - std::min({one.red, one.green, one.blue}); };
        const Colour drawn{part(16), part(8), part(0)}, light = light_on(known.floor);
        const Tone tone = tone_of(known.floor);
        const Colour own = toned(tone, drawn), here = warmed(tone, own, light);
        const double away = std::fabs(std::remainder(hue_of(drawn) - hue_of({here.red * light.red, here.green * light.green, here.blue * light.blue}), 360.0));
        const float left = paint(own) / paint(drawn);
        check(away < kNear, std::string(known.name) + " keeps the hue of the game: " + std::to_string(away) + " degrees away");
        check(left > 0.6f && left < (paint(drawn) < kQuiet ? 1.2f : known.most), std::string(known.name) + " is weathered: " + std::to_string(left) + " of its paint is left");
    }
}

// The blue carpet of the temple lies beside its fires. Stone gets warm there, and what is dyed does not.
void test_dyed() {
    constexpr Colour kFlame = {1.30f, 0.98f, 0.62f}, kBlue = {0.28f, 0.35f, 0.62f};
    const Tone tone = tone_of(9);
    const auto beside = [&](Matter::Kind matter) {
        const Colour shown = warmed(tone, toned(tone, kBlue, matter), kFlame, matter);
        return Colour{shown.red * kFlame.red, shown.green * kFlame.green, shown.blue * kFlame.blue};
    };
    const Colour cloth = beside(Matter::kCloth), stone = beside(Matter::kStone);
    check(cloth.blue > 1.45f * cloth.red && cloth.blue > 1.25f * cloth.green, "a blue carpet is blue beside a flame");
    check(stone.blue < 1.1f * stone.red, "and blue stone is grey there");
}

void test_told_apart() {
    bool apart_from = true;
    float loudest = 0;
    for_all_tones([&](const Tone& tone) {
        const Colour red = toned(tone, {0.8f, 0.15f, 0.15f}), green = toned(tone, {0.15f, 0.7f, 0.15f}), blue = toned(tone, {0.2f, 0.25f, 0.9f}), yellow = toned(tone, {0.9f, 0.75f, 0.15f});
        for (const Colour& other : {green, blue, yellow}) apart_from = apart_from && apart(red, other) > 0.2f;
        apart_from = apart_from && apart(green, blue) > 0.2f && apart(green, yellow) > 0.12f && apart(blue, yellow) > 0.2f;
        const auto full = [](const Colour& one) { return std::max({one.red, one.green, one.blue}) - std::min({one.red, one.green, one.blue}); };
        for (const Colour& drawn : {Colour{0.15f, 0.7f, 0.15f}, Colour{0.2f, 0.25f, 0.9f}}) loudest = std::max(loudest, full(toned(tone, drawn)) / full(drawn));
    });
    check(apart_from, "red, green, blue and yellow are told apart in every area");
    check(loudest < 1.25f, "but no paint is much louder than it was drawn");
}

}  // namespace

int main() {
    test_plain();
    test_own_colours();
    test_order();
    test_house();
    test_for_players();
    test_hues();
    test_dyed();
    test_told_apart();
    return result();
}
