#include "view/parapets.h"

#include <algorithm>

#include "view/along.h"
#include "view/carvings.h"
#include "view/chance.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

enum class Sort : uint8_t { kBall, kStud, kPyramid };  // what its pillars carry
struct Kind {
    Sort sort;
    Matter::Kind matter;
};
// Castle, basement, prison, catacombs, sewers, caves, Lanmola, ruins, temple, mines, Moldorm, fortress
constexpr Kind kParapets[kFloorKinds] = {
    {Sort::kBall, Matter::kStone}, {Sort::kBall, Matter::kStone}, {Sort::kBall, Matter::kStone}, {Sort::kPyramid, Matter::kStone},
    {Sort::kBall, Matter::kStone}, {Sort::kPyramid, Matter::kStone}, {Sort::kStud, Matter::kStone}, {Sort::kBall, Matter::kStone},
    {Sort::kPyramid, Matter::kGlaze}, {Sort::kStud, Matter::kWood}, {Sort::kBall, Matter::kRough}, {Sort::kPyramid, Matter::kMarble},
};

struct Tones {
    Paint dark, shade, mid, light;
};
// Where the drawings of all kinds have these colours, from the darkest to the palest.
Tones tones_of(Parapet::Form form, const Kind& kind, double quiet) {
    const auto paint = [&](int column, int row, double light) {
        return Paint{static_cast<double>(column), static_cast<double>(row), kind.matter, light * quiet, 0.6};
    };
    // It lies in the middle of a room, where nothing keeps the light from it. The palest colour is that of its edges.
    constexpr double kDark = 0.8, kMid = 0.62, kLight = 0.55;
    if (form == Parapet::kAcross) return {paint(3, 17, kDark), paint(0, 13, kDark), paint(3, 12, kMid), paint(3, 5, kLight)};
    if (form == Parapet::kAlong) return {paint(1, 2, kDark), paint(3, 7, kDark), paint(5, 7, kMid), paint(7, 2, kLight)};
    return {paint(1, 15, kDark), kind.sort == Sort::kPyramid ? paint(4, 12, kDark) : paint(3, 14, kDark), paint(3, 12, kMid), paint(6, 3, kLight)};
}

constexpr double kBody = 6.8, kHigh = 10, kJoint = 0.14;  // where the coping lies on its stones, and where it ends

// Stones of unequal length beside each other. `add(from, until, by)` gets chances that belong to each of them.
template <typename Add>
void add_stones(double long_, double least, double most, int seed, Add&& add) {
    double from = 0;
    for (int number = 0; from < long_; number++) {
        const auto by = [&](int which) { return chance(seed, number, which); };
        double until = from + least + (most - least) * by(20);
        if (long_ - until < least) until = long_;
        add(from + kJoint, until - kJoint, by);
        from = until;
    }
}

// A kerb, two courses of stones and a coping
void add_wall(Along& piece, double half, const Kind& kind, const Tones& tones, int seed) {
    const double long_ = piece.length();
    const auto lit = [](Paint paint, double part) { return paint.light *= part, paint; };
    piece.block(0, long_, half, 0, 2.2, 0.7, tones.dark);
    if (piece.to().is_fine()) {
        for (const int course : {0, 1}) {
            add_stones(long_, 4.5, 9, seed + course, [&](double from, double until, const auto& by) {
                piece.block(from, until, half - 0.9 - 0.5 * by(1), course ? 4.3 : 1.8, course ? kBody + 0.4 : 4.4, 0.5, lit(by(2) > 0.6 ? tones.mid : tones.shade, 0.82 + 0.18 * by(3)));
            });
        }
    } else {
        piece.block(0, long_, half - 1, 1.8, kBody + 0.4, 0.5, tones.shade);
    }
    const bool is_cushion = kind.sort == Sort::kPyramid;
    add_stones(long_, is_cushion ? 8 : 9, is_cushion ? 8.01 : 15, seed + 2, [&](double from, double until, const auto& by) {
        const double gap = is_cushion ? 0.25 : 0;
        piece.block(from + gap, until - gap, half + 0.1 - 0.3 * by(1), kBody, kHigh - 0.4 * by(2), is_cushion ? 2.6 : 1.6, lit(tones.mid, 0.86 + 0.14 * by(3)), is_cushion ? 0.5 : 0.2);
    });
}

void add_pillar(Modeller& to, const Kind& kind, const Tones& tones, int seed) {
    constexpr double kX = 8, kY = 16, kSlab = 12.2;
    const auto by = [&](int which) { return chance(seed, which, 22); };
    const auto square = [&](double half, double low, double high, double round, const Paint& paint, double bulge = 0) {
        to.block({kX - half, kY - half, low}, {kX + half, kY + half, high}, round, paint, bulge);
    };
    square(7.7, 0, 2.8, 0.9, tones.shade);
    if (to.is_fine()) {
        const double joint = 5.6 + 1.4 * by(0);
        square(6.3 - 0.3 * by(1), 2.4, joint - kJoint, 0.7, tones.mid);
        square(6.3 - 0.3 * by(2), joint, 9.6, 0.7, tones.shade);
    } else {
        square(6.2, 2.4, 9.6, 0.7, tones.shade);
    }
    square(7.6, 9.4, kSlab, 1, tones.mid);
    switch (kind.sort) {
        case Sort::kBall:
            to.turned(kX, kY, {{3.6, kSlab - 0.3}, {3.7, kSlab + 0.7}, {2.9, kSlab + 1.1}, {4.3, kSlab + 2.2}, {4.9, kSlab + 3.9}, {4.4, kSlab + 5.7}, {2.7, kSlab + 7.2}, {0.2, kSlab + 7.8}}, tones.mid);
            break;
        case Sort::kStud:
            square(5, kSlab - 0.2, kSlab + 1.6, 0.6, tones.shade);
            square(3.6, kSlab + 1.4, kSlab + 4.6, 0.9, tones.mid, 0.3);
            break;
        case Sort::kPyramid:
            to.tapered({kX - 5.8, kY - 5.8, kX + 5.8, kY + 5.8, kSlab - 0.2}, {kX - 1.5, kY - 1.5, kX + 1.5, kY + 1.5, kSlab + 4.4}, 0.4, tones.mid);
            to.ball({kX, kY, kSlab + 5.2}, {1.9, 1.9, 1.9}, tones.light);
            break;
    }
}

constexpr double kAcrossTop = 9.4, kAcrossBottom = 22.2, kAlongLeft = 1.2, kAlongRight = 14.8, kAlongTop = 8;

}  // namespace

ParapetFoot parapet_foot(const Parapet& parapet) {
    const double long_ = parapet.tiles * 8.0;
    switch (parapet.form) {
        case Parapet::kAcross: return {0, kAcrossTop, long_, kAcrossBottom, kHigh};
        case Parapet::kAlong: return {kAlongLeft, kAlongTop, kAlongRight, kAlongTop + long_, kHigh};
        case Parapet::kPillar: return {0.3, 8.3, 15.7, 23.7, 20};
        default: return {0, 0, 0, 0, 0};
    }
}

void build_parapet(Modeller& to, const Parapet& parapet) {
    if (parapet.form == Parapet::kRest) return;
    const int number = std::clamp(parapet.kind, 0, kFloorKinds - 1);
    const Kind& kind = kParapets[number];
    const Tones tones = tones_of(parapet.form, kind, kQuiet[number]);
    if (parapet.form == Parapet::kPillar) return add_pillar(to, kind, tones, parapet.seed);
    const bool across = parapet.form == Parapet::kAcross;
    const ParapetFoot foot = parapet_foot(parapet);
    const double low = across ? foot.top : foot.left, high = across ? foot.bottom : foot.right, middle = (low + high) / 2;
    Along piece(to, across ? Vector{0, middle, 0} : Vector{middle, foot.top, 0}, across, across ? foot.right : foot.bottom - foot.top);
    add_wall(piece, (high - low) / 2, kind, tones, parapet.seed);
}

}  // namespace beyond
