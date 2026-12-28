// The sewers: pipes that come out of the floor, the end of one in the wall, and a drain with bars.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"
#include "view/sculpted.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

struct PipeTones {
    Paint pipe, collar, foot, dark;
};
constexpr double kPipe = 2.5, kPipeHigh = 6.6;  // half of its thickness, and how high its middle lies

// A ring with flat ends
void add_collar(Modeller& to, double x, double y, double wide, const Paint& paint) {
    const auto at = [&](double along) { return Vector{x + along, y, kPipeHigh}; };
    to.rod({{at(-wide), kPipe}, {at(-wide + 0.1), kPipe + 0.8}, {at(wide - 0.1), kPipe + 0.8}, {at(wide), kPipe}}, paint);
}

// Up from the floor, across, and down again
void add_pipe(Modeller& to, double y, bool is_broken, const PipeTones& tones) {
    for (const double side : {-1.0, 1.0}) {
        const double x = 16 + side * 12.6;
        to.turned(x, y + 3, {{3.7, 0}, {3.8, 0.8}, {3.3, 1.8}, {2.9, 2}}, tones.foot);
    }
    const auto bend = [&](double side, double until) {
        const auto x = [&](double far) { return 16 + side * far; };
        to.rod({{{x(12.6), y + 2.6, 2.3}, kPipe}, {{x(12.7), y + 2, 3.6}, kPipe}, {{x(11.8), y + 0.7, 5.6}, kPipe}, {{x(9.6), y, kPipeHigh}, kPipe}, {{x(until), y, kPipeHigh}, kPipe}}, tones.pipe);
        if (!is_broken) return;
        // Its end is torn, and one looks into it.
        to.ball({x(until), y, kPipeHigh + 0.3}, {0.5, 1.9, 1.9}, tones.dark);
        for (const double turn : {0.2, 1.4, 2.5}) {
            const double way = std::cos(turn), up = std::sin(turn);
            to.rod({{{x(until + 0.6), y + way * 2.1, kPipeHigh + up * 2.1}, 0.6}, {{x(until - 1.1), y + way * 2.7, kPipeHigh + up * 2.7}, 0.24}}, tones.pipe);
        }
    };
    // Where two halves meet, a collar lies over them.
    bend(-1, is_broken ? 4 : -6);
    bend(1, is_broken ? 3 : 6.2);
    for (const double side : {-1.0, 1.0}) add_collar(to, 16 + side * 6.6, y, 1.2, tones.collar);
}

void add_pipes(Modeller& to, bool is_broken) {
    // Copper keeps its colour in the light of an area, like gold.
    const PipeTones tones{{7, 3, Matter::kGold}, {9, 3, Matter::kSteel, 0.92}, {1, 10, Matter::kGold}, {13, 9, Matter::kStone, 0.5}};
    add_pipe(to, 7, false, tones);
    add_pipe(to, 16, is_broken, tones);
    add_pipe(to, 25, false, tones);
}
void add_broken_pipes(Modeller& to) { add_pipes(to, true); }
void add_whole_pipes(Modeller& to) { add_pipes(to, false); }

// The end of a pipe: a thick ring with eight sides around a dark opening, with a pale line on its upper half and a joint at each corner
void add_mouth(Modeller& to) {
    const Paint light{14, 6, Matter::kStone}, mid{14, 5, Matter::kStone}, dark{9, 14, Matter::kStone, 0.6};
    to.plate(softened({{7, 9.6}, {11, 6.6}, {21, 6.6}, {25, 9.6}, {25, 16.8}, {21, 19.4}, {11, 19.4}, {7, 16.8}}, 1), {16, 13}, 0, 0.3, 0.1, dark);
    Arch ring(to, {{6.2, 9.4}, {10.2, 5.8}, {21.8, 5.8}, {25.8, 9.4}, {25.8, 16.8}, {21.8, 20.2}, {10.2, 20.2}, {6.2, 16.8}}, true, 0.2, 2.6);
    ring.body(mid);
    ring.line(-0.4, 3.4, -0.35, 0.6, light);
    for (const double where : {-0.4, 1.0, 2.0, 3.4, 4.0, 5.0, 6.0, 7.0}) ring.joint(where, dark);
}

// A row of something flat: where it begins and ends there.
struct Span {
    double y, left, right;
};

constexpr double kWorn = 0.42;  // so wide is an edge ground off, which catches the light

// A flat bar that stands before the wall, from its foot to its top: its front, and in the near level its edges and its sides, which go back to `back`
void add_upright(Modeller& to, const std::vector<Span>& rows, double back, double front, const Paint& paint) {
    const double low = front - 0.6 * (front - back);
    const std::vector<Dot> fine{{0, back}, {0, low}, {kWorn, front}, {-kWorn, front}, {0, low}, {0, back}}, far{{0, front}, {0, front}};
    const std::vector<Dot>& edges = to.is_fine() ? fine : far;
    const int columns = static_cast<int>(edges.size()) - 1, last = static_cast<int>(rows.size()) - 1;
    to.mantle(columns, last, paint, [&](double across, double above) {
        const Span& row = rows[static_cast<size_t>(std::lround(above * last))];
        const int edge = static_cast<int>(std::lround(across * columns));
        const Dot& at = edges[static_cast<size_t>(edge)];
        return Vector{(2 * edge < columns ? row.left : row.right) + at.x, row.y, at.y};
    });
}

// A thin one that lies: its front, and in the near level its upper edge, which is ground off as far as `back` and catches the light
void add_level(Modeller& to, const Span& lower, const Span& upper, double back, double front, const Paint& paint) {
    constexpr double kFlat = 0.55;  // so much of it is flat
    const int rows = to.is_fine() ? 2 : 1;
    to.mantle(1, rows, paint, [&](double across, double above) {
        const int row = static_cast<int>(std::lround(above * rows));
        const double part = row == 0 ? 0 : row < rows ? kFlat : 1, low = across < 0.5 ? lower.left : lower.right, high = across < 0.5 ? upper.left : upper.right;
        return Vector{low + (high - low) * part, lower.y + (upper.y - lower.y) * part, row == 2 ? back : front};
    });
}

// The forged head of a rivet: four slopes and a flat top
void add_rivet(Modeller& to, const Vector& at, double wide, const Paint& paint) {
    constexpr double kTall = 0.8, kTop = 0.52, kHigh = 0.45;  // beside how wide it is, and how high it stands out
    const auto corner = [&](int number, bool top) {
        const double part = wide * (top ? kTop : 1);
        return Vector{at.x + (number % 4 == 1 || number % 4 == 2 ? part : -part), at.y + (number % 4 > 1 ? part : -part) * kTall, at.z + (top ? kHigh : 0)};
    };
    to.mantle(4, 1, paint, [&](double across, double above) { return corner(4 - static_cast<int>(std::lround(across * 4)), above > 0.5); });
    to.surface(1, 1, paint, [&](double across, double below) { return corner(below < 0.5 ? (across < 0.5 ? 0 : 1) : (across < 0.5 ? 3 : 2), true); });
}

// The mouth of a drain in the wall, dry and black, behind a grating of rusty iron: a frame that bends inwards below and a beam of three pieces, and in it two flat bars that stand before
// two thin ones that lie. All of it stands on the ledge of the bricks and is cut off there (docs/readings/sewers-drain.md).
void add_drain(Modeller& to) {
    const Paint beam{2, 17, Matter::kIron, 1, 1}, frame{2, 17, Matter::kIron, 0.92, 0.7}, bars{15, 10, Matter::kIron, 0.84, 0.8}, head{4, 10, Matter::kIron, 1, 1}, dark{6, 15, Matter::kStone, 0.5, 1};
    // The ledge, the lower side of the beam and its upper one, and what the left and the right end of a row are together
    constexpr double kFoot = 24, kBeam = 10.45, kTop = 7.45, kRight = 32;
    // So far before the wall are the hole, what lies in it, what stands in it, the frame and the beam: more than the stones there, 0.7 at the foot and 2 beside the beam.
    constexpr double kHole = 0.78, kBehind = 0.8, kLying = 1.1, kStanding = 1.3, kFrame = 1.55, kBefore = 2.35, kGround = 0.3;
    const bool is_fine = to.is_fine();
    // The frame's left side, from its foot up. The right one is the same.
    std::vector<Span> side{{kFoot, 3.2, 6.4}, {21.8, 2.4, 5.6}, {19.9, 1.45, 4.55}, {18.2, 1, 4}, {kBeam, 1, 4}};
    if (!is_fine) {
        side.erase(side.begin() + 1);
        side.back().y = kTop + 1.3;  // It goes on behind the beam, which has neither ends nor a lower side there.
    }
    const auto inner = [&](double y) {  // where it ends in a row
        size_t at = 1;
        while (at + 1 < side.size() && side[at].y > y) at++;
        const Span &below = side[at - 1], &above = side[at];
        return below.right + (above.right - below.right) * (below.y - y) / (below.y - above.y);
    };
    // The hole. It ends behind the frame and the beam.
    constexpr double kHidden = 0.6;
    const int parts = static_cast<int>(side.size()) - 1;
    to.surface(1, parts, dark, [&](double across, double below) {
        const int down = static_cast<int>(std::lround(below * parts));
        const Span& row = side[static_cast<size_t>(parts - down)];
        const double left = row.left + kHidden;
        return Vector{across < 0.5 ? left : kRight - left, down == 0 ? kBeam - kHidden : row.y, kHole};
    });
    for (const double y : {17.3, 21.3}) {
        const double low = inner(y), high = inner(y - 1);
        if (!is_fine) {
            add_level(to, {y, low, kRight - low}, {y - 1, high, kRight - high}, kBehind, kLying, bars);
            continue;
        }
        // Piece by piece between what stands
        const Span ends[][2] = {{{y, low, 11}, {y - 1, high, 11}}, {{y, 13, 19}, {y - 1, 13, 19}}, {{y, 21, kRight - low}, {y - 1, 21, kRight - high}}};
        for (const auto& piece : ends) add_level(to, piece[0], piece[1], kBehind, kLying, bars);
    }
    for (const double x : {11.0, 19.0}) add_upright(to, {{kFoot, x, x + 2}, {kBeam, x, x + 2}}, kBehind, kStanding, bars);
    std::vector<Span> other;
    for (const Span& row : side) other.push_back({row.y, kRight - row.right, kRight - row.left});
    add_upright(to, side, kBehind, kFrame, frame);
    add_upright(to, other, kBehind, kFrame, frame);
    // The beam, with a groove where two of its pieces meet. Its upper corners are cut off as far as this, and in the near level its edge above is ground.
    constexpr double kLow = 1, kIn = 2.1, kCut = 1.15, kGroove = 0.5, kDeep = 0.6;
    const double worn = is_fine ? kWorn : 0, edge = is_fine ? kBefore - kGround : kBefore;
    const auto top_at = [&](double x) { return x < kIn || x > kRight - kIn ? kTop + kCut : kTop; };
    // Its front from the left to the right, below and above, there with both ends in the near level. Of a groove the far level has only the side that lies in the shade.
    std::vector<Dot> low{{kLow, kBefore}};
    for (const double x : {10.5, 21.5}) low.insert(low.end(), {{x - kGroove, kBefore}, {x, kBefore - kDeep}, {is_fine ? x + kGroove : x, kBefore}});
    low.push_back({kRight - kLow, kBefore});
    std::vector<Dot> front = low;
    front.insert(front.begin() + 1, {kIn, kBefore});
    front.insert(front.end() - 1, {kRight - kIn, kBefore});
    if (is_fine) {
        front.insert(front.begin(), {kLow, kBehind});
        front.push_back({kRight - kLow, kBehind});
    }
    const std::vector<double> crown{kLow, kIn, kRight - kIn, kRight - kLow};
    to.surface(3, 1, beam, [&](double across, double down) {
        const double x = crown[static_cast<size_t>(std::lround(across * 3))];
        return Vector{x, top_at(x), down < 0.5 ? kBehind : edge};
    });
    if (is_fine) {
        // Its lower side comes before its front, which hides it, and has the grooves as well: one looks down into them.
        const int count = static_cast<int>(low.size()) - 1;
        to.surface(count, 1, beam, [&](double across, double down) {
            const Dot& at = low[static_cast<size_t>(std::lround(across * count))];
            return Vector{at.x, kBeam, down < 0.5 ? at.y : kBehind};
        });
    }
    const int columns = static_cast<int>(front.size()) - 1, rows = is_fine ? 2 : 1;
    to.mantle(columns, rows, beam, [&](double across, double above) {
        const Dot& at = front[static_cast<size_t>(std::lround(across * columns))];
        const int row = static_cast<int>(std::lround(above * rows));
        if (row == 0) return Vector{at.x == kIn ? kLow : at.x == kRight - kIn ? kRight - kLow : at.x, kBeam, at.y};
        return Vector{at.x, top_at(at.x) + (row < rows ? worn : 0), row == 2 ? std::fmin(at.y, edge) : at.y};
    });
    if (!is_fine) return;
    for (const double x : {4.7, 8.2, 13.2, 18.8, 23.8, 27.3}) add_rivet(to, {x, (kBeam + kTop + worn) / 2, kBefore}, 0.95, head);
    for (const double x : {12.0, 20.0}) {
        for (const double y : {16.8, 20.8}) add_rivet(to, {x, y, kStanding}, 0.7, head);
    }
}

}  // namespace

const FloorModels kSewersModels{{add_broken_pipes, add_whole_pipes, nullptr, add_pedestal}, {add_mouth, add_drain}};

}  // namespace beyond
