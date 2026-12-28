// The pillars before the walls of dungeons (pilasters.h). Several kinds of dungeon share a form, each in the tones of its own drawing.
#include <algorithm>
#include <cmath>

#include "view/carvings.h"
#include "view/paint_box.h"
#include "view/pilasters.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Slice = Modeller::Slice;

constexpr double kMiddle = 8, kPi = 3.14159265358979323846;
constexpr double kTop = Pilaster::kHead, kSlope = 16;  // walls lean by less than that

struct Tone { double column, row; };
struct Tones {
    Paint dark, shade, mid, light, bright;
    Paint edge;   // of its head: the ledge of the wall, which goes around it,
    Paint rim;    // the top of that, as pale as the line that the game draws around it,
    Paint field;  // and in that what the game cuts open there: the top of the wall. No light gets there
    Paint back;   // of a shaft behind a carving
};

// --- Plans -----------------------------------------------------------------------------------------------------------

// Those of a pillar that goes into the wall end at its sides, and the others go all around.
Outline round_plan(int pieces, bool whole) {
    Outline plan;
    for (int i = 0; i <= pieces * (1 + whole); i++) plan.push_back({-std::cos(kPi * i / pieces), std::sin(kPi * i / pieces)});
    return plan;
}

// Its edges are worn round.
Outline edged_plan(bool fine, bool whole) {
    Outline corners{{-1, 0}, {-1, 0.62}, {-0.52, 1}, {0.52, 1}, {1, 0.62}, {1, 0}};
    if (whole) corners = {{-1, 0}, {-1, 0.5}, {-0.5, 1}, {0.5, 1}, {1, 0.5}, {1, -0.5}, {0.5, -1}, {-0.5, -1}, {-1, -0.5}, {-1, 0}};
    if (!fine) return corners;
    Outline plan{corners.front()};
    for (size_t i = 1; i + 1 < corners.size(); i++) {
        constexpr double kWorn = 0.16;
        const Dot &before = corners[i - 1], &here = corners[i], &after = corners[i + 1];
        plan.push_back({here.x + (before.x - here.x) * kWorn, here.y + (before.y - here.y) * kWorn});
        plan.push_back({here.x + (after.x - here.x) * kWorn, here.y + (after.y - here.y) * kWorn});
    }
    plan.push_back(corners.back());
    return plan;
}

// Hollows all around, with sharp edges between them
Outline fluted_plan(bool fine, int flutes, double deep, bool whole) {
    const int pieces = fine ? 3 : 2;
    Outline plan;
    for (int i = 0; i <= flutes * pieces * (1 + whole); i++) {
        const double angle = kPi * i / (flutes * pieces), out = 1 - deep * std::sin(kPi * (i % pieces) / pieces);
        plan.push_back({-std::cos(angle) * out, std::sin(angle) * out});
    }
    return plan;
}

// --- Parts -----------------------------------------------------------------------------------------------------------

// A pillar that stands free is slimmer, because one sees all of it.
struct Builder {
    Modeller& to;
    const Tones& tones;
    const PilasterPlace& place;
    const bool whole = place.stand == PilasterPlace::kUpright;
    // So far is its middle before the foot of the wall. Where one walks along that, it stands further back, and its foot ends where the floor begins.
    // Where rock falls away in a slope it stands in that, halfway up, and only what is above `foot` looks out.
    const bool sunk = whole && place.lean > kSlope;
    const double size = whole ? 0.80 : 1, before = sunk ? -place.lean * 0.6 : whole ? -6.2 : 0, foot = sunk ? kTop * (-before - 6) / place.lean : 0;
    const Outline round = round_plan(to.is_fine() ? 12 : 6, whole), edged = edged_plan(to.is_fine(), whole);

    Vector at(double aside, double out, double z) const { return {kMiddle + aside * size, before + out * size, z}; }
    void body(const Outline& plan, std::initializer_list<Slice> slices, const Paint& paint) const {
        std::vector<Slice> all;
        for (Slice slice : slices) {
            slice.wide *= size, slice.deep *= size;
            if (!all.empty() && all.back().z < foot) {
                const Slice& below = all.back();
                const double part = std::clamp((foot - below.z) / std::max(slice.z - below.z, 1e-6), 0.0, 1.0);
                all.back() = {std::min(foot, slice.z), below.wide + (slice.wide - below.wide) * part, below.deep + (slice.deep - below.deep) * part};
            }
            if (all.empty() || slice.z > foot) all.push_back(slice);
        }
        if (all.back().z > foot) to.pillar(kMiddle, before, plan, all, paint);
    }
    // A ring with round edges, from one height to another
    void ring(double low, double high, double wide, const Paint& paint) const {
        const double soft = std::min((high - low) * 0.35, 0.8);
        if (to.is_fine()) {
            body(round, {{low, wide - soft, wide - 0.2 - soft}, {low + soft, wide, wide - 0.2}, {high - soft, wide, wide - 0.2}, {high, wide - soft, wide - 0.2 - soft}, {high, wide - 3, wide - 3.2}}, paint);
        } else {
            body(round, {{low, wide, wide - 0.2}, {high - soft, wide, wide - 0.2}, {high, wide - 3, wide - 3.2}}, paint);
        }
    }
    // What it carries is the crown of the wall, which comes forward over it: as high, with the ledge around it on three sides, and open at the back. The
    // column goes on above that, and where the building is cut open one sees that from above. `wide`: half of it. `out`: so far does it stand out before the pillar's middle.
    void head(double low, double wide, double out) const {
        constexpr double kLedge = 2, kCut = 0.45, kLies = 0.3, kInto = 0.8;
        const double half = wide * size, front = before + out * size, cut = half * kCut, back = whole ? -place.lean : 0;
        // From the ledge of the wall over its front and back to the ledge, so much smaller on all sides. Its corners are cut.
        const auto around = [&](double less) {
            const double side = half - less, first = front - less, corner = cut - less * (2 - std::sqrt(2.0));
            return Outline{{-side, back}, {-side, first - corner}, {-side + corner, first}, {side - corner, first}, {side, first - corner}, {side, back}};
        };
        struct Line { double z, less; };
        const auto band = [&](std::initializer_list<Line> lines, const Paint& paint) {
            const std::vector<Line> all(lines);
            to.mantle(5, static_cast<int>(all.size()) - 1, paint, [&](double across, double above) {
                const Line& line = all[static_cast<size_t>(std::lround(above * static_cast<double>(all.size() - 1)))];
                const Dot dot = around(line.less)[static_cast<size_t>(std::lround(across * 5))];
                return Vector{kMiddle + dot.x, dot.y, line.z};
            });
        };
        const Outline inner = around(kLedge);
        to.surface(3, 1, tones.field, [&](double across, double below) {
            const Dot& dot = inner[static_cast<size_t>(1 + std::lround(across * 3))];
            return Vector{kMiddle + dot.x, below < 0.5 ? back - kInto : dot.y, kTop};
        });
        if (to.is_fine()) {
            band({{low - 1.2, 1.4}, {low, 0.3}, {low + 0.8, 0}, {kTop - 0.9, 0}, {kTop - 0.2, 0.35}}, tones.edge);
            band({{kTop - 0.2, 0.35}, {kTop + kLies, 0.9}, {kTop + kLies, kLedge - 0.4}, {kTop, kLedge}}, tones.rim);
        } else {
            band({{low - 1.2, 1.4}, {low + 0.3, 0}, {kTop - 0.6, 0}}, tones.edge);
            band({{kTop - 0.6, 0}, {kTop + kLies, 0.8}, {kTop, kLedge}}, tones.rim);
        }
    }
};

// --- Forms -----------------------------------------------------------------------------------------------------------

// A fluted shaft from its foot to its head, with a ring around its upper third. The flutes above that are the same ones, in the shade of the head.
void add_column(const Builder& with) {
    const Tones& tones = with.tones;
    with.body(with.edged, {{0, 7.9, 7.6}, {2.2, 7.9, 7.6}, {3, 7.2, 6.9}, {3, 4.5, 4.3}}, tones.shade);
    with.ring(2.9, 4.9, 6.9, tones.mid);
    const Outline fluted = fluted_plan(with.to.is_fine(), 7, 0.13, with.whole);
    with.body(fluted, {{4.8, 5.6, 5.5}, {16.6, 5.8, 5.7}}, tones.mid);
    with.ring(16.2, 18.4, 7.0, tones.mid);
    with.body(fluted, {{18.2, 5.8, 5.7}, {21.4, 5.9, 5.8}}, tones.mid);
    with.body(fluted, {{21.4, 5.9, 5.8}, {23.4, 6.7, 6.6}}, tones.shade);
    with.head(24.4, 8, 8);
}

// The skull of an animal with horns, above a foot that has lost its shaft
void add_beast(const Builder& with) {
    const Tones& tones = with.tones;
    Modeller& to = with.to;
    const Outline front = round_plan(to.is_fine() ? 12 : 6, false);
    const double foremost = with.before - (with.whole ? 1.6 : 0);  // the skull is as large before a slim one
    with.body(with.round, {{0, 7.6, 7.4}, {1.8, 7.8, 7.6}, {3, 7, 6.8}, {3, 3, 3}}, tones.shade);
    with.ring(2.8, 4.4, 6.2, tones.shade);
    with.body(with.edged, {{4.2, 4.4, 3.6}, {13, 5, 4}, {24, 7, 5}}, tones.back);
    // From its snout to its forehead
    to.pillar(kMiddle, foremost + 2.6, front, {{6.4, 0.9, 2.6}, {7.4, 1.9, 3.6}, {11, 2.6, 4.2}, {14.4, 3.4, 4.6}, {17.2, 5.2, 4.4}, {20.4, 6, 4}, {23.4, 5.6, 3.4}, {25, 4.4, 2.4}}, tones.light);
    for (const double side : {-1.0, 1.0}) {
        to.ball({kMiddle + side * 3.2, foremost + 5, 17.4}, {1.8, 1.2, 1.7}, tones.dark);
        to.ball({kMiddle + side * 0.8, foremost + 6.4, 9}, {0.45, 0.5, 1.1}, tones.dark);
        to.rod({{{kMiddle + side * 1.4, foremost + 6.8, 18.6}, 0.6}, {{kMiddle + side * 3.6, foremost + 6.2, 20}, 1}, {{kMiddle + side * 5.8, foremost + 4.6, 20.2}, 0.6}}, tones.light);
    }
    with.head(25.6, 7.2, with.whole ? 2.4 : 6.6);  // it hides nothing of the skull
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{kMiddle + side * 4, foremost + 4.4, 22.8}, 2}, {{kMiddle + side * 7.2, foremost + 5, 23}, 1.7}, {{kMiddle + side * 9.2, foremost + 6.2, 25.6}, 1.1},
                {{kMiddle + side * 8.8, foremost + 7.2, 28.8}, 0.35}}, tones.bright);
    }
}

// Leaves of stone open above two bands and carry the head. The one in front is the lightest, and it ends in a point.
void add_leaves(const Builder& with) {
    const Tones& tones = with.tones;
    Modeller& to = with.to;
    with.body(with.edged, {{0, 6.8, 6.6}, {4.6, 7, 6.8}}, tones.shade);
    with.ring(4.4, 6.4, 7.2, tones.light);
    with.body(with.edged, {{6.2, 6.6, 6.4}, {11, 6.9, 6.7}}, tones.mid);
    with.ring(10.8, 12.8, 7.5, tones.light);
    with.body(with.edged, {{12.6, 5.8, 5.4}, {24, 6.6, 6}}, tones.dark);
    for (const double turn : {-1.95, 1.95, -1.3, 1.3, -0.68, 0.68}) {
        if (!with.whole && std::fabs(turn) > kPi / 2) continue;
        const double x = std::sin(turn), y = std::cos(turn);
        to.rod({{with.at(x * 6, y * 5.6, 13), 1.3 * with.size}, {with.at(x * 6.4, y * 6, 18.5), 1.7 * with.size}, {with.at(x * 7.2, y * 6.6, 25), 2.2 * with.size}}, tones.mid);
    }
    to.rod({{with.at(0, 6.4, 13.4), 0.35}, {with.at(0, 6, 18.5), 1.5 * with.size}, {with.at(0, 6, 25), 2.7 * with.size}}, tones.light);
    with.head(24.8, 8, 8);
}

// Drums that get wider from its foot to its top. They have flat sides, so no edge of them is worn round.
void add_drums(const Builder& with) {
    const Tones& tones = with.tones;
    const Outline plan = edged_plan(false, with.whole);
    struct Drum { double low, high, wide; };
    for (const Drum& drum : {Drum{0, 6.6, 5.9}, {6.4, 13.4, 6.6}, {13.2, 22.4, 7.3}}) {
        with.body(plan, {{drum.low, drum.wide - 0.7, drum.wide - 0.9}, {drum.low + 0.9, drum.wide, drum.wide - 0.2}, {drum.high - 1.5, drum.wide, drum.wide - 0.2}}, tones.shade);
        with.body(plan, {{drum.high - 1.7, drum.wide + 0.1, drum.wide - 0.1}, {drum.high - 0.7, drum.wide + 0.1, drum.wide - 0.1}, {drum.high, drum.wide - 0.6, drum.wide - 0.8}, {drum.high, 3.5, 3.3}},
                  tones.mid);
    }
    with.head(23.6, 8, 8);
}

// A smooth shaft with a broad light rib, and dark lines that meet on it below its collar
void add_smooth(const Builder& with, const Paint& rib) {
    const Tones& tones = with.tones;
    Modeller& to = with.to;
    with.body(with.round, {{0, 6.2, 6}, {1.6, 6.4, 6.2}, {2.6, 5.8, 5.6}, {2.6, 3, 3}}, tones.mid);
    with.body(with.round, {{2.4, 4.9, 4.8}, {9, 5.4, 5.3}, {16, 6.3, 6.2}, {21, 7.4, 7.2}}, tones.shade);
    const auto front = [](double z) { return z < 9 ? 4.8 + (z - 2.4) * 0.076 : z < 16 ? 5.3 + (z - 9) * 0.129 : 6.2 + (z - 16) * 0.2; };
    // A free pillar has one on each side that one sees.
    for (const double turn : {-kPi / 2, 0.0, kPi / 2}) {
        if (!with.whole && turn != 0) continue;
        const auto on = [&](double aside, double out, double z) { return with.at(std::cos(turn) * aside + std::sin(turn) * out, std::cos(turn) * out - std::sin(turn) * aside, z); };
        const double wide = 2.1 * with.size, deep = 1.3 * with.size;
        to.rod({{on(0, front(3) - deep, 3), wide}, {on(0, front(10) - deep, 10), wide}, {on(0, front(20) - deep, 20.4), wide}}, rib);
        for (const double side : {-1.0, 1.0}) {
            to.rod({{on(side * 6.4, 3, 20.6), 0.5}, {on(side * 4, front(17.4) - 1.2, 17.4), 0.5}, {on(0, front(13) + 0.6, 13), 0.5}}, tones.dark);
        }
    }
    with.ring(20.8, 23, 7.7, tones.dark);
    with.head(24, 8, 8);
}

// --- What each kind has ----------------------------------------------------------------------------------------------

enum Form { kColumn, kBeast, kLeaves, kDrums, kSmooth };
struct Look {
    Form form;
    Matter::Kind matter;
    Tone tones[5];  // from dark to bright: pixels of the drawing
};
constexpr Tone kColumnTones[5] = {{1, 14}, {8, 16}, {13, 11}, {5, 5}, {0, 3}};
constexpr Look look(Form form, Matter::Kind matter, const Tone (&tones)[5]) { return {form, matter, {tones[0], tones[1], tones[2], tones[3], tones[4]}}; }
constexpr Tone kBeastTones[5] = {{3, 17}, {2, 11}, {2, 10}, {1, 8}, {7, 3}}, kLeafTones[5] = {{9, 16}, {4, 18}, {4, 13}, {9, 6}, {2, 6}},
    kDrumTones[5] = {{0, 17}, {1, 18}, {13, 12}, {5, 5}, {1, 4}}, kSmoothTones[5] = {{1, 17}, {11, 15}, {5, 6}, {4, 8}, {4, 8}};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Look kLooks[kFloorKinds] = {
    look(kColumn, Matter::kStone, kColumnTones), look(kColumn, Matter::kStone, kColumnTones), look(kColumn, Matter::kStone, kColumnTones), look(kBeast, Matter::kBone, kBeastTones),
    look(kLeaves, Matter::kStone, kLeafTones), look(kDrums, Matter::kRough, kDrumTones),    look(kColumn, Matter::kStone, kColumnTones), look(kDrums, Matter::kStone, kDrumTones),
    look(kSmooth, Matter::kStone, kSmoothTones), look(kLeaves, Matter::kRough, kLeafTones), look(kLeaves, Matter::kRough, kLeafTones), look(kSmooth, Matter::kMarble, kSmoothTones),
};

}  // namespace

void build_pilaster(Modeller& to, int kind, const PilasterPlace& place) {
    constexpr double kLess = 0.72, kField = 0.8;  // of the light on it. No shaft is lighter than the wall behind it. Its end is lit from above like the ledge that lies on it, and the field there is as light as the shaft: a dark one within a pale rim looks like a hole
    const int number = std::clamp(kind, 0, kFloorKinds - 1);
    const Look& look = kLooks[number];
    const auto paint = [&](int tone, double light) { return Paint{look.tones[tone].column, look.tones[tone].row, look.matter, kQuiet[number] * light}; };
    const Paint field = painted(static_cast<PaintBox::Colour>(PaintBox::kTops + number), Matter::kStone, 1);
    const bool is_cut = !place.goes_on && place.stand != PilasterPlace::kLying;  // the end of one that lies looks away from the room
    Tones tones{paint(0, kLess), paint(1, kLess), paint(2, kLess), paint(3, kLess), paint(4, kLess), paint(3, kLess), is_cut ? paint(4, 1) : paint(3, kLess), is_cut ? field : paint(2, kLess), paint(1, kLess)};
    if (kOfTheWall[number]) {
        // They are of the wall's own stone. A smooth shaft is polished, and what is pale on its drawing is a light in it.
        Paint stone = own_paint(number, 0.95, place.stand == PilasterPlace::kLying);
        if (look.form == kSmooth) stone.matter = Matter::kMarble;
        const auto less = [&](double light) {
            Paint further_back = stone;
            further_back.light = light;
            return further_back;
        };
        // What is cut is lit from above. In the castle all of its head stands out into the light that falls from the windows over it, and one knows by that where the wall ends.
        constexpr int kCastle = 0;
        const bool is_open = number == kCastle && place.stand != PilasterPlace::kLying, is_lit = is_open || is_cut;
        const auto above = [&](double light) {
            Paint from_above = is_open ? open_paint(number, light) : own_paint(number, light);
            from_above.matter = stone.matter;
            return from_above;
        };
        tones = {wall_paint(number, 0, 0.8), less(0.84), stone, stone, stone, is_open ? above(1) : stone, is_lit ? above(1) : stone, is_lit ? above(kField) : less(0.9), wall_paint(number, 1, 0.9)};
    }
    // It is half sunk into the steps of a low wall.
    constexpr double kAlong = 0.95, kOut = 0.75;
    Modeller lying = laid_on_steps(to, kAlong, kOut);
    const Builder with{place.stand == PilasterPlace::kLying ? lying : to, tones, place};
    switch (look.form) {
        case kColumn: add_column(with); break;
        case kBeast: add_beast(with); break;
        case kLeaves: add_leaves(with); break;
        case kDrums: add_drums(with); break;
        case kSmooth: add_smooth(with, tones.bright); break;
    }
}

}  // namespace beyond
