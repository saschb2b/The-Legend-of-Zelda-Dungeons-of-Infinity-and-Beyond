// What everybody knows of the square in the village: the weathercock on its pedestal, and the gate to the south of it. Both have the outlines and
// the colours of the game's drawings, so the numbers here are its pixels wherever something stands upright or leans.
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <vector>

#include "view/paint_box.h"
#include "view/solids.h"
#include "view/village_models.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Knot = Modeller::Knot;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;
constexpr double kSides[] = {-1, 1};

Paint stone(PaintBox::Colour colour, double light = 1, double foot = 0.75) { return painted(colour, Matter::kStone, light, foot); }
Paint damp(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kStone, light, 0.75, kMossy); }
Paint smooth(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kBone, light, 0.85); }  // by many hands

// --- The weathercock -------------------------------------------------------------------------------------------------

// Its foot goes out at the bottom, and its corners slant. Above a dark groove lies a plate with a light rim, and in that a ring for the pole.
void add_pedestal(Modeller& to) {
    const Paint dark = stone(Box::kDarkStone), body = stone(Box::kStone, 0.9), light = smooth(Box::kMintStone, 0.8), hollow = stone(Box::kHollow, 1, 0.9);
    to.tapered({0.2, 31.5, 31.8, 55.8, 0}, {0.5, 31.8, 31.5, 55.5, 2.4}, 0.6, damp(Box::kDarkStone));
    to.tapered({0.8, 32, 31.2, 55.2, 2.2}, {5.6, 36.4, 26.4, 51, 7.2}, 0.9, dark);
    for (const double side : kSides) to.rod({{{16 + side * 14.7, 54.4, 3}, 0.55}, {{16 + side * 10.6, 50.8, 6.8}, 0.65}}, body);
    // Five slots in its slope to the front, below each of which the stone is dark
    Modeller slope = to.laid({0, 51.1, 7.2}, {0, 0.643, -0.766}, {0, 0.766, 0.643});
    for (int i = 0; i < 5; i++) {
        const double x = 9 + i * 3;
        slope.block({x, 1.2, -0.3}, {x + 2.1, 2.2, 0.4}, 0.25, body);
        slope.block({x, 2.1, -0.3}, {x + 2.1, 3.2, 0.12}, 0.1, hollow);
    }
    slope.rod({{{8.4, 4.6, 0.1}, 0.42}, {{23.6, 4.6, 0.1}, 0.42}}, body);
    to.block({6.4, 37, 6.8}, {25.6, 50.9, 12.4}, 0.8, hollow);
    const Dot middle{16, 43.2};
    to.plate(rounded(4.6, 34.8, 27.4, 51.7, 4.7), middle, 12, 14.8, 0.4, dark);
    to.plate(rounded(4.4, 34.6, 27.6, 51.9, 4.8), middle, 14.4, 16.4, 0.9, light);
    to.plate(rounded(6.7, 36.7, 25.3, 49.8, 3.2), middle, 16.3, 16.42, 0.02, dark);
    to.plate(rounded(8.4, 38, 23.6, 48.5, 2.6), middle, 16.3, 16.6, 0.2, body);
    for (const double side : kSides) {
        const double x = 16 + side * 6.8;
        to.block({x - 2.3, 40.8, 16.4}, {x + 2.3, 45.2, 16.66}, 0.1, dark);
        to.block({x - 2.3, 41.6, 16.5}, {x + 2.3, 45.2, 16.7}, 0.1, hollow);
    }
    to.turned(middle.x, middle.y, {{5.2, 16}, {5.3, 17.2}, {4.5, 18.3}, {3.2, 18.9}, {0.01, 19}}, dark, 0.86);
    to.turned(middle.x, middle.y, {{3.6, 18.6}, {3.8, 19.4}, {3.1, 20.1}, {1.9, 20.1}, {1.7, 19.4}}, body, 0.86);
    to.rod({{{16, 43.4, 19.4}, 1.2}, {{16, 43.8, 32.6}, 1.1}}, smooth(Box::kLightStone));
}

// A heavy bird of old copper that looks to the west. Its head is bowed, so its long beak hangs down, and one wing rises behind it. The places are
// pixels of the drawing. Its edges are worn there in two steps, rose and copper, so each part lies here three times, a little further down.
class BirdMaker {
public:
    explicit BirdMaker(Modeller& to) : to_(to) {}
    void make();
    void add_wind_wheel();

private:
    static Paint metal(PaintBox::Colour colour, double light) { return painted(colour, Matter::kIron, light, 0.8); }
    static Vector at(double column, double row, double out) { return {column - 15.5, (row - 23.5) * 1.05, out}; }
    void put(std::initializer_list<Dot> around, const Dot& middle, const Dot& aside, double from, double till, const Paint& paint, double bulge = 0) {
        Outline outline;
        for (const Dot& dot : around) {
            const Vector there = at(dot.x + aside.x, dot.y + aside.y, 0);
            outline.push_back({there.x, there.y});
        }
        const Vector there = at(middle.x + aside.x, middle.y + aside.y, 0);
        to_.plate(softened(outline), {there.x, there.y}, from, till, 0.7, paint, bulge);
    }
    void add_layer(std::initializer_list<Dot> around, const Dot& middle, double out, bool rose, bool copper, double bulge = 0.3) {
        if (rose) put(around, middle, {-0.5, copper ? -2.0 : -1.0}, out - 1.4, out, rose_);
        if (copper) put(around, middle, {-0.25, -1.0}, out - 1, out + 0.5, copper_);
        put(around, middle, {0, 0}, out - 0.6, out + 1, brown_, bulge);
    }

    Modeller& to_;
    const Paint brown_ = metal(Box::kOldCopper, 0.70), copper_ = metal(Box::kWornCopper, 0.62), rose_ = metal(Box::kRose, 0.62), pink_ = metal(Box::kPink, 0.70), dark_ = metal(Box::kSoot, 0.8);
};

void BirdMaker::make() {
    // Its leg, with a joint above the pole
    to_.rod({{at(15.5, 24.6, 0), 1.2}, {at(15.5, 22.2, 0), 1.2}}, metal(Box::kOlive, 0.5));
    to_.rod({{at(15.5, 21.8, 0), 1.1}, {at(15.5, 16, 0), 1.0}}, rose_);
    for (const double side : kSides) to_.ball(at(15.5 + side * 1.4, 21.5, 0.2), {0.95, 0.9, 0.9}, pink_);
    // Behind its head one sees the other shoulder.
    add_layer({{7, 9}, {7.4, 7}, {8.6, 6.1}, {10.8, 6.1}, {11.4, 8}, {11, 11}, {8, 12}}, {9.2, 9}, -1.4, true, true);
    // Its body, with a broad band of copper along breast and belly
    put({{3.6, 11}, {5, 8.6}, {18, 9}, {20, 11}, {19.4, 13.9}, {17.8, 16.4}, {16.2, 18.2}, {14.6, 19.8}, {12.8, 21.8}, {9.2, 21.8}, {7, 19.8}, {5.4, 17.3}, {4.2, 14.4}}, {11, 13.3}, {0, 0}, -2.6, 0.6, rose_);
    put({{4.4, 11}, {5.6, 8.6}, {18, 9}, {19, 11}, {18.2, 13.7}, {16.8, 15.5}, {15.2, 17.1}, {13.8, 18.9}, {12.4, 20.6}, {9.8, 20.7}, {7.8, 18.9}, {6.2, 16.4}, {5, 13.7}}, {11, 13.3}, {0, 0}, -2, 1.2, copper_, 0.5);
    put({{7, 11}, {7.8, 8.4}, {18, 9}, {18.6, 11}, {17.4, 13}, {15.8, 14.8}, {14.2, 16}, {13.2, 17.6}, {11.8, 18.6}, {10, 18.2}, {8.4, 16.4}, {7.3, 13.9}}, {12, 12.8}, {0, 0}, -1, 1.8, brown_, 1);
    // Its wing, of three layers of feathers
    add_layer({{10.8, 12.4}, {13.8, 10.2}, {16.6, 7.2}, {18.4, 6.1}, {22.9, 6.1}, {23.1, 9}, {18.4, 10.4}, {15.4, 12.6}}, {16.8, 9}, 1.8, true, true);
    add_layer({{12, 13.4}, {15, 12.2}, {17.6, 10.4}, {22.5, 10}, {21.8, 11.8}, {19.4, 13.6}, {15, 14.4}}, {17.2, 12.2}, 2.8, true, false);
    add_layer({{8.8, 14.6}, {10, 13}, {16.6, 13}, {18.6, 13.2}, {16.8, 14.6}, {13.6, 15.4}, {10.6, 15.6}}, {13.2, 14.2}, 3.6, false, true);
    // Its head
    add_layer({{1.6, 11.4}, {1.5, 9.4}, {2.6, 7.4}, {4.4, 6.2}, {7, 6.1}, {8.6, 7.4}, {9.2, 9.6}, {8.2, 11.8}, {5.6, 12.6}, {3, 12.4}}, {5.2, 9.4}, 2.4, true, true, 1.6);
    const Vector eye = at(4, 9.4, 0);
    to_.cord(oval({eye.x, eye.y}, 1.7, 1.3, to_.is_fine() ? 12 : 7), 4.2, 0.45, pink_);
    to_.ball({eye.x, eye.y, 4.1}, {1.2, 0.75, 0.4}, dark_);
    to_.rod({{at(2.3, 11, 2.6), 1.2}, {at(1.6, 12.8, 3), 1.1}, {at(1.4, 15, 2.8), 0.85}, {at(1.3, 17.8, 2.4), 0.35}}, pink_);
}

// Behind its tail a wheel shows how strong the wind is. One sees it from its edge: one blade above, one below, and one that points to whoever looks.
void BirdMaker::add_wind_wheel() {
    const Paint light = painted(Box::kMint, Matter::kVarnish, 0.94), shade = painted(Box::kTeal, Matter::kVarnish, 0.66);
    constexpr double kRow = 7.6;
    to_.rod({{at(22, 8.8, 0), 0.55}, {at(30, kRow, 0), 0.55}}, shade);
    to_.ball(at(23.4, 8.6, 0), {0.9, 1.1, 0.9}, pink_);
    to_.ball(at(30.4, kRow, 0), {1.2, 1.2, 1.2}, shade);
    const auto add_blade = [&](double way) {
        const auto lay = [&](double aside, double from, double till, const Paint& paint, double bulge) {
            Outline outline;
            for (const Dot& dot : {Dot{-0.4, 0.8}, {-1.6, 2.4}, {-1.8, 5}, {-0.8, 6.9}, {0.4, 7.2}, {0.8, 5}, {0.5, 0.8}}) {
                const Vector there = at(27.6 + dot.x + aside, kRow - way * dot.y, 0);
                outline.push_back({there.x, there.y});
            }
            if (way < 0) std::reverse(outline.begin(), outline.end());  // still around it as the hands of a clock go
            const Vector middle = at(27.2 + aside, kRow - way * 4, 0);
            to_.plate(softened(outline), {middle.x, middle.y}, from, till, 0.5, paint, bulge);
        };
        lay(0.9, -0.8, 0.2, shade, 0);
        lay(0, -0.4, 0.8, light, 0.2);
    };
    add_blade(1);
    add_blade(-1);
    to_.ball(at(27.9, kRow, 0.8), {1.7, 2.1, 1.4}, shade);
    to_.ball(at(27.3, kRow, 1.4), {1.6, 2, 1.5}, light);
    to_.ball(at(25.2, kRow + 0.2, 0.4), {0.85, 1.05, 0.9}, light);
}

void add_weathercock(Modeller& to, int) {
    add_pedestal(to);
    to.turned(16, 43.8, {{1.2, 32}, {1.6, 32.6}, {1.6, 33.6}, {1.2, 34.4}, {1.2, 36.6}}, painted(Box::kOlive, Matter::kIron, 0.5, 0.9));
    Modeller upright = to.leaning({16, 44, 36}, 0.34);
    BirdMaker bird(upright);
    bird.make();
    bird.add_wind_wheel();
}

// --- The gate --------------------------------------------------------------------------------------------------------

constexpr double kPostHigh = 40.4;             // there the lintel lies on its two columns, higher than anybody,
constexpr double kPostX = 16, kPostY = 11;     // whose middle is here in their picture

// The shell of a scallop, which opens upwards from its hinge
void add_shell(Modeller& to, const Dot& hinge, double wide, double high, int ribs, const Paint& paint, const Paint& line) {
    const int columns = ribs * (to.is_fine() ? 4 : 2), rows = to.is_fine() ? 4 : 2;
    const auto place = [&](double across, double far) {
        const double angle = kPi * (0.02 + 0.96 * across), rib = std::fabs(std::sin(kPi * ribs * across)), out = far * (0.90 + 0.10 * rib);
        return Vector{hinge.x - std::cos(angle) * wide * out, hinge.y - std::sin(angle) * high * out, 0.4 + 1.5 * std::sin(kPi * (0.12 + 0.74 * far)) + 0.6 * rib * far};
    };
    to.surface(columns, rows, paint, [&](double across, double below) { return place(across, 1 - below); });
    if (!to.is_fine()) return;
    for (int i = 1; i < ribs; i++) {
        const double across = static_cast<double>(i) / ribs;
        to.rod({{place(across, 0.35), 0.16}, {place(across, 0.68), 0.22}, {place(across, 0.96), 0.28}}, line);
    }
}

// The dark band below the middle of the lintel: a round stone on both sides, and between them two crosses in a frame
void add_ornaments(Modeller& front) {
    const Paint dark = stone(Box::kDarkStone), body = smooth(Box::kStone, 0.8), light = smooth(Box::kLightStone, 0.8);
    constexpr double kMiddle = 48, kHigh = -11.4;  // of the band
    for (const double side : kSides) {
        const double x = kMiddle + side * 13.4;
        front.cord(oval({x, kHigh}, 3.7, 4, front.is_fine() ? 14 : 8), 0.3, 0.7, dark);
        front.ball({x, kHigh, 0.2}, {2.8, 3.1, 1.3}, body);
        front.ball({x, kHigh + 0.3, 1.2}, {1.5, 1.5, 0.6}, light);
        front.block({kMiddle + side * 8.8 - 0.8, -16, -0.2}, {kMiddle + side * 8.8 + 0.8, -6.6, 0.9}, 0.4, dark);
        front.block({kMiddle + side * 19.6 - 2.4, -12, -0.2}, {kMiddle + side * 19.6 + 2.4, -6, 0.9}, 0.6, dark);
        for (const double way : kSides) front.rod({{{kMiddle + side * 3 - 2.4, kHigh + way * 3, 0.5}, 0.65}, {{kMiddle + side * 3 + 2.4, kHigh - way * 3, 0.5}, 0.65}}, dark);
        front.rod({{{kMiddle + side * 6.7, kHigh - 1.8, 0.8}, 0.6}, {{kMiddle + side * 6.7, -7, 0.8}, 0.7}}, body);
    }
    front.block({kMiddle - 7.6, -7.4, -0.2}, {kMiddle + 7.6, -5.8, 1.4}, 0.5, body);
}

// One long stone that many hands have made smooth. Its middle lies higher than both ends, with slanting shoulders between them. It has a light rim
// around fields of mint, a roll at each end, and behind those a crest of shells. Below it there is a dark band with ornaments, and a ledge. Its
// picture is the left half of it, and the room has the mirrored one beside that.
void add_lintel(Modeller& to, int) {
    const Paint rim = smooth(Box::kPaleMintStone, 0.72), shaded = smooth(Box::kLightStone, 0.92), field = smooth(Box::kMintStone, 0.8);
    const Paint body = smooth(Box::kStone, 0.8), dark = smooth(Box::kDarkStone, 0.9), hollow = stone(Box::kHollow, 1, 0.9);
    constexpr double kWide = 96, kBack = 29, kFront = 39.4, kEnd = kPostHigh + 14.6, kRise = 8.4, kThick = 6.4, kRoll = 6.2;
    const auto high = [&](double x) { return kEnd + kRise * std::clamp((std::min(x, kWide - x) - 24.4) / 4.6, 0.0, 1.0); };
    to.block({0.8, kBack + 0.6, kPostHigh}, {kWide - 0.8, kFront + 0.9, kPostHigh + 4}, 0.5, dark);
    to.block({0.3, kBack, kPostHigh + 3.8}, {kWide - 0.3, kFront + 1.3, kPostHigh + 6}, 0.8, body);
    to.block({2.4, kBack + 1, kPostHigh + 5.6}, {kWide - 2.4, kFront - 1.4, kPostHigh + 9}, 0.2, hollow);
    to.block({26, kBack + 1, kPostHigh + 5.6}, {kWide - 26, kFront - 1.4, kEnd + kRise - 5}, 0.2, hollow);
    Modeller front = to.upright({0, kFront - 1.4, kPostHigh});
    add_ornaments(front);
    // From its back over its top and down its front, which is in the shade and of a lighter tone
    constexpr double kAcross[] = {kRoll, 23.9, 24.9, 28.5, 29.5, 66.5, 67.5, 71.1, 72.1, kWide - kRoll};
    constexpr int kColumns = static_cast<int>(std::size(kAcross)) - 1;
    const auto lay = [&](const std::vector<Dot>& way, const Paint& paint) {
        const int rows = static_cast<int>(way.size()) - 1;
        to.surface(kColumns, rows, paint, [&](double across, double below) {
            const double x = kAcross[std::lround(across * kColumns)];
            const Dot& dot = way[static_cast<size_t>(std::lround(below * rows))];
            return Vector{x, dot.x, high(x) + dot.y};
        });
    };
    lay(to.is_fine() ? std::vector<Dot>{{kFront - 0.4, -0.4}, {kFront, -1.3}, {kFront, 0.8 - kThick}, {kFront - 0.8, -kThick}} : std::vector<Dot>{{kFront, -0.8}, {kFront, -kThick}}, shaded);
    lay(to.is_fine() ? std::vector<Dot>{{kBack, -0.9}, {kBack + 0.9, 0}, {kFront - 1.4, 0}, {kFront - 0.5, -0.35}, {kFront - 0.1, -1}} : std::vector<Dot>{{kBack, -0.8}, {kBack + 0.8, 0}, {kFront - 0.8, 0}, {kFront, -0.8}}, rim);
    // Its fields are worn a little hollow.
    const auto add_field = [&](double left, double right) {
        constexpr double kEdge = 0.8, kDeep = 0.7;
        const auto part = [&](double at, double from, double till) { return at < 0.1 ? from : at < 0.5 ? from + kEdge : at < 0.9 ? till - kEdge : till; };
        to.surface(3, 3, field, [&](double across, double below) {
            const bool inner = across > 0.1 && across < 0.9 && below > 0.1 && below < 0.9;
            const double x = part(across, left, right);
            return Vector{x, part(below, kBack + 1.6, kFront - 1.3), high(x) - (inner ? kDeep : 0)};
        });
    };
    for (const auto& [left, right] : {Dot{8, 22.6}, {25.4, 28}, {31.4, 64.6}, {68, 70.6}, {73.4, 88}}) add_field(left, right);
    for (const double side : kSides) {
        const auto x = [&](double in) { return side < 0 ? in : kWide - in; };
        const double left = std::min(x(0.2), x(kRoll + 0.2)), right = std::max(x(0.2), x(kRoll + 0.2)), middle = x(15.6);
        to.block({left, kBack + 0.4, kEnd - kThick}, {right, kFront, kEnd - 0.6}, 0.8, shaded);
        for (const double in : {0.9, 5.9, 3.4}) {
            const double thick = in == 3.4 ? 1.9 : 0.8;
            to.rod({{{x(in), kBack + 1.4, kEnd - 0.5}, thick}, {{x(in), kFront - 0.5, kEnd - 0.5}, thick}}, rim);
        }
        front.ball({x(3.3), -8.6, 1.4}, {2.8, 1.9, 1.2}, dark);
        to.rod({{{middle - 8, kBack + 1.5, kEnd + 0.2}, 0.6}, {{middle + 8, kBack + 1.5, kEnd + 0.2}, 0.6}}, dark);
        Modeller crest = to.leaning({middle, kBack + 1.2, kEnd - 0.2}, 0.5);
        for (const double at : kSides) add_shell(crest, {at * 6, 0}, 3, 4, 3, rim, body);
        add_shell(crest, {0, 0}, 5, 5.6, 5, rim, body);
    }
}

// The shell over a capital: it lies on it, hangs over its edge, and ends in three lobes, between which it is short. Its lower edge is a light roll.
void add_drape(Modeller& to, const Paint& field, const Paint& rim) {
    constexpr double kJoints[] = {-0.02, 0.15, 0.36, 0.64, 0.85, 1.02}, kLong[] = {3.2, 7.4, 10.4, 7.4, 3.2};
    constexpr double kFlat = 0.55, kEdge = 0.3, kWide = 13.6, kInner = 8;
    const auto drape = [&](double across, double below) {
        const double angle = -0.02 + 1.04 * across;
        int lobe = 0;
        while (lobe < 4 && angle > kJoints[lobe + 1]) lobe++;
        const double t = (angle - kJoints[lobe]) / (kJoints[lobe + 1] - kJoints[lobe]) * 2 - 1, round = std::sqrt(std::max(1 - 0.92 * t * t, 0.0));
        const double over = std::min(below / kEdge, 1.0), hangs = std::max(below - kEdge, 0.0) / (1 - kEdge);
        const double out = kInner + (kWide - kInner) * over + 1.3 * std::sin(kPi * 0.6 * hangs) * (0.3 + 0.7 * round);
        const double down = 0.2 + 0.9 * over * over + (1.4 + (kLong[lobe] - 2.4) * round) * hangs;
        return Vector{kPostX - std::cos(kPi * angle) * out, kPostY + std::sin(kPi * angle) * out * kFlat, kPostHigh - down};
    };
    to.surface(to.is_fine() ? 40 : 15, to.is_fine() ? 6 : 3, field, drape);
    constexpr int kDots = 20;
    std::vector<Knot> edge;
    for (int i = 0; i <= kDots; i++) edge.push_back({drape(static_cast<double>(i) / kDots, 1), 0.75});
    to.rod(edge, rim);
}

// A short column between two slabs, on a broad foot whose corners slant, with a dark bowl for its capital
void add_gate_post(Modeller& to, int) {
    const Paint dark = stone(Box::kDarkStone, 0.9), body = stone(Box::kStone, 0.9), hollow = stone(Box::kHollow, 1, 0.9);
    const Paint rim = smooth(Box::kPaleMintStone, 0.76), field = smooth(Box::kMintStone, 0.86);
    constexpr double kFlat = 0.60;
    const auto slanting = [](double left, double back, double right, double front, double corner) {
        return Outline{{left, front - corner}, {left, back}, {right, back}, {right, front - corner}, {right - corner, front}, {left + corner, front}};
    };
    to.plate(slanting(0.6, 1.4, 31.4, 29, 7.4), {16, 14}, 0, 4.4, 0.8, damp(Box::kDarkStone));
    for (const double side : kSides) {
        const double x = kPostX + side * 13.4;
        to.block({x - 1.9, 4, 4}, {x + 1.9, 18, 27}, 0.8, dark);
        to.block({x - 1.7, 4.4, 26.4}, {x + 1.7, 17.6, 27.8}, 0.6, body);
    }
    to.plate(slanting(3.6, 3, 28.4, 24.6, 6.2), {16, 13}, 4.2, 8.4, 1.5, field);
    to.plate(slanting(6.4, 4, 25.6, 21, 5), {16, 12}, 8, 8.7, 0.3, dark);
    // Its shaft with flutes
    to.turned(kPostX, kPostY, {{7.4, 8.4}, {7.6, 9.6}, {6.4, 10.6}, {6.2, 19}}, hollow, kFlat);
    for (const double angle : {0.06, 0.94, 0.28, 0.72, 0.5}) {
        const double x = kPostX + std::cos(kPi * angle) * 6.2, y = kPostY + std::sin(kPi * angle) * 6.2 * kFlat;
        to.rod({{{x, y, 9.6}, 1.35}, {{x, y, 18.6}, 1.35}}, body);
    }
    to.turned(kPostX, kPostY, {{6.8, 17.4}, {8.6, 18.4}, {8.8, 19.6}, {7.8, 20.4}}, body, kFlat);
    to.turned(kPostX, kPostY, {{7.8, 19.8}, {9.6, 20.8}, {9.8, 22.4}, {8.8, 23.8}, {7.2, 24.2}}, rim, kFlat);
    // The bowl, with a dark groove between its leaves
    to.turned(kPostX, kPostY, {{7.4, 23.6}, {9.6, 26}, {11.8, 29.4}, {13, 34}, {13.2, kPostHigh - 1}}, dark, kFlat);
    for (const double angle : {0.14, 0.34, 0.66, 0.86}) {
        const auto place = [&](double out, double z) { return Vector{kPostX - std::cos(kPi * angle) * out, kPostY + std::sin(kPi * angle) * out * kFlat, z}; };
        to.rod({{place(7.6, 23.8), 0.35}, {place(11.8, 29.4), 0.5}, {place(13.1, 36), 0.6}}, hollow);
    }
    add_drape(to, field, rim);
}

constexpr VillageBody kBodies[] = {{40, 86, add_weathercock, 16, 45, 18, 13, false}, {30, 86, add_lintel, 0, 0, 0, 0, false}, {30, 89, add_gate_post, 16, 16, 19, 14, false}};

}  // namespace

const VillageBody* find_square_body(int column, int row) {
    for (const VillageBody& one : kBodies) {
        if (one.column == column && one.row == row) return &one;
    }
    return nullptr;
}

}  // namespace beyond
