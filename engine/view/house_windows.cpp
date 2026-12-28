#include "view/house_windows.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numeric>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/modeller.h"
#include "view/prop_builder.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kPi = 3.14159265358979;
constexpr double kCut = 3.4;    // of the corners of the opening, as in window_shaders.h
constexpr double kFrame = 3.0;  // how wide the oak around it is
constexpr double kFlat = 0.62;  // One looks along a wall at a side, so what is on it stands out less than on the one in the north.

Paint oak(PaintBox::Colour colour, double light, Modeller::Fibres fibres = Modeller::kByItself) {
    Paint paint = painted(colour, Matter::kWood, light, 1);
    paint.fibres = fibres;
    return paint;
}

// In pixels from the middle of an opening: to its right, down, and out of the wall
class Trim {
public:
    Trim(const ModelSpace& space, const RoomWindow::Shape& shape, int dice, bool fine, std::vector<Corner>& to)
        : space_(space), to_(space, fine, to), corners_(to), half_(static_cast<double>(shape.half)), tall_(static_cast<double>(shape.tall)), dice_(dice), fine_(fine) {}

    void frame();
    void sill();
    void cloth(int side, PaintBox::Colour colour, PaintBox::Colour stripe);
    void herbs(double middle);

private:
    double edge(double round) const { return fine_ ? round : 0; }  // On a small screen it would be narrower than a point of that.
    // A small round thing. In the lighter qualities it has corners.
    void knob(const Vector& at, const Vector& size, const Paint& paint) {
        if (fine_) to_.ball(at, size, paint);
        else to_.block(at - size, at + size, 0, paint);
    }
    double roll(int which, int more) const { return chance(which, dice_, more); }
    // What stands before a wall takes light from it.
    void shade(double left, double top, double right, double bottom, double dark) {
        for (int i = 0; i < 4; i++) {
            const Vector at = space_.place({i % 2 ? right : left, i / 2 ? bottom : top, 0.2});
            corners_.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(i % 2 ? 1 : -1, i / 2 ? 1 : -1, 255 * dark, Matter::kShade), 0, 0});
        }
    }
    // A corner of its outline, so far outside of the opening. They go around as the hands of a clock do, from the left end of the upper side.
    Dot corner(int which, double out) const {
        const double near = 0.4142 * out - kCut;
        const bool is_level = which % 4 < 2;  // an end of the upper or of the lower side
        const double across = half_ + (is_level ? near : out), down = tall_ + (is_level ? out : near);
        return {which >= 1 && which <= 4 ? across : -across, which >= 3 && which <= 6 ? down : -down};
    }

    const ModelSpace space_;
    Modeller to_;
    std::vector<Corner>& corners_;
    const double half_, tall_;
    const int dice_;
    const bool fine_;
};

// Eight pieces, each cut with an axe and rounded by the years. Those that are further away come first.
void Trim::frame() {
    constexpr int kPieces = 8;
    constexpr double kSection[][2] = {{kFrame, -0.8}, {kFrame, 1.3}, {kFrame - 0.7, 2.2}, {0.8, 2.3}, {0.05, 1.5}, {0, -1.4}};
    constexpr int kSides = static_cast<int>(std::size(kSection)) - 1;
    int order[kPieces];
    std::iota(std::begin(order), std::end(order), 0);
    const Vector eye = to_.to_viewer();
    const auto near = [&](int piece) {
        const Dot from = corner(piece, 1), to = corner((piece + 1) % kPieces, 1);
        return (from.x + to.x) * eye.x + (from.y + to.y) * eye.y;
    };
    std::stable_sort(std::begin(order), std::end(order), [&](int a, int b) { return near(a) < near(b); });
    for (const int piece : order) {
        const double bows = 0.35 * (roll(piece, 1) - 0.5), thick = 0.25 * (roll(piece, 2) - 0.5);
        to_.mantle(kSides, fine_ ? 3 : 1, oak(PaintBox::kSpice, 0.60 + 0.10 * roll(piece, 3), Modeller::kAlongSecond), [&](double across, double above) {
            const double* const point = kSection[std::lround(across * kSides)];
            const Dot from = corner(piece, point[0]), to = corner((piece + 1) % kPieces, point[0]);
            const double bow = bows * std::sin(kPi * above), wide = std::hypot(to.x - from.x, to.y - from.y);
            const Dot out{(to.y - from.y) / wide, -(to.x - from.x) / wide};
            return Vector{from.x + (to.x - from.x) * above + out.x * bow, from.y + (to.y - from.y) * above + out.y * bow, point[1] + (point[1] > 0 ? thick : 0)};
        });
    }
    if (!fine_) return;
    // A peg at each joint
    for (int i = 0; i < kPieces; i++) {
        const Dot at = corner(i, kFrame * 0.52);
        to_.ball({at.x, at.y, 2.3}, {0.42, 0.42, 0.25}, oak(PaintBox::kUmber, 0.9));
    }
}

// A thick board. Where one leans on it, it is worn.
void Trim::sill() {
    constexpr double kBeyond = 2.2, kOut = 5.4, kThick = 2.3;
    const double wide = half_ + kBeyond, top = tall_ + kFrame - 0.9;
    const auto worn = [&](double x) { return 0.55 * std::exp(-(x - 2) * (x - 2) / 40) + 0.12 * std::sin(x * 0.7 + 6 * roll(0, 11)); };
    // Its end that one sees
    const Vector eye = to_.to_viewer();
    const double end = eye.x < 0 ? -wide : wide;
    if (std::fabs(eye.x) > 0.1) {
        to_.surface(1, 1, oak(PaintBox::kSpice, 0.62, Modeller::kCutEnd), [&](double across, double below) {
            const double out = (end < 0 ? across : 1 - across) * (kOut - 0.4);
            return Vector{end, top + kThick * below, out};
        });
    }
    constexpr double kSection[][2] = {{0, 0}, {0, kOut - 0.9}, {0.5, kOut}, {kThick - 0.5, kOut}, {kThick, kOut - 0.6}, {kThick, 0}};
    constexpr int kSides = static_cast<int>(std::size(kSection)) - 1;
    to_.mantle(kSides, fine_ ? 10 : 3, oak(PaintBox::kSpice, 0.74, Modeller::kAlongSecond), [&](double across, double above) {
        const int side = static_cast<int>(std::lround(across * kSides));
        const double x = -wide + 2 * wide * above, away = side > 0 && side < kSides ? worn(x) : 0;
        return Vector{x, top + kSection[side][0] + (side == 1 || side == 2 ? away * 0.5 : 0), kSection[side][1] - away};
    });
}

// Heavy linen, pushed to one side of the window on a rod of ash, and tied there. It hangs in three deep folds down to the sill, and a band runs along its lower end.
void Trim::cloth(int side, PaintBox::Colour colour, PaintBox::Colour stripe) {
    constexpr double kRod = 0.9, kOut = 3.4, kFolds = 3;
    const double high = -tall_ - kFrame - kRod, wide = half_ + kFrame + 1.0, low = tall_ + kFrame - 1.8;
    const double outer = side * (wide - 0.4), inner = side * (half_ - 4.6);
    shade(std::min(outer, inner) - (side < 0 ? 2 : 0), high + 8, std::max(outer, inner) + (side < 0 ? 0 : 3), low, 0.45);
    for (const int end : {-1, 1}) to_.block({end * (wide - 1.4) - 0.7, high - 1.0, 0}, {end * (wide - 1.4) + 0.7, high + 1.0, kOut + 0.3}, edge(0.25), oak(PaintBox::kUmber, 1));
    to_.rod({{{-wide - 0.6, high, kOut}, 0.62}, {{0, high + 0.12, kOut}, 0.6}, {{wide + 0.6, high, kOut}, 0.62}}, oak(PaintBox::kHoney, 0.62));
    for (const int end : {-1, 1}) knob({end * (wide + 1.0), high, kOut}, {1.0, 0.95, 0.95}, oak(PaintBox::kUmber, 1));
    // It is narrow where it is tied, and falls open again below that.
    constexpr double kTied = 0.56;
    const auto reach = [](double below) { return 0.96 - 0.44 * std::exp(-(below - kTied) * (below - kTied) / (below < kTied ? 0.075 : 0.022)) - 0.06 * below; };
    const double turned = 6 * roll(3, 21);
    const auto part = [&](double from, double to, int rows, const Paint& paint) {
        to_.surface(fine_ ? 36 : 12, fine_ ? rows * 2 : rows, paint, [&](double across, double b) {
            const double below = from + (to - from) * b, at = side > 0 ? 1 - across : across, much = reach(below);
            const double bends = turned + 0.8 * std::sin(below * 3.4 + turned), wave = std::sin(at * 2 * kPi * kFolds + bends);
            const double x = outer + (inner - outer) * (at * much) + 0.35 * std::sin(below * 4 + turned), z = kOut + (0.50 + 0.25 * below) * wave - 0.9 * below;
            return Vector{x, high + 0.3 + (low - high) * below, z};
        });
    };
    const Paint linen = painted(colour, Matter::kCloth, 0.66, 0.9), band = painted(stripe, Matter::kCloth, 0.74, 0.9);
    part(0, 0.80, fine_ ? 5 : 3, linen);
    part(0.80, 0.885, 1, band);
    part(0.885, 1, 1, linen);
    // What ties it is a strip of the same stuff as its band, from a peg beside the window.
    const double tied = high + 0.3 + (low - high) * kTied, till = outer + (inner - outer) * reach(kTied);
    knob({outer - side * 0.2, tied - 0.5, 1.2}, {0.8, 0.8, 1.0}, oak(PaintBox::kUmber, 1));
    to_.surface(fine_ ? 10 : 4, fine_ ? 2 : 1, painted(stripe, Matter::kCloth, 0.80, 1), [&](double across, double below) {
        const double at = side > 0 ? 1 - across : across;
        return Vector{outer + (till - outer) * (at * 1.10 - 0.05), tied - 0.9 + 1.7 * below + 0.8 * std::sin(kPi * at), kOut - 0.4 + 1.15 * std::sin(kPi * at) + 0.2 * std::sin(kPi * below)};
    });
}

// Thyme and parsley in a trough of thin boards. Nobody would carry that away.
void Trim::herbs(double middle) {
    constexpr double kWide = 6.8, kHigh = 3.4, kFront = 4.6, kBack = 1.4;
    const double foot = tall_ + kFrame - 0.9;
    const Paint earth = painted(PaintBox::kBark, Matter::kEarth, 0.8, 1);
    to_.block({middle - kWide + 0.4, foot - kHigh + 0.5, kBack}, {middle + kWide - 0.4, foot, kFront - 0.4}, edge(0.2), earth);
    const int plants = fine_ ? 26 : 12;
    const auto grow = [&](int i, bool in_front) {
        const double across = (i + 0.5) / plants, x = middle + (across * 2 - 1) * (kWide - 1.1), z = in_front ? kFront - 1.2 : kBack + 0.6 + 0.8 * roll(i, 31);
        if ((i % 2 == 0) != in_front) return;
        const double tall = 2.2 + 2.6 * roll(i, 32), leans = 1.6 * (roll(i, 33) - 0.5), top = foot - kHigh - tall;
        const bool is_thyme = across < 0.52;
        const PaintBox::Colour colour = is_thyme ? PaintBox::kForest : roll(i, 38) < 0.5 ? PaintBox::kLeaf : PaintBox::kForest;
        const auto leaf = [&](double light) { return painted(colour, Matter::kLeaves, light * (0.8 + 0.3 * roll(i, 34)), 0.8); };
        if (!fine_) {
            // From so far away three small faces that look into the room are a plant. Whole leaves would cost more than all else at this wall.
            for (int j = 0; j < 3; j++) {
                const double up = (j + 0.7) / 3, size = is_thyme ? 1.0 : 1.3, at = x + leans * up + (j % 2 ? 0.7 : -0.7) * (1.1 - up), high = foot - kHigh + 0.6 - (tall + 0.6) * up;
                to_.surface(1, 1, leaf(0.55 + 0.5 * up), [&](double wide, double below) { return Vector{at + (wide * 2 - 1) * size * (below > 0 ? 0.55 : 1), high + (below * 2 - 1) * size * 0.8, z + 0.3 + 0.2 * j}; });
            }
            return;
        }
        to_.rod({{{x, foot - kHigh + 0.6, z}, 0.2}, {{x + leans, top + 0.4, z + 0.3}, 0.14}}, leaf(0.6));
        // Small leaves all along its stalk, the lower ones in the shade of the others
        constexpr int kLeaves = 6;
        for (int j = 0; j < kLeaves; j++) {
            const double up = (j + 0.8) / kLeaves, size = (is_thyme ? 0.42 : 0.62) * (1.15 - 0.4 * up), way = j % 2 ? 1 : -1, off = way * (is_thyme ? 0.6 : 0.85) * (1.2 - 0.6 * up);
            to_.ball({x + leans * up + off, foot - kHigh + 0.6 - (tall + 0.4) * up, z + 0.3 + 0.7 * (roll(i * 7 + j, 36) - 0.4)}, {size * 1.4, size * 0.75, size}, leaf(0.55 + 0.5 * up));
        }
        if (is_thyme && roll(i, 37) < 0.5) to_.ball({x + leans, top - 0.1, z + 0.5}, {0.42, 0.42, 0.42}, painted(PaintBox::kPaleMauve, Matter::kLeaves, 0.85, 1));
    };
    for (int i = 0; i < plants; i++) grow(i, false);
    to_.block({middle - kWide, foot - kHigh, kFront - 0.7}, {middle + kWide, foot, kFront}, edge(0.25), oak(PaintBox::kHoney, 0.62));
    for (const int end : {-1, 1}) to_.block({middle + end * kWide - 0.4, foot - kHigh - 0.4, kBack - 0.4}, {middle + end * kWide + 0.4, foot, kFront + 0.25}, edge(0.2), oak(PaintBox::kHoney, 0.52));
    for (int i = 0; i < plants; i++) grow(i, true);
}

ModelSpace space_at(const RoomWindow& window) {
    const auto vector = [](const RoomWindow::Way& way) { return Vector{way.x, way.y, way.z}; };
    const bool is_aside = window.side == WallFrame::kWest || window.side == WallFrame::kEast;
    ModelSpace space;
    space.corner = vector(window.middle);
    space.right = vector(window.along);
    space.down = vector(window.down);
    space.out = vector(window.out) * (is_aside ? kFlat : 1);
    space.light = 0.88;
    space.light_down = -0.004;
    space.least = 0.5;
    return space;
}

}  // namespace

void trim_windows(PropBuilder& to, const RoomWindows& windows, const HouseRoom& home) {
    int which = 0;
    for (const RoomWindow& window : windows.all) {
        const HouseRoom::AtWindow has = which < HouseRoom::kWindows ? home.windows[which] : HouseRoom::AtWindow{};
        which++;
        // From above one sees no more of a wall in the south than its top.
        if (window.style != RoomWindow::kLattice || (window.side == WallFrame::kSouth && !AllAround::is_on())) continue;
        std::vector<Corner> corners;
        Trim trim(space_at(window), body_of(window.style), home.room * 7 + which, to.is_fine(), corners);
        trim.frame();
        trim.sill();
        if (has.herbs) trim.herbs(has.cloth > 0 ? -4.5 : 4.5);
        if (has.cloth) trim.cloth(has.cloth, home.cloth, home.stripe);
        to.add_body(PropBuilder::on_house_wall(to.row_of(window.middle.y)), corners);
    }
}

}  // namespace beyond
