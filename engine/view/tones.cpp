#include "view/tones.h"

#include <algorithm>
#include <iterator>

namespace beyond {

namespace {

constexpr Tone kPlain = {{1, 1, 1}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 0}, {0, 1, 1}, {1, 0, 1}, 0, 0};

// An area keeps the hues of its drawings, by which one knows it, and loses some of their fullness, as whatever is old and has been rained on.
// What is loud loses more than what is quiet already, like slate or earth.
struct Fullness {
    float red, green, blue, yellow, cyan, magenta;
};
constexpr Tone weathered(const Fullness& full, float light, float pale, float plaster = 1) {
    const auto aged = [light](float red, float green, float blue, float much) {
        const float grey = 0.30f * red + 0.59f * green + 0.11f * blue;
        return Colour{(grey + (red - grey) * much) * light, (grey + (green - grey) * much) * light, (grey + (blue - grey) * much) * light};
    };
    return {aged(1, 1, 1, 1), aged(1, 0, 0, full.red), aged(0, 1, 0, full.green), aged(0, 0, 1, full.blue), aged(1, 1, 0, full.yellow), aged(0, 1, 1, full.cyan), aged(1, 0, 1, full.magenta), pale, 1, plaster};
}

// White, red, green, blue, yellow, cyan and magenta. They follow from what the drawings of an area have and what its colours shall be.
constexpr Tone kTones[] = {
    kPlain,  // 0: the forest by day
    weathered({0.70f, 0.80f, 0.95f, 1.00f, 0.95f, 0.80f}, 0.95f, 0.16f),  // 1: the castle, golden sandstone, slate, and tiles like roses
    weathered({1.40f, 0.65f, 1.00f, 1.00f, 1.00f, 1.00f}, 0.95f, 0.16f),  // 2: its basement, violet stone, petrol cobbles and a row of rust red bricks
    weathered({0.80f, 1.30f, 0.75f, 1.05f, 1.00f, 0.75f}, 0.95f, 0.16f),  // 3: the prison, lilac grey stone, olive cobbles and a row of green tiles
    weathered({0.80f, 1.10f, 1.00f, 0.85f, 1.10f, 1.00f}, 0.95f, 0.16f),  // 4: the catacombs, grey rubble on green slabs
    weathered({0.85f, 0.70f, 0.95f, 1.00f, 1.00f, 1.00f}, 1.00f, 0.16f),  // 5: the sewers, violet stone and brown earth
    weathered({0.85f, 1.05f, 1.00f, 1.00f, 1.00f, 0.85f}, 0.95f, 0.10f),  // 6: the village, mint green stone on wine red earth
    weathered({0.75f, 0.90f, 0.95f, 0.90f, 1.00f, 1.00f}, 0.95f, 0.10f),  // 7: Lanmola's lair, sandstone, olive sand and plum
    weathered({0.80f, 0.95f, 0.95f, 0.85f, 0.95f, 1.00f}, 0.95f, 0.16f),  // 8: the ruins, green as leaves on violet cobbles
    weathered({0.80f, 1.10f, 0.80f, 1.00f, 0.90f, 0.80f}, 0.95f, 0.20f),  // 9: the Water Temple, royal blue glaze and sage
    weathered({0.80f, 1.00f, 0.95f, 0.85f, 1.05f, 0.90f}, 0.95f, 0.22f, 1.35f),  // 10: the town of the dwarves, brown rock and jade
    weathered({0.85f, 0.90f, 1.00f, 0.85f, 0.95f, 0.90f}, 0.95f, 0.16f),  // 11: Moldorm's tower, grey stone and basalt
    weathered({0.80f, 0.90f, 1.00f, 0.85f, 0.90f, 0.80f}, 0.95f, 0.16f),  // 12: the fortress, iron grey, wine red and slate
    weathered({0.80f, 0.90f, 1.00f, 0.85f, 0.95f, 0.85f}, 0.95f, 0.16f),  // 13: the last fight, slate and a red carpet
};
constexpr int kFloors = static_cast<int>(std::size(kTones)), kUnknownFloor = 2;
constexpr float kPale = 0.42f, kWhite = 0.95f;  // between these two brightnesses something gets pale
// Here people live and trade: golden brown boards, cream plaster or slate or wine red bricks, and lacquer.
constexpr Tone kHouse = weathered({0.88f, 0.95f, 1.00f, 0.90f, 0.95f, 0.90f}, 0.95f, 0.16f, 1.25f);
// The same colours as on every other day, and white stays white.
constexpr Tone kWinter = weathered({0.85f, 1.05f, 1.00f, 1.00f, 1.00f, 0.85f}, 1.00f, 0);
constexpr Tone kArcade = {{0.92f, 0.90f, 1.00f}, {0.95f, 0.12f, 0.20f}, {0.14f, 0.92f, 0.34f}, {0.12f, 0.12f, 0.95f}, {0.98f, 0.86f, 0.36f}, {0.12f, 0.94f, 0.96f}, {0.98f, 0.14f, 0.90f}, 0.20f};

constexpr Family kFamilies[Matter::kKinds] = {
    {1, 1, 1},              // stone
    {1, 1, 1},              // rock
    {1, 0.90f, 0.80f},      // marble, which is drawn nearly white
    {1, 1, 1},              // glaze
    {1, 1, 1},              // wet stone
    {1, 1, 1},              // plaster
    {0.35f, 1, 0.92f, 1},   // wood: by its warm brown one knows the tables, barrels and shelves of the game, so no cold light takes that away
    {0.35f, 1, 0.88f, 1},   // varnish
    {1, 1.30f, 0.90f, -0.6f},  // cloth, which may sing a little: a blue carpet is blue beside a flame
    {1, 0.82f, 1.06f},      // earth, which has much of the light in it anyway
    {1, 1, 1},              // sand
    {1, 1, 1},              // grass
    {1, 1, 1},              // leaves
    {1, 1, 1},              // roofs
    {1, 1, 1.2f},           // iron, which is drawn as light as stone and has less of the light in it
    {0.7f, 1, 1, 0.4f},     // steel
    {0.5f, 1, 1, 0.85f},    // gold, and copper, which is still copper in green light
    {0.45f, 1, 1.3f, 0.7f},  // clay, also pale blocks, which one has to see
    {0, 1, 1},              // glass
    {0, 1, 1},              // crystal
    {0.6f, 1, 1},           // bone
    {0, 1, 1},              // figures
    {0, 1, 1},              // armour
    {0, 1, 1},              // slime
    {0, 1, 1},              // fire
    {0.7f, 1, 1.25f, 0.5f}, // lamps, without their flames
    {0, 1, 1},              // shade
    {0.7f, 1.75f, 0.32f},   // lacquer, the darkest wood of a room. What makes it bright is what it mirrors
    {0.4f, 1.05f, 1.2f, 0.8f},  // roots
    {1, 1, 1},              // ground
    {-1, 1, 1},             // blades, and that is how the shaders know them (blade_shaders.h)
};

}  // namespace

Tone tone_of(int floor) { return kTones[floor >= 0 && floor < kFloors ? floor : kUnknownFloor]; }
Tone tone_of_a_house() { return kHouse; }
Tone tone_of_the_winter() { return kWinter; }
Tone tone_of_the_arcade() { return kArcade; }
Tone plain_tone() { return kPlain; }

Family family_of(const Tone& tone, Matter::Kind matter) {
    Family family = kFamilies[std::min<int>(matter, Matter::kKinds - 1)];
    if (matter == Matter::kPlaster) family.light *= tone.plaster;
    return family;
}

// The same as in tone_shaders.h
Colour toned(const Tone& tone, const Colour& colour, Matter::Kind matter) { return toned(tone, colour, family_of(tone, matter)); }
Colour toned(const Tone& tone, const Colour& colour, const Family& family) {
    const float low = std::min({colour.red, colour.green, colour.blue});
    const float red = colour.red - low, green = colour.green - low, blue = colour.blue - low;
    const float yellow = std::min(red, green), cyan = std::min(green, blue), magenta = std::min(blue, red);
    Colour all = tone.white * low + tone.red * (red - yellow - magenta) + tone.green * (green - cyan - yellow) +
                 tone.blue * (blue - magenta - cyan) + tone.yellow * yellow + tone.cyan * cyan + tone.magenta * magenta;
    const float grey = 0.30f * all.red + 0.59f * all.green + 0.11f * all.blue;
    const float part = std::clamp((grey - kPale) / (kWhite - kPale), 0.0f, 1.0f), pale = 1 - tone.pale * part * part * (3 - 2 * part);
    all = (Colour{grey, grey, grey} * (1 - family.full) + all * family.full) * (family.light * pale);
    const float much = std::max(family.much, 0.0f) * tone.much;
    return colour * (1 - much) + all * much;
}

Colour warmed(const Tone& tone, const Colour& colour, const Colour& light, Matter::Kind matter) {
    const Family& family = kFamilies[std::min<int>(matter, Matter::kKinds - 1)];
    const auto grey_of = [](const Colour& one) { return 0.30f * one.red + 0.59f * one.green + 0.11f * one.blue; };
    const float warm = std::clamp((light.red - light.blue) / std::max(light.red, 0.01f) * 2.2f - 0.35f, 0.0f, 1.0f);
    const float much = 0.18f * warm * (1 + std::min(family.own, 0.0f)) * std::max(family.much, 0.0f) * tone.much;
    const float most = std::max(colour.green, colour.blue), cool = std::clamp((most - colour.red) / std::max(most, 0.01f) * 1.6f, 0.0f, 1.0f);
    const Colour all = colour * (1 - much * cool) + Colour{1.10f, 1.00f, 0.84f} * (grey_of(colour) * much * cool);
    const float own = std::max(family.own * (1 - warm), -family.own) * tone.much, grey = grey_of(light);
    const auto kept = [&](float part) { return 1 - own + own * grey / std::max(part, 0.02f); };
    return {all.red * kept(light.red), all.green * kept(light.green), all.blue * kept(light.blue)};
}

}  // namespace beyond
