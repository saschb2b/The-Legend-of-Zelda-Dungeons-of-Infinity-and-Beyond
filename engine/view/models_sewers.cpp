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

// A drain: two bars stand and two lie in a riveted frame.
void add_drain(Modeller& to) {
    const Paint light{4, 10, Matter::kIron}, frame{2, 17, Matter::kIron}, shade{8, 12, Matter::kIron}, bars{15, 10, Matter::kIron}, dark{6, 15, Matter::kStone, 0.6};
    to.plate(softened({{3.2, 21}, {3.2, 11.4}, {28.8, 11.4}, {28.8, 21}, {26, 23.8}, {6, 23.8}}, 1), {16, 17}, 0, 0.3, 0.1, dark);
    for (const double y : {17.5, 21.5}) to.rod({{{4, y, 0.9}, 0.6}, {{28, y, 0.9}, 0.6}}, bars);
    for (const double x : {12.0, 20.0}) to.block({x - 1.1, 11.6, 0.4}, {x + 1.1, 23.8, 2.2}, 0.7, bars);
    for (const double side : {-1.0, 1.0}) {
        const double near = 16 + side * 12, far = 16 + side * 15.3;
        to.rod({{{16 + side * 13.6, 19, 0.8}, 1.6}, {{16 + side * 12.8, 21.4, 0.8}, 1.5}, {{16 + side * 10.8, 23.4, 0.8}, 1.3}}, frame);
        to.block({std::fmin(near, far), 10, -1}, {std::fmax(near, far), 20.4, 2.4}, 1, frame);
    }
    to.block({0.6, 8.2, -1}, {31.4, 12.6, 3}, 1.1, frame);
    to.block({3.6, 11.9, 0}, {28.4, 13.2, 2.4}, 0.5, shade);
    for (const double x : {10.5, 21.5}) to.block({x - 0.35, 9.4, 1}, {x + 0.35, 12, 3.15}, 0.1, dark);
    if (to.is_fine()) {
        for (const double x : {4.6, 8.4, 13.6, 18.4, 23.6, 27.4}) to.ball({x, 10.4, 3}, {0.65, 0.65, 0.5}, light);
    }
}

}  // namespace

const FloorModels kSewersModels{{add_broken_pipes, add_whole_pipes, nullptr, add_pedestal}, {add_mouth, add_drain}};

}  // namespace beyond
