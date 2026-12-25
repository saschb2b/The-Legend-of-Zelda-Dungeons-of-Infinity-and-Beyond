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
// Below the stones that lie on the wall's top, and with them. Those stand out a little.
constexpr double kTop = 28.8, kRim = 34.8, kBehind = 1.4;

struct Tone { double column, row; };
struct Tones {
    Paint dark, shade, mid, light, bright;
    Paint edge, panel;  // of its head,
    Paint line;         // and of the line around that
    Paint rim;  // of what lies as high as the top of the wall. No light gets there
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
    const int pieces = fine ? 3 : 1;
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
    const bool smooth, pale;  // as the walls that it stands before. The other has a pale line around its head
    const bool whole = place.stand == PilasterPlace::kUpright;
    // So far is its middle before the foot of the wall. Where one walks along that, it stands further back, and its foot ends where the floor begins.
    const double size = whole ? 0.80 : 1, before = whole ? -6.2 : 0;
    const Outline round = round_plan(to.is_fine() ? 12 : 6, whole), edged = edged_plan(to.is_fine(), whole);

    Vector at(double aside, double out, double z) const { return {kMiddle + aside * size, before + out * size, z}; }
    void body(const Outline& plan, std::initializer_list<Slice> slices, const Paint& paint) const {
        std::vector<Slice> all(slices);
        for (Slice& slice : all) slice.wide *= size, slice.deep *= size;
        to.pillar(kMiddle, before, plan, all, paint);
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
    // What it carries: a slab before the wall's rim, with a panel that lies in a border, or a stone that goes on from that rim.
    // `out`: how far a free one stands out before the pillar's middle
    void head(double low, double wide, double deep, double out = 6) const {
        const Paint &border = tones.edge, &panel = tones.panel;
        if (!whole) {
            to.pillar(kMiddle, kBehind, edged, {{low - 1.2, wide - 1.4, deep - 1.4}, {low, wide - 0.2, deep - 0.2}, {low + 0.5, wide, deep}, {kTop - 1, wide, deep}}, border);
            to.pillar(kMiddle, kBehind, edged, {{kTop - 1.1, wide + 0.1, deep + 0.1}, {kTop - 0.5, wide + 0.1, deep + 0.1}, {kTop, wide - 0.6, deep - 0.6}, {kTop, 0.1, 0.1}}, tones.line);
            const double less = pale ? 0.6 : 0;
            to.pillar(kMiddle, kBehind, edged, {{kTop - 0.1, wide - 2 + less, deep - 1.8 + less}, {kTop + 0.25, wide - 2.3 + less, deep - 2.1 + less}, {kTop + 0.25, 0.1, 0.1}}, panel);
            return;
        }
        // It is as long as it is wide. If the crown of the wall is further back, a stone goes from here into that.
        const double half = out < 6 ? 4.8 : 5.8, front = before + std::min(out, half), rear = front - 2 * half, left = kMiddle - half, right = kMiddle + half;
        const auto back = [&](double z) { return -place.lean * z / kRim; };
        if (back(kTop) < rear) to.block({left + 0.9, back(kTop) - 1, low + 0.6}, {right - 0.9, rear + 4, kTop - 1.2}, 0.9, tones.mid);
        const auto slab = [&](double from, double till, double less, double soft, const Paint& paint) {
            const double west = left + less, east = right - less, north = rear + less, south = front - less, cut = (half - less) * (smooth || pale ? 0.58 : 0.2);
            const Outline outline{{east, north + cut}, {east, south - cut}, {east - cut, south}, {west + cut, south}, {west, south - cut}, {west, north + cut}, {west + cut, north}, {east - cut, north}};
            to.plate(to.is_fine() ? softened(outline, 1) : outline, {kMiddle, front - half}, from, till, soft, paint);
        };
        slab(low - 0.4, kTop - 2, 1.1, 0.7, smooth || pale ? panel : border);
        slab(kTop - 2.4, kTop + 0.6, 0, 0.9, border);
        if (pale) slab(kTop - 0.7, kTop + 0.7, -0.2, 0.5, tones.line);
        slab(kTop, kTop + 0.9, 1.4, 0.3, panel);
    }
    // Two eyes and a mouth, which the drawing has on some of these slabs
    void face(double y) const {
        if (whole) return;
        for (const double side : {-1.0, 1.0}) to.ball({kMiddle + side * 2.6, y, kTop + 0.3}, {0.85, 0.75, 0.2}, tones.dark);
        to.ball({kMiddle, y + 2, kTop + 0.3}, {1.3, 0.5, 0.2}, tones.dark);
    }
};

// --- Forms -----------------------------------------------------------------------------------------------------------

// A fluted shaft between two rings, and dark notches in its neck
void add_column(const Builder& with) {
    const Tones& tones = with.tones;
    Modeller& to = with.to;
    with.body(with.edged, {{0, 7.9, 7.6}, {2.2, 7.9, 7.6}, {3, 7.2, 6.9}, {3, 4.5, 4.3}}, tones.shade);
    with.ring(2.9, 4.9, 6.9, tones.mid);
    with.body(fluted_plan(to.is_fine(), 7, 0.13, with.whole), {{4.8, 5.6, 5.5}, {16.6, 5.8, 5.7}}, tones.mid);
    with.ring(16.2, 18.4, 7.0, tones.mid);
    with.body(with.round, {{18.2, 5.6, 5.5}, {23.6, 6.4, 6.3}}, tones.dark);
    const int notches = with.whole ? 9 : 4;
    for (int i = 0; i < notches; i++) {
        const double angle = with.whole ? i * 2 * kPi / notches : -1.35 + i * 0.9, x = std::sin(angle), y = std::cos(angle);
        if (with.whole && y < -0.6) continue;
        to.rod({{with.at(x * 5.7, y * 5.6, 18.6), 0.9 * with.size}, {with.at(x * 6.7, y * 6.6, 23.6), 1.2 * with.size}}, tones.mid);
    }
    with.head(24.4, 8, 6.7);
}

// The skull of an animal with horns, above a foot that has lost its shaft
void add_beast(const Builder& with) {
    const Tones& tones = with.tones;
    Modeller& to = with.to;
    const Outline front = round_plan(to.is_fine() ? 12 : 6, false);
    const double foremost = with.before - (with.whole ? 1.6 : 0);  // the skull is as large before a slim one
    with.body(with.round, {{0, 7.6, 7.4}, {1.8, 7.8, 7.6}, {3, 7, 6.8}, {3, 3, 3}}, tones.shade);
    with.ring(2.8, 4.4, 6.2, tones.shade);
    with.body(with.edged, {{4.2, 4.4, 3.6}, {13, 5, 4}, {24, 7, 5}}, tones.shade);
    // From its snout to its forehead
    to.pillar(kMiddle, foremost + 2.6, front, {{6.4, 0.9, 2.6}, {7.4, 1.9, 3.6}, {11, 2.6, 4.2}, {14.4, 3.4, 4.6}, {17.2, 5.2, 4.4}, {20.4, 6, 4}, {23.4, 5.6, 3.4}, {25, 4.4, 2.4}}, tones.light);
    for (const double side : {-1.0, 1.0}) {
        to.ball({kMiddle + side * 3.2, foremost + 5, 17.4}, {1.8, 1.2, 1.7}, tones.dark);
        to.ball({kMiddle + side * 0.8, foremost + 6.4, 9}, {0.45, 0.5, 1.1}, tones.dark);
        to.rod({{{kMiddle + side * 1.4, foremost + 6.8, 18.6}, 0.6}, {{kMiddle + side * 3.6, foremost + 6.2, 20}, 1}, {{kMiddle + side * 5.8, foremost + 4.6, 20.2}, 0.6}}, tones.light);
    }
    with.head(25.6, 7.2, 5.2, 2.4);  // it hides nothing of the skull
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
    with.head(24.8, 8, 6.7);
    with.face(3.4);
}

// Drums that get wider from its foot to its top
void add_drums(const Builder& with) {
    const Tones& tones = with.tones;
    struct Drum { double low, high, wide; };
    for (const Drum& drum : {Drum{0, 6.6, 5.9}, {6.4, 13.4, 6.6}, {13.2, 22.4, 7.3}}) {
        with.body(with.edged, {{drum.low, drum.wide - 0.7, drum.wide - 0.9}, {drum.low + 0.9, drum.wide, drum.wide - 0.2}, {drum.high - 1.5, drum.wide, drum.wide - 0.2}}, tones.shade);
        with.body(with.edged, {{drum.high - 1.7, drum.wide + 0.1, drum.wide - 0.1}, {drum.high - 0.7, drum.wide + 0.1, drum.wide - 0.1}, {drum.high, drum.wide - 0.6, drum.wide - 0.8}, {drum.high, 3.5, 3.3}},
                  tones.mid);
    }
    with.head(23, 8, 6.7);
    with.face(3.2);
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
    with.head(24, 8, 6.7);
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
    constexpr double kLess = 0.72, kUnlit = 0.34;  // of the light on it, so that it is no lighter than the wall behind it
    const int number = std::clamp(kind, 0, kFloorKinds - 1);
    const Look& look = kLooks[number];
    const auto paint = [&](int tone, double light) { return Paint{look.tones[tone].column, look.tones[tone].row, look.matter, kQuiet[number] * light}; };
    const Paint rim = painted(static_cast<PaintBox::Colour>(PaintBox::kTops + number), Matter::kStone, kUnlit);
    Tones tones{paint(0, kLess), paint(1, kLess), paint(2, kLess), paint(3, kLess), paint(4, kLess), paint(2, kLess), paint(1, kLess), paint(2, kLess), rim};
    if (kOfTheWall[number]) {
        // The palest tone is that of the wall's upper edge. It goes around the heads of pillars, but smooth ones have a head of their own.
        const int edge = look.form == kColumn ? 4 : 3, drums = look.form == kDrums;
        tones = {wall_paint(number, 0, 0.8), wall_paint(number, 1 + drums, 0.9), wall_paint(number, 2 + drums, 0.95 - 0.1 * drums), wall_paint(number, 3, 0.85), wall_paint(number, 3, 0.95), wall_paint(number, edge, 0.8),
                 wall_paint(number, edge - 1, 0.85), wall_paint(number, look.form == kSmooth ? 3 : 4, 0.8), place.stand == PilasterPlace::kUpright ? wall_paint(number, 2, 0.7) : rim};
    }
    // It is half sunk into the steps of a low wall.
    constexpr double kAlong = 0.95, kOut = 0.75;
    Modeller lying = laid_on_steps(to, kAlong, kOut);
    const Builder with{place.stand == PilasterPlace::kLying ? lying : to, tones, place, look.form == kSmooth, kOfTheWall[number] && look.form != kSmooth && look.form != kColumn};
    switch (look.form) {
        case kColumn: add_column(with); break;
        case kBeast: add_beast(with); break;
        case kLeaves: add_leaves(with); break;
        case kDrums: add_drums(with); break;
        case kSmooth: add_smooth(with, tones.bright); break;
    }
}

}  // namespace beyond
