// The sewers: pipes that come out of the floor, the end of one in the wall, and a drain with bars.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"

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
    const PipeTones tones{{14, 3, Matter::kIron}, {9, 5, Matter::kIron}, {9, 6, Matter::kIron}, {13, 9, Matter::kStone, 0.5}};
    add_pipe(to, 7, false, tones);
    add_pipe(to, 16, is_broken, tones);
    add_pipe(to, 25, false, tones);
}
void add_broken_pipes(Modeller& to) { add_pipes(to, true); }
void add_whole_pipes(Modeller& to) { add_pipes(to, false); }

// The end of a wide pipe, with a ring of stones and bolts around it
void add_mouth(Modeller& to) {
    const Paint light{12, 6, Matter::kStone, 0.86}, mid{12, 4, Matter::kStone}, shade{5, 14, Matter::kStone}, dark{12, 12, Matter::kStone, 0.6}, iron{5, 14, Matter::kIron};
    constexpr double kTurn = 3.14159265 / 8;
    const Dot middle{16, 13.2};
    const auto at = [&](double turn, double far) { return Dot{middle.x + std::sin(turn) * far, middle.y - std::cos(turn) * far * 0.88}; };
    to.plate(oval(middle, 8.6, 7.6, 18), middle, 0, 0.4, 0.2, dark);
    for (int i = 0; i < 8; i++) {
        const double turn = i * 2 * kTurn, half = kTurn * 0.95;
        to.plate({at(turn - half, 8), at(turn - half, 12), at(turn, 12.2), at(turn + half, 12), at(turn + half, 8), at(turn, 7.8)}, at(turn, 10), -0.6, 2.4, 0.7, i % 2 ? shade : mid);
    }
    to.cord(oval(middle, 8.3, 7.3, 18), 2, 0.8, iron);
    for (int i = 0; i < 8; i++) {
        const Dot bolt = at((i + 0.5) * 2 * kTurn, 10.2);
        to.ball({bolt.x, bolt.y, 2.2}, {0.9, 0.9, 0.7}, light);
    }
}

// A low arch at the foot of the wall, closed with bars
void add_drain(Modeller& to) {
    const Paint light{4, 10, Matter::kStone}, frame{1, 11, Matter::kStone}, bars{12, 9, Matter::kIron}, dark{6, 14, Matter::kStone, 0.6};
    const Outline opening = softened({{5.2, 23.6}, {4.2, 18}, {4.8, 13}, {8, 11}, {24, 11}, {27.2, 13}, {27.8, 18}, {26.8, 23.6}}, 1);
    to.plate(opening, {16, 17}, 0, 0.3, 0.1, dark);
    for (const double y : {17.4, 21.4}) to.rod({{{4.8, y, 0.8}, 0.5}, {{27.2, y, 0.8}, 0.5}}, bars);
    for (const double x : {8.0, 12.0, 16.0, 20.0, 24.0}) to.rod({{{x, 11.6, 1.5}, 0.75}, {{x, 23.4, 1.5}, 0.75}}, bars);
    for (const double side : {-1.0, 1.0}) {
        const auto stone = [&](double near, double far, double top, double bottom, double out, const Paint& paint) {
            to.block({16 + std::fmin(side * near, side * far), top, -1}, {16 + std::fmax(side * near, side * far), bottom, out}, 0.7, paint);
        };
        stone(11.4, 15.2, 18.8, 23.8, 2.6, frame);
        stone(11.8, 15.4, 13.4, 19, 2.3, light);
        stone(5.6, 14.8, 8.6, 13, 2.6, frame);
    }
    to.block({10.2, 8, -1}, {21.8, 12.4, 3}, 0.8, light);
}

}  // namespace

const FloorModels kSewersModels{{add_broken_pipes, add_whole_pipes, nullptr, add_pedestal}, {add_mouth, add_drain}};

}  // namespace beyond
