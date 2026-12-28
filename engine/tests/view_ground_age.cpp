// What has come over a floor since somebody laid it: tints and patches of its rock, ridges whose crests shine, dust, rubble, and what has happened at single places
// (view/ground_age.h, view/ground_litter.h, view/ground_styles.h). Without a window.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "ground_room.h"
#include "system_checks.h"
#include "view/ground_age.h"
#include "view/ground_carving.h"
#include "view/ground_litter.h"
#include "view/ground_looks.h"

using namespace beyond;

namespace {

constexpr int kRoom = 24, kFine = 3;
constexpr float kMiddle = kRoom * kTile / 2.0f;

Room prison() {
    Room room(kRoom, kRoom);
    room.lay(Map::kFloor, 1, 1, kRoom - 2, kRoom - 2, 42, 16);
    return room;
}
Room catacomb() {
    Room room(kRoom, kRoom);
    room.lay(Map::kFloor, 1, 1, kRoom - 2, kRoom - 2, 42, 22);
    return room;
}
Room room_of(int floor, int column = 42) {
    Room room(kRoom, kRoom);
    room.lay(Map::kFloor, 1, 1, kRoom - 2, kRoom - 2, column, 4 + 6 * (floor - 1));
    return room;
}

// How a floor is within so many pixels of a place, on average
struct Look {
    double red = 0, green = 0, blue = 0, gloss = 0, high = 0;
    double light() const { return 0.30 * red + 0.59 * green + 0.11 * blue; }
};
Look look_at(const Painted& floor, float x, float y, float around) {
    Look look;
    int count = 0;
    for (int row = static_cast<int>(y - around); row < static_cast<int>(y + around); row++) {
        for (int column = static_cast<int>(x - around); column < static_cast<int>(x + around); column++) {
            const uint8_t* const pixel = &floor.picture.rgba[static_cast<size_t>((row * floor.picture.width + column) * 4)];
            const uint32_t texel = floor.skin.texel(column * kFine + 1, row * kFine + 1);
            look.red += pixel[0], look.green += pixel[1], look.blue += pixel[2], look.gloss += texel & 255, look.high += texel >> 16 & 255;
            count++;
        }
    }
    for (double* const one : {&look.red, &look.green, &look.blue, &look.gloss, &look.high}) *one /= count;
    return look;
}

// Two other colours of the same rock, and none of them lighter or darker than the rest
void test_tints() {
    const Style& style = style_of(Style::kPrison);
    GroundPlace here;
    float most = 0, furthest = 0;
    for (int i = -10; i <= 10; i++) {
        here.stain = static_cast<float>(i) * 0.1f;
        const Paint& before = style.tint.colour;
        float after[] = {before.red, before.green, before.blue};
        stain(here, style.tint, 1, after);
        most = std::max(most, std::fabs(Paint(after[0], after[1], after[2]).light() / before.light() - 1));
        furthest = std::max(furthest, std::fabs(after[0] / after[2] - before.red / before.blue));
    }
    check(most < 0.005f && furthest > 0.05f, "a patch has another hue and is as light as the rest: " + std::to_string(most) + ", " + std::to_string(furthest));

    // Ore runs through rock in thin veins, and between them there is none.
    const Style::Tint& rock = style_of(Style::kRock).tint;
    const auto changed = [&](float at) {
        here.stain = at;
        float after[] = {1, 1, 1};
        stain(here, rock, 1, after);
        return std::fabs(after[0] / after[2] - 1);
    };
    check(rock.veined && changed(0) > 0.05f && changed(0.5f) == 0 && changed(-0.5f) == 0, "rock has veins: " + std::to_string(changed(0)));

    const std::vector<Slab> slabs = lay_slabs(prison().read());
    float mean = 0, warm = 0, spread = 0;
    int whole = 0, sunk = 0;
    for (const Slab& slab : slabs) mean += slab.count > 0 ? slab.colour.red / slab.colour.blue : 0, whole += slab.count > 0, sunk += slab.sunk > 0;
    mean /= static_cast<float>(whole);
    for (const Slab& slab : slabs) {
        if (slab.count > 0) warm += slab.colour.red / slab.colour.blue > mean, spread += square(slab.colour.red / slab.colour.blue - mean);
    }
    spread = std::sqrt(spread / static_cast<float>(whole)) / mean;
    check(spread > 0.02f && spread < 0.20f && warm > 0.2f * static_cast<float>(whole) && warm < 0.8f * static_cast<float>(whole), "every stone has a little of its own: " + std::to_string(spread));
    check(sunk > 0 && sunk < whole / 8, "a few have sunk: " + std::to_string(sunk) + " of " + std::to_string(whole));

    // A stone with a colour of its own may lie in a patch of the same one. Even then it is no more than that colour, or it looks like something to step on.
    for (int kind = 0; kind < Style::kKinds; kind++) {
        const Style::Tint& tint = style_of(kind).tint;
        check(tint.apart + tint.stained < 1.001f, "no stone of kind " + std::to_string(kind) + " goes beyond the colours of its rock");
    }
}

// All of them run one way, and what shines is short, on their crests and in few places.
void test_ridges() {
    const Grit grit;
    double along = 0, across = 0;
    for (int y = 0; y < Grit::kSide; y++) {
        for (int x = 0; x < Grit::kSide; x++) {
            const float here = *grit.row(Grit::kGrain, x, y);
            along += std::fabs(*grit.row(Grit::kGrain, x + 3, y) - here), across += std::fabs(*grit.row(Grit::kGrain, x, y + 3) - here);
        }
    }
    check(across > 1.8 * along, "the grain of rock runs one way: " + std::to_string(across / along));

    // What the skin says: that a texel shines, and right below the beginning of metal that it is a ridge, for which the shader has a rule of its own (kShining).
    struct Counted {
        int all = 0, bright = 0, ridges = 0, both = 0;
    };
    const auto count = [](const Painted& floor) {
        Counted counted;
        for (int y = 3 * kTile * kFine; y < (kRoom - 3) * kTile * kFine; y++) {
            for (int x = 3 * kTile * kFine; x < (kRoom - 3) * kTile * kFine; x++) {
                const uint32_t texel = floor.skin.texel(x, y);
                const float green = static_cast<float>(texel >> 8 & 255) / 255;
                const bool is_bright = (static_cast<float>(texel & 255) / 255 - 0.6f) * 2.5f > 0.40f, is_ridge = green > 0.49f && green < 0.55f;
                counted.all++, counted.bright += is_bright, counted.ridges += is_ridge, counted.both += is_bright && is_ridge;
            }
        }
        return counted;
    };
    const Counted rough = count(paint(prison().read(), kFine)), polished = count(paint(room_of(1).read(), kFine)), wet = count(paint(room_of(5).read(), kFine));
    const double part = static_cast<double>(rough.bright) / rough.all;
    check(part > 0.01 && part < 0.12, "a few crests shine, and nothing else: " + std::to_string(part));
    check(rough.both == rough.bright && rough.ridges < rough.all / 5, "and all that shines there is a ridge: " + std::to_string(rough.both) + " of " + std::to_string(rough.bright) + ", and " + std::to_string(rough.ridges));
    check(polished.ridges == 0 && polished.bright > polished.all / 2 && wet.ridges == 0, "a polished floor and one of silt have none: " + std::to_string(polished.ridges) + ", " + std::to_string(wet.ridges));
}

// More of it at the walls, least on the way from door to door, and whoever asks for a tile gets what is painted there
void test_dust() {
    const Grit grit;
    GroundPainter painter(catacomb().read(), grit, kFine, false);
    check(painter.dust().empty(), "nobody knows of dust before it paints");
    while (painter.step()) {}
    const std::vector<uint8_t> dust = painter.dust();
    const auto at = [&](int column, int row) { return static_cast<int>(dust[static_cast<size_t>(row * kRoom + column)]); };
    int corner = 0, middle = 0;
    for (int i = 0; i < 16; i++) corner += at(1 + i % 4, 1 + i / 4), middle += at(kRoom / 2 - 2 + i % 4, kRoom / 2 - 2 + i / 4);
    check(dust.size() == static_cast<size_t>(kRoom * kRoom) && at(0, 0) == 0, "dust lies on every tile of the floor and on none of a wall");
    check(2 * corner > 3 * middle, "in the corners half as much again as where one walks: " + std::to_string(corner / 16) + " and " + std::to_string(middle / 16));

    // It fills what lies low, and what stands out looks out of it.
    const auto covered = [](float high, float fire, float near = 2, float dry = 0) {
        GroundPlace here;
        here.dust = 0.4f, here.fire = fire, here.near = near;
        GroundTexel texel;
        texel.paint(0x604030, 1), texel.high = high;
        Style::Dust kind;
        kind.colour = 0x606060, kind.dry = dry, kind.veil = 0.5f;
        lay_dust(here, kind, false, texel);
        return texel.blue / texel.red - 0.5f;  // 0.5 if all of it is dust
    };
    check(covered(-0.6f, -40) > 0.35f && covered(-0.2f, -40) < 0.7f * covered(-0.6f, -40) && covered(0.3f, -40) == 0,
          "a joint is full of it before any lies on a stone: " + std::to_string(covered(-0.6f, -40)) + ", " + std::to_string(covered(-0.2f, -40)));
    check(covered(-0.6f, -5) == 0, "beside lava it has burnt away");
    check(covered(-0.6f, -40, 0) == 0, "and nobody lays any below a wall");
    const float on = covered(0.3f, -40, 2, 1), in = covered(-0.6f, -40, 2, 1);
    check(in > 0.05f && on > 1.8f * in, "where the hollows are damp it lies on what stands out, and in them is only a film: " + std::to_string(on) + ", " + std::to_string(in));

    const Style::Dust& prison = style_of(Style::kPrison).dust;
    check(prison.at(0, 0, 0) > 0.4f && prison.at(12, 1, 0) == 0, "in the prison it is only at the foot of the walls");
}

// Where there is little of it, dust takes the colour of the stone and none of its light, so that a floor stays as bright and nearly as green as it is.
void test_film() {
    const auto light = [](const float* channels) { return 0.30f * channels[0] + 0.59f * channels[1] + 0.11f * channels[2]; };
    const float stone[3] = {62, 84, 58};
    const auto below = [&](float dust, float bare) {
        std::vector<float> channels(stone, stone + 3);
        lay_film(dust, style_of(Style::kWoven).dust.colour, bare, channels.data());
        return channels;
    };
    const std::vector<float> film = below(0.3f, 1);
    check(std::fabs(light(film.data()) - light(stone)) < 0.05f && film[0] > stone[0] + 1 && film[1] < stone[1] - 1, "a film of dust is greyer than the stone, and as light: " + std::to_string(film[0]) + ", " + std::to_string(film[1]));
    check(below(0.03f, 1)[0] == stone[0] && below(0.3f, 0)[0] == stone[0], "where there is hardly any, or something else lies on the stone, nothing changes");

    // On greens like those in which the game draws it: on orange stones any dust would be another colour.
    const TilePictures sheet = draw_sheet([](int x, int y) { return x % 5 == 0 || y % 5 == 0 ? 0x2c3c2eu : 0x5a7460u; });
    const auto mean = [&](bool is_swept, int part) {
        GroundPlan plan = catacomb().read(false, true, sheet);
        plan.is_swept = is_swept;
        const Painted floor = paint(plan, kFine);
        double sum = 0;
        for (int y = kTile; y < (kRoom - 1) * kTile; y++) {
            for (int x = kTile; x < (kRoom - 1) * kTile; x++) sum += floor.picture.rgba[static_cast<size_t>((y * floor.picture.width + x) * 4 + part)];
        }
        return sum / ((kRoom - 2) * (kRoom - 2) * kTile * kTile);
    };
    float bare[3], dusty[3];
    for (int part = 0; part < 3; part++) bare[part] = static_cast<float>(mean(true, part)), dusty[part] = static_cast<float>(mean(false, part));
    const auto green = [](const float* channels) { return std::hypot(channels[1] - channels[0], channels[1] - channels[2]); };
    const float brighter = light(dusty) / light(bare), greener = green(dusty) / green(bare);
    check(brighter > 0.97f && brighter < 1.10f && greener < 0.95f && greener > 0.55f, "with all its dust a room is about as bright and still green: " + std::to_string(brighter) + ", " + std::to_string(greener));
}

// Each plate of a carved floor is a stone of its own, and what a wall has lost lies at its foot.
void test_plates() {
    const GroundPlan plan = catacomb().read();
    const Style& style = style_of(Style::kWoven);
    GroundCarving carving(plan, style, 0, kFine);
    for (int row = 0; row < 16; row++) carving.prepare(row);
    float least = 9, most = 0;
    bool is_one = true, is_level = true;
    for (int number = 0; number < 60; number++) {
        GroundPlace here;
        here.column = 16 + number % 10 * 16 + 7, here.row = 16 + number / 10 * 16 + 10, here.right = here.below = 1;
        const auto plate = [&]() -> const GroundCarving::Plate& { return carving.plate_of(here, carving.at(here)); };
        const GroundCarving::Plate& middle = plate();
        const float hue = middle.kin.red / middle.kin.blue;
        least = std::min(least, hue), most = std::max(most, hue);
        is_level = is_level && std::fabs((style.tint.colour * middle.kin).light() / style.tint.colour.light() - 1) < 0.005f && std::hypot(middle.across, middle.down) < 0.05f;
        const int column = here.column, row = here.row;
        for (const auto& [right, down] : {std::pair(1, 0), std::pair(-1, 1), std::pair(0, -1)}) here.column = column + right, here.row = row + down, is_one = is_one && &plate() == &middle;
    }
    check(most > 1.1f * least && most < 1.6f * least && is_level, "no two plates have quite the same hue, and all are equally light: " + std::to_string(most / least));
    check(is_one, "and all of a plate has the same");

    const GroundUse use(plan);
    int near = 0, far = 0;
    bool is_dull = true;
    for (const GroundPiece& piece : scatter(plan, use)) {
        if (piece.what != Style::kChip || piece.half > 1.2f) continue;
        (use.near()[use.node(piece.x, piece.y)] < 13 ? near : far)++;
        is_dull = is_dull && piece.colour.light() < 1.18f * style.tint.colour.light();
    }
    check(near > 25 && near < 160 && far * 8 < near && is_dull, "crumbs at the foot of the walls, and none looks like a bone: " + std::to_string(near) + ", and " + std::to_string(far) + " elsewhere");
}

// A bright stone that takes on another colour may not get brighter than white: from there on a byte begins at black again.
void test_bright_ones() {
    const TilePictures sheet = draw_sheet([](int x, int y) { return x % kPattern == 0 || y % kPattern == 0 ? 0x303848u : 0xb8c8ffu; });
    for (const int floor : {8, 9}) {
        const Painted all = paint(room_of(floor).read(false, true, sheet), kFine);
        int dark = 0;
        for (int row = 2 * kTile; row < (kRoom - 2) * kTile; row++) {
            for (int column = 2 * kTile; column < (kRoom - 2) * kTile; column++) {
                const uint8_t* const pixel = &all.picture.rgba[static_cast<size_t>((row * kRoom * kTile + column) * 4)];
                dark += pixel[2] + 60 < pixel[1];
            }
        }
        check(dark == 0, "no pixel of a pale blue floor is yellow: " + std::to_string(dark));
    }
}

// Where the earth has moved a few have broken in two. None may look like something that one could blow up or take, and none is of another rock.
void test_single_ones() {
    int broad = 0, halved = 0;
    bool is_slight = true;
    for (const Slab& slab : lay_slabs(room_of(7, 46).read())) {
        if (slab.count == 0 || slab.broad < 1) continue;
        broad++, halved += slab.halves > 0;
        is_slight = is_slight && slab.halves < 0.5f && (slab.halves == 0 || slab.is_cracked);
    }
    check(broad > 60 && halved > broad / 40 && halved < broad / 5 && is_slight, "a few have broken in two: " + std::to_string(halved) + " of " + std::to_string(broad));

    const TilePictures sheet = draw_sheet([](int x, int y) { return x % kPattern == 0 || y % kPattern == 0 ? 0x17171du : 0x4a4c5cu; });
    int all = 0, odd = 0;
    for (const Slab& slab : lay_slabs(room_of(11).read(false, true, sheet))) {
        if (slab.count == 0) continue;
        all++, odd += slab.colour.red > 1.1f * slab.colour.blue;
    }
    check(all > 60 && odd == 0, "none is red, or it would look like blood: " + std::to_string(odd) + " of " + std::to_string(all));
}

// The game's bones are white on every floor, whatever colour its stone has taken on.
void test_bones() {
    for (const int floor : {3, 4, 5, 9}) {
        GroundPlan plan = room_of(floor).read();
        plan.upon.assign(plan.grounds.size(), 0);
        for (int row = 3 * kTile; row < (kRoom - 3) * kTile; row++) {
            for (int column = 3 * kTile; column < (kRoom - 3) * kTile; column++) plan.upon[static_cast<size_t>(row * plan.width() + column)] = 0xffe4f0f4;
        }
        const Painted all = paint(plan, kFine);
        double least = 9, most = 0;
        for (int row = 4 * kTile; row < (kRoom - 4) * kTile; row++) {
            for (int column = 4 * kTile; column < (kRoom - 4) * kTile; column++) {
                const uint8_t* const pixel = &all.picture.rgba[static_cast<size_t>((row * kRoom * kTile + column) * 4)];
                const double hue = pixel[0] / static_cast<double>(std::max<int>(pixel[2], 1));
                least = std::min(least, hue), most = std::max(most, hue);
            }
        }
        check(most < 1.08 * least, "bones on floor " + std::to_string(floor) + " have no patches: " + std::to_string(least) + " to " + std::to_string(most));
    }
}

// Of stones that somebody has laid by hand one in five or six stands higher than those around it, lies lower or leans by itself. The waves of the ground carry all of them alike.
void test_astray() {
    for (const int floor : {3, 8}) {
        const GroundPlan plan = room_of(floor).read();
        const Style::Laying& laying = style_of(plan.ground(60, 60)).laying;
        const std::vector<Slab> slabs = lay_slabs(plan);
        int whole = 0, higher = 0, leaning = 0;
        for (const Slab& slab : slabs) {
            if (slab.count == 0 || slab.broad <= 0.6f || slab.sunk > 0) continue;
            float sum = 0, beside = 0;
            for (const Slab& other : slabs) {
                if (&other != &slab && other.count > 0 && other.sunk <= 0 && std::hypot(other.x - slab.x, other.y - slab.y) < 16) sum += other.lift, beside++;
            }
            if (beside < 4) continue;
            whole++;
            if (std::fabs(slab.lift - sum / beside) > laying.lift + 0.12f) higher++;
            else if (std::hypot(slab.tilt_across, slab.tilt_down) > 1.42f * laying.tilt + 0.025f) leaning++;
        }
        check(higher > whole / 25 && leaning > whole / 60 && higher + leaning < whole / 3, "single stones of floor " + std::to_string(floor) + " stand out: " + std::to_string(higher) + " are higher or lower and " + std::to_string(leaning) + " lean, of " + std::to_string(whole));
    }
}

// Far from a lamp only light from above shows how high something is. On a floor of cobbles what faces the upper left has more of it in the full quality, too, and a polished floor stays level.
void test_from_above() {
    const Grit grit;
    const auto more = [&](int floor) {
        const Painted painted = paint(room_of(floor).read(), kFine);
        double sums[2] = {};
        int counts[2] = {};
        for (int y = 4 * kTile * kFine; y < (kRoom - 4) * kTile * kFine; y++) {
            for (int x = 4 * kTile * kFine; x < (kRoom - 4) * kTile * kFine; x++) {
                const auto high = [&](int right, int down) { return static_cast<int>(painted.skin.texel(x + right, y + down) >> 16 & 255); };
                const int rises = high(1, 0) - high(-1, 0) + high(0, 1) - high(0, -1);
                if (std::abs(rises) < 12) continue;
                const uint8_t* const pixel = &painted.picture.rgba[static_cast<size_t>((y / kFine * painted.picture.width + x / kFine) * 4)];
                const bool is_above = rises > 0;
                sums[is_above] += (0.30 * pixel[0] + 0.59 * pixel[1] + 0.11 * pixel[2]) * static_cast<double>(painted.skin.texel(x, y) >> 24), counts[is_above]++;
            }
        }
        return sums[1] / std::max(counts[1], 1) / std::max(sums[0] / std::max(counts[0], 1), 1.0);
    };
    const double cobbles = more(3), flat = more(8), polished = more(1);
    check(cobbles > 1.08 && flat > 1.08 && cobbles < 1.8 && flat < 1.8, "what faces the upper left is lighter: " + std::to_string(cobbles) + ", " + std::to_string(flat));
    check(polished == 0, "and a polished floor has no slopes that it could show: " + std::to_string(polished));
}

// Bits of stone lie in its joints, but none where people walk, and they are no lighter than the stones.
void test_bits() {
    const Grit grit;
    const GroundPlan plan = prison().read();
    const GroundLooks looks(plan, grit, kFine);
    const auto count = [&](float walked) {
        int bits = 0;
        float lightest = 0;
        for (int i = 0; i < 6000; i++) {
            GroundPlace here;
            here.x = 200 + i % 100, here.y = 200 + i / 100, here.column = here.x / kFine, here.row = here.y / kFine, here.right = here.x % kFine, here.below = here.y % kFine;
            here.at_x = here.far_x = (static_cast<float>(here.x) + 0.5f) / kFine, here.at_y = here.far_y = (static_cast<float>(here.y) + 0.5f) / kFine;
            here.near = 60, here.walked = walked;
            const GroundTexel texel = looks.shade(here, -0.6f, nullptr, Style::kPrison);
            if (std::fabs(texel.gloss - 0.12f) > 0.0001f) continue;
            bits++, lightest = std::max(lightest, 0.30f * texel.red + 0.59f * texel.green + 0.11f * texel.blue);
        }
        return std::pair{bits, lightest};
    };
    const auto [some, light] = count(0);
    const int none = count(0.5f).first;
    check(some > 60 && some < 1500 && none == 0, "bits of stone in the joints: " + std::to_string(some) + " texels, and " + std::to_string(none) + " where people walk");
    check(light < style_of(Style::kPrison).tint.colour.light(), "none of them looks like something to pick up");
}

// A floor that mirrors is level and swept, and all of its own are the tints of its slabs. Only on the tiles of the fortress nobody wipes away the soot of torches.
void test_halls() {
    bool is_level = true, is_tinted = true;
    for (int kind = 0; kind < Style::kCloths; kind++) {
        const Style& style = style_of(kind);
        if (style.carries.things > 0) {
            is_level = is_level && style.laying.tilt == 0 && style.laying.lift == 0 && style.laying.sunk == 0 && style.laying.astray == 0 && style.shape.ridges == 0 && style.tint.stained == 0 && !style.dust.any() && style.rubble == 0 && style.crumbs == 0;
        }
        if (kind == Style::kCastle || kind == Style::kRose || kind == Style::kMarble) is_tinted = is_tinted && style.tint.apart > 0;
        const bool is_fortress = kind == Style::kMarble || kind == Style::kInlaid;
        check((style.sooty > 0) == is_fortress, "soot below torches on the ground " + std::to_string(kind));
    }
    check(is_level && is_tinted, "what mirrors has no lean, no patches and no dust");
    check(room_of(12).read().sooty() > 0 && room_of(3).read().sooty() == 0, "a plan knows whether soot stays on it");
}

// Whoever sells something keeps the floor clean, but nobody pulls out roots.
void test_shop() {
    const Grit grit;
    for (const int floor : {3, 4, 5, 8, 10}) {
        GroundPlan plan = room_of(floor, floor == 10 ? 44 : 42).read();
        const GroundUse use(plan);
        const auto small = [&]() {
            const std::vector<GroundPiece> pieces = scatter(plan, use);
            return std::count_if(pieces.begin(), pieces.end(), [](const GroundPiece& piece) { return piece.what != Style::kRoot; });
        };
        const auto before = small();
        plan.is_swept = true;
        const auto after = small();
        GroundPainter painter(plan, grit, 2, true);
        while (painter.step()) {}
        const std::vector<uint8_t> dust = painter.dust();
        check(before > 5 && after == 0 && std::none_of(dust.begin(), dust.end(), [](uint8_t much) { return much > 0; }),
              "a shop on floor " + std::to_string(floor) + " is swept: " + std::to_string(before) + ", " + std::to_string(after));
    }
}

// Water lies on the long waves of silt, and creeps up the tiles that stand out of it. Where it ended in a step there would be a black line like a crack.
void test_puddles() {
    const auto steps = [](int column) {
        const Painted floor = paint(room_of(5, column).read(), kFine);
        const float each = 2.2f * GroundPainter::kBump / static_cast<float>(kFine) / 255;
        int edges = 0;
        float most = 0;
        for (int y = 2 * kTile * kFine; y < (kRoom - 2) * kTile * kFine; y++) {
            for (int x = 2 * kTile * kFine; x < (kRoom - 2) * kTile * kFine; x++) {
                const uint32_t here = floor.skin.texel(x, y), beside = floor.skin.texel(x + 1, y);
                if ((here & 255) < 225 || (beside & 255) > 215) continue;  // the last texel of the water
                edges++, most = std::max(most, std::fabs(static_cast<float>(here >> 16 & 255) - static_cast<float>(beside >> 16 & 255)) * each);
            }
        }
        return std::pair(edges, most);
    };
    for (const int column : {42, 46}) {
        const auto [edges, most] = steps(column);
        check(edges > 20 && most < 0.30f, "no step at the edge of a puddle: " + std::to_string(most) + " at one of " + std::to_string(edges));
    }

    const Grit grit;
    for (const int column : {42, 46}) {
        const GroundPlan plan = room_of(9, column).read();
        GroundLooks looks(plan, grit, kFine);
        looks.read(0, plan.height());
        // Of a tile and of the joint beside it, how much its height and its shine differ between dry and wet, and the largest step on the way
        const auto wet = [&](const Slab& slab, bool is_joint) {
            GroundPlace here;
            here.at_x = slab.x, here.at_y = slab.y, here.near = 30;
            here.column = static_cast<int>(slab.x), here.row = static_cast<int>(slab.y), here.x = here.column * kFine + 1, here.y = here.row * kFine + 1, here.right = here.below = 1;
            GroundTexel dry, now;
            float step = 0;
            for (int i = 0; i < 200; i++) {
                here.hollow = 0.01f * static_cast<float>(i) - 0.5f;
                const GroundTexel texel = looks.shade(here, is_joint ? -0.6f : 3.0f, is_joint ? nullptr : &slab, slab.ground);
                if (i > 0) step = std::max(step, std::fabs(texel.high - now.high));
                now = texel, dry = i > 0 ? dry : texel;
            }
            return std::array<float, 3>{std::fabs(now.high - dry.high), now.gloss - dry.gloss, step};
        };
        float tile = 0, joint = 1, step = 0;
        int tiles = 0;
        for (const Slab& slab : lay_slabs(plan)) {
            if (slab.count == 0 || slab.broad < 1 || style_of(slab.ground).pools <= 0) continue;
            const auto on = wet(slab, false), beside = wet(slab, true);
            tiles++, tile = std::max({tile, on[0], std::fabs(on[1])}), joint = std::min(joint, beside[1]), step = std::max(step, beside[2]);
        }
        check(tiles > 20 && tile < 0.02f, "nothing stands on a glaze, or it would have a shore: " + std::to_string(tile));
        check(joint > 0.10f && step < 0.12f, "but the joints around it are wet: " + std::to_string(joint) + ", with steps of " + std::to_string(step));
    }
}

// Sand that has been blown over the slabs of floor 7 lies over all of them alike. One that has sunk and is full of it by itself would be a plate to step on. On top it
// is thin and ends softly: with a sharp edge full of fingers it looks as if somebody had spilled it.
void test_blown_sand() {
    const Grit grit;
    const GroundPlan plan = room_of(7, 46).read();
    GroundLooks looks(plan, grit, kFine);
    looks.read(0, plan.height());
    int covered = 0;
    float most = 0, step = 0, uneven = 0, thick = 0, joint = 0;
    for (const Slab& slab : lay_slabs(plan)) {
        if (slab.count == 0 || slab.broad < 1) continue;
        GroundPlace here;
        here.at_x = slab.x, here.at_y = slab.y, here.near = 10;
        here.column = static_cast<int>(slab.x), here.row = static_cast<int>(slab.y), here.x = here.column * kFine + 1, here.y = here.row * kFine + 1, here.right = here.below = 1;
        const uint8_t kind = plan.ground(here.column, here.row);
        const auto lies = [&](const Slab& on, float edge) { return 1 - looks.shade(here, edge, &on, kind).bare; };
        Slab sunk = slab;
        sunk.lift -= 0.8f;
        float before = 0;
        for (int i = 0; i < 40; i++) {
            here.blotch = 0.05f * static_cast<float>(i);
            const float on = lies(slab, 3), in = lies(sunk, 3);
            covered += on > 0.3f, thick = std::max(thick, on), most = std::max(most, std::fabs(in - on));
            step = i > 0 ? std::max(step, std::fabs(on - before)) : 0, before = on;
            here.wide = here.rough = 1;
            uneven = std::max(uneven, std::fabs(lies(slab, 3) - on));
            here.wide = here.rough = 0;
        }
        joint = std::max(joint, lies(slab, -0.6f));
    }
    check(covered > 20 && most < 0.05f, "one that has sunk has no more sand than the others: " + std::to_string(most) + ", with " + std::to_string(covered) + " places covered");
    check(thick < 0.92f && joint > thick, "on top of them it is thinner than between them: " + std::to_string(thick) + ", " + std::to_string(joint));
    check(step < 0.10f && uneven < 0.05f, "and ends softly, without any fingers: " + std::to_string(step) + ", " + std::to_string(uneven));
}

// It keeps away from whatever one has to see, and is no lighter than the stones.
void test_rubble() {
    constexpr float kFree = 12;
    int chips = 0;
    bool is_free = true, is_calm = true;
    for (const int number : {7, 8, 9, 10}) {
        Room room = prison();
        for (int i = 0; i < 16; i++) room.at(Map::kFloor, 5 + i % 4, 14 + i / 4) = 0;  // a hole
        GroundPlan plan = read_ground(Sheet(), pictures(), room.tiles(), room.cells, true, number);
        plan.goals.push_back({5 * kRoom + 16});
        const GroundUse use(plan);
        const float bright = style_of(Style::kPrison).tint.colour.light();
        for (const GroundPiece& piece : scatter(plan, use)) {
            if (piece.what != Style::kChip) continue;
            chips++;
            is_free = is_free && std::hypot(std::max(std::fabs(piece.x - 7 * kTile) - 2 * kTile, 0.0f), std::max(std::fabs(piece.y - 16 * kTile) - 2 * kTile, 0.0f)) > kFree - 1 &&
                      std::hypot(piece.x - 16.5f * kTile, piece.y - 5.5f * kTile) > kFree && use.walked()[use.node(piece.x, piece.y)] <= 0.35f;
            is_calm = is_calm && piece.colour.light() > 0.84f * bright && piece.colour.light() < 1.16f * bright && piece.half < 2;
        }
    }
    check(chips > 12 && chips < 160, "a few chips lie in every room: " + std::to_string(chips) + " in four");
    check(is_free, "none beside a hole, on the way or before a chest");
    check(is_calm, "and they are small and as light as the stones");

    // The game's own bones and its blood lie there alone.
    bool is_alone = true, is_there = false;
    for (int number = 1; number < 24; number++) {
        GroundPlan plan = read_ground(Sheet(), pictures(), prison().tiles(), prison().cells, true, number);
        check(plan.lies_at(20, 20) == 0, "nothing lies on a floor without blood or bones");
        plan.upon.assign(plan.grounds.size(), 0);
        const auto lies = [](float x, float y) { return x >= 24 && x < 48 && y >= 24 && y < 48; };
        const auto count = [&]() {
            const std::vector<GroundPiece> pieces = scatter(plan, GroundUse(plan));
            return std::count_if(pieces.begin(), pieces.end(), [&](const GroundPiece& piece) { return piece.what == Style::kChip && lies(piece.x, piece.y); });
        };
        is_there = is_there || count() > 0;
        for (int at = 0; at < 24 * 24; at++) plan.upon[static_cast<size_t>((24 + at / 24) * plan.width() + 24 + at % 24)] = 0xff202080;
        is_alone = is_alone && count() == 0;
    }
    check(is_there && is_alone, "no chip lies on the game's own bones");
}

// Whoever builds a floor says what has happened, and that is seen there and nowhere else.
void test_traces() {
    const GroundPlan plain = prison().read();
    const Painted before = paint(plain, kFine);
    constexpr float kRadius = 20;
    const auto with = [&](GroundTrace::Kind kind, float much = 1) {
        GroundPlan plan = plain;
        plan.traces.push_back({kind, kMiddle, 6.5f * kTile, kRadius, much});
        return paint(plan, kFine);
    };
    const auto at = [&](const Painted& floor) { return look_at(floor, kMiddle, 6.5f * kTile, 5); };
    const Look dry = at(before), wet = at(with(GroundTrace::kWet)), soot = at(with(GroundTrace::kSoot)), sand = at(with(GroundTrace::kSand)), dust = at(with(GroundTrace::kDust));
    check(wet.light() < 0.90 * dry.light() && wet.light() > 0.55 * dry.light() && wet.gloss > dry.gloss + 25, "wet stone is darker and shines: " + std::to_string(wet.light() / dry.light()));
    // Water in a few deep spots of a joint would be a row of bright dots around it.
    const auto dots = [](const Painted& floor) {
        const auto shines = [&](int x, int y) { return (static_cast<float>(floor.skin.texel(x, y) & 255) / 255 - 0.6f) * 2.5f > 0.70f; };
        int count = 0;
        for (int y = kFine; y < (kRoom * kTile - 1) * kFine; y++) {
            for (int x = kFine; x < (kRoom * kTile - 1) * kFine; x++) {
                if (!shines(x, y)) continue;
                int beside = 0;
                for (int next = 0; next < 9; next++) beside += next != 4 && shines(x + next % 3 - 1, y + next / 3 - 1);
                count += beside < 4;
            }
        }
        return count;
    };
    const int more = dots(with(GroundTrace::kWet)) - dots(before);
    check(more < 30, "its rim is damp and does not glitter: " + std::to_string(more));
    check(soot.light() < 0.65 * dry.light() && soot.gloss <= dry.gloss, "soot is black and dull: " + std::to_string(soot.light() / dry.light()));
    const Paint& dune = style_of(Style::kDunes).earth.light;
    check(sand.high > dry.high + 5 && std::fabs(sand.green / sand.red - dune.green / dune.red) < 0.05 && sand.gloss < dry.gloss, "sand lies over the joints: " + std::to_string(sand.high - dry.high));
    check(dust.high > dry.high && dust.light() > dry.light() && dust.gloss < dry.gloss, "and so does dust: " + std::to_string(dust.light() / dry.light()));
    const Look little = at(with(GroundTrace::kSoot, 0.4f));
    check(little.light() > soot.light() && little.light() < dry.light(), "less of it is less");

    bool stays = true, same = true;
    const Painted once = with(GroundTrace::kSoot), twice = with(GroundTrace::kSoot);
    for (int at_y = 0; at_y < kRoom * kTile; at_y++) {
        for (int at_x = 0; at_x < kRoom * kTile; at_x++) {
            const size_t pixel = static_cast<size_t>((at_y * kRoom * kTile + at_x) * 4);
            same = same && std::equal(&once.picture.rgba[pixel], &once.picture.rgba[pixel] + 4, &twice.picture.rgba[pixel]);
            if (std::hypot(static_cast<float>(at_x) - kMiddle, static_cast<float>(at_y) - 6.5f * kTile) < 1.6f * kRadius) continue;
            stays = stays && std::equal(&once.picture.rgba[pixel], &once.picture.rgba[pixel] + 4, &before.picture.rgba[pixel]);
        }
    }
    check(stays && same, "nothing changes further away, and it is the same every time");

    for (const GroundTrace::Kind kind : {GroundTrace::kLeaves, GroundTrace::kRubble}) {
        GroundPlan plan = plain;
        const GroundUse use(plan);
        const auto count = [&]() {
            const Style::What what = kind == GroundTrace::kLeaves ? Style::kLeaf : Style::kChip;
            const std::vector<GroundPiece> pieces = scatter(plan, use);
            return std::count_if(pieces.begin(), pieces.end(), [&](const GroundPiece& piece) { return piece.what == what && std::hypot(piece.x - 5.0f * kTile, piece.y - 5.0f * kTile) < 13; });
        };
        const auto none = count();
        plan.traces.push_back({kind, 5.0f * kTile, 5.0f * kTile, 12, 1});
        const auto some = count();
        check(some > none + 4 && some < none + 40, std::string(kind == GroundTrace::kLeaves ? "leaves" : "rubble") + " in pieces: " + std::to_string(some - none));
    }

    // However many there are at one place, the first ones count, and what lies about in pieces takes nobody's place among them.
    GroundPlan crowded = plain;
    for (const GroundTrace::Kind kind : {GroundTrace::kRubble, GroundTrace::kSoot}) {
        for (int i = 0; i < 40; i++) crowded.traces.push_back({kind, kMiddle, 6.5f * kTile, kRadius, kind == GroundTrace::kSoot ? 0.2f : 0.01f});
    }
    const Look black = at(paint(crowded, kFine));
    check(black.light() < 0.5 * little.light(), "many of them lie over each other: " + std::to_string(black.light() / dry.light()));
}

}  // namespace

int main() {
    test_tints();
    test_ridges();
    test_dust();
    test_film();
    test_plates();
    test_bright_ones();
    test_single_ones();
    test_bones();
    test_astray();
    test_from_above();
    test_bits();
    test_halls();
    test_shop();
    test_puddles();
    test_blown_sand();
    test_rubble();
    test_traces();
    return result();
}
