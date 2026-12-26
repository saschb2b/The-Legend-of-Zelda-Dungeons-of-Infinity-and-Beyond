#include "view/weathercock.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/wind.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Knot = Modeller::Knot;
using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846;

constexpr double kLeans = 0.34;                     // back, so that one sees the bird as it is drawn
constexpr double kColumn = 15.5, kRow = 23.5;       // the end of the pole in the drawing

double mix(double a, double b, double part) { return a + (b - a) * part; }
double ease(double part) {
    part = std::clamp(part, 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

// What is seen at this pixel of the game's drawing, so far out towards the viewer. The further out, the further down one sees it.
constexpr Vector at(double column, double row, double out = 0) { return {column - kColumn, (row - kRow) * 1.05 - 0.74 * out, out}; }

// --- Its body --------------------------------------------------------------------------------------------------------

// One curve from its tail over belly and breast into the neck and the bowed head. These are slices through it: the pixels of its lower and its upper
// edge, and half of its width there.
struct Slice {
    Dot lower, upper;
    double half;
};
constexpr Slice kSlices[] = {
    {{21.6, 10.8}, {21.8, 7.6}, 0.4}, {{19.8, 13.2}, {19.0, 7.6}, 1.5}, {{17.6, 15.8}, {15.8, 8.2}, 2.8}, {{14.6, 19.0}, {13.2, 9.0}, 3.7}, {{11.0, 20.6}, {11.8, 9.3}, 4.1},
    {{7.8, 19.2}, {11.0, 9.0}, 4.0}, {{5.5, 16.2}, {10.6, 8.2}, 3.5}, {{3.9, 13.0}, {10.0, 6.8}, 3.1}, {{2.2, 10.8}, {8.6, 5.0}, 3.2}, {{1.0, 8.8}, {5.8, 4.0}, 2.9},
    {{1.1, 6.6}, {3.0, 4.6}, 1.6}, {{1.8, 5.3}, {1.8, 5.3}, 0}};
constexpr int kLast = static_cast<int>(std::size(kSlices)) - 1;

double through(double before, double from, double to, double after, double t) {
    return 0.5 * (2 * from + (to - before) * t + (2 * before - 5 * from + 4 * to - after) * t * t + (3 * from - before - 3 * to + after) * t * t * t);
}

// A place on it: from the end of its tail to its forehead, and around it from the upper edge, 0, over the near side to the lower one, 1
Vector body_at(double along, double around) {
    const double part = std::clamp(along, 0.0, 1.0) * kLast;
    const int from = std::min(static_cast<int>(part), kLast - 1);
    const auto of = [&](int i) -> const Slice& { return kSlices[std::clamp(from + i, 0, kLast)]; };
    const auto curve = [&](auto&& pick) { return through(pick(of(-1)), pick(of(0)), pick(of(1)), pick(of(2)), part - from); };
    const double left = curve([](const Slice& one) { return one.lower.x; }), low = curve([](const Slice& one) { return one.lower.y; });
    const double right = curve([](const Slice& one) { return one.upper.x; }), high = curve([](const Slice& one) { return one.upper.y; });
    const double half = curve([](const Slice& one) { return one.half; }), turn = kPi * around, over = 0.5 - 0.5 * std::cos(turn);
    const Vector there = at(mix(right, left, over), mix(high, low, over));
    return {there.x, there.y, half * std::sin(turn)};
}

constexpr Vector kTail = at(22.6, 8.7, 0.2), kHub = at(28.2, 8.0, 1.6);

// In the space of the bird: from its tail through the middle of the wheel, and to the viewer in the plane of that.
Vector axle_of_bird() { return unit(kHub - kTail); }
Vector front_of_bird() {
    const Vector axle = axle_of_bird(), eye{0, 0.559 * std::sin(kLeans) - 0.829 * std::cos(kLeans), 0.559 * std::cos(kLeans) + 0.829 * std::sin(kLeans)};
    return unit(eye - axle * dot(axle, eye));
}
Vector in_room(const Vector& way) { return {way.x, way.y * std::sin(kLeans) + way.z * std::cos(kLeans), way.z * std::sin(kLeans) - way.y * std::cos(kLeans)}; }

Paint patina(PaintBox::Colour colour, double light) { return painted(colour, Matter::kIron, light, 0.9); }

// Out of the tail, in a sleeve
void add_axle(Modeller& bird) {
    const Vector axle = axle_of_bird();
    bird.rod({{kTail + axle * 0.6, 0.36}, {kHub, 0.36}}, patina(Box::kTeal, 0.9));
    bird.rod({{kTail - axle, 0.66}, {kTail + axle * 1.5, 0.56}}, painted(Box::kWornCopper, Matter::kIron, 0.8, 0.9));
}

// The half of it that one sees from the south. An eye that goes around it (AllAround) needs the other one, too: the same mirrored in the plane of the
// drawing, so that it has two wings.
class BirdMaker {
public:
    BirdMaker(const Modeller& to, double side) : to_(to), side_(side) {}
    void make();

private:
    struct Feather {
        Dot root, bend, tip;
        double wide, from, till;  // half of its width, and how far out it lies at both ends,
        double ridge;             // and how high its quill rises
    };
    void add_body();
    void add_feather(const Feather& one, const Paint& face);
    void add_wing();
    void add_shoulder();
    void add_tail();
    void add_crest();
    void add_face();
    Vector on_side(const Vector& there) const { return {there.x, there.y, there.z * side_}; }
    // A surface of this half, whose places are given for the near one
    template <typename Place>
    void lay(int columns, int rows, const Paint& paint, Place&& place) {
        to_.surface(columns, rows, paint, [&](double across, double below) { return on_side(place(side_ > 0 ? across : 1 - across, below)); });
    }

    Modeller to_;
    const double side_;  // 1 for the near half, and -1 for the far one
    const Paint body_ = painted(Box::kOldCopper, Matter::kGold, 1, 0.8), dark_ = painted(Box::kOldCopper, Matter::kGold, 0.72, 0.7), worn_ = painted(Box::kEmber, Matter::kArmour, 1, 1);
    const Paint clean_ = painted(Box::kWornCopper, Matter::kIron, 0.78, 0.45);
    const Paint green_ = painted(Box::kDarkStone, Matter::kStone, 0.6, 1);
};

// Hammered from one piece. Breast and belly are rubbed clean in a broad band, which narrows to both ends and lies between a green groove and the edge.
void BirdMaker::add_body() {
    constexpr double kFrom = 1.0 / 11, kTill = 8.0 / 11;  // of that band, where slices of both lie
    const bool fine = to_.is_fine();
    const int rows = fine ? 33 : 22, columns = fine ? 12 : 6, clean_rows = rows * 7 / 11;
    const auto border = [](double along) { return 1 - 0.40 * std::sqrt(std::max(std::sin(kPi * std::clamp((along - kFrom) / (kTill - kFrom), 0.0, 1.0)), 0.0)); };
    const auto within = [](double below) { return mix(kFrom, kTill, below); };
    const auto metal = [&](double across, double below) {
        const double lower = border(below), dent = fine && across < 0.99 ? chance(static_cast<int>(std::lround(across * columns)), static_cast<int>(std::lround(below * rows)), 77) - 0.5 : 0;
        return body_at(below, mix(-0.22, lower, across)) + Vector{0, -0.10 * dent, 0.22 * dent};
    };
    const auto band = [&](double across, double below) { return body_at(within(below), mix(border(within(below)), 1, across)); };
    const auto groove = [&](double across, double below) { return body_at(within(below), border(within(below)) + 0.03 * across - 0.02) + Vector{0, 0, 0.03}; };
    if (AllAround::is_on()) {
        lay(columns, rows, body_, metal);
        lay(fine ? 4 : 2, clean_rows, clean_, band);
        if (fine) lay(1, clean_rows, green_, groove);
        return;
    }
    to_.shell(columns, rows, body_, metal);
    to_.shell(fine ? 4 : 2, clean_rows, clean_, band);
    if (fine) to_.shell(1, clean_rows, green_, groove);
}

// A thin plate, bent along its quill. Its upper edge runs on to the tip, and the lower one rises to it. Where wind and rain get to its edge that is worn.
void BirdMaker::add_feather(const Feather& one, const Paint& face) {
    const auto quill = [&](double s) { return Dot{(1 - s) * (1 - s) * one.root.x + 2 * s * (1 - s) * one.bend.x + s * s * one.tip.x, (1 - s) * (1 - s) * one.root.y + 2 * s * (1 - s) * one.bend.y + s * s * one.tip.y}; };
    // `aside` is -1 at its upper edge and 1 at the lower one
    const auto place = [&](double s, double aside, double more, double less) {
        const Dot here = quill(s), before = quill(s - 0.02), after = quill(s + 0.02);
        const double size = std::hypot(after.x - before.x, after.y - before.y), down_x = -(after.y - before.y) / size, down_y = (after.x - before.x) / size;
        const double full = one.wide * (0.6 + 0.4 * ease(s / 0.5)), end = std::clamp((s - 0.72) / 0.28, 0.0, 1.0), half = full * std::sqrt(std::max(1 - end * end, 0.0));
        const double off = -0.55 * (full - half) + aside * half + more * (aside < 0 ? -1 : 1);
        return at(here.x + down_x * off, here.y + down_y * off, mix(one.from, one.till, ease(s)) + 0.30 * aside * half - less);
    };
    const int rows = to_.is_fine() ? 8 : 4;
    const auto along = [](double below) { return 1 - 0.995 * below * (0.55 + 0.45 * below); };  // more of them near its tip
    lay(1, rows, worn_, [&](double across, double below) { return place(along(below), -1, 0.30 * (1 - across), 0.5 * (1 - across)); });
    // Both halves of it meet at the quill in a ridge.
    lay(1, rows, face, [&](double across, double below) { return place(along(below), across - 1, 0, -one.ridge * across); });
    lay(1, rows, face, [&](double across, double below) { return place(along(below), across, 0, -one.ridge * (1 - across)); });
    if (AllAround::is_on()) lay(2, rows, dark_, [&](double across, double below) { return place(along(below), 1 - 2 * across, 0, 0.25); });  // and it has a back
}

void BirdMaker::add_tail() {
    constexpr Feather kFeathers[] = {{{15, 11}, {19, 8.6}, {24.4, 7.6}, 1.4, 1.2, 0.6, 0.4}, {{15, 12.6}, {19.4, 10.8}, {24.0, 9.5}, 1.4, 1.6, 0.9, 0.4}, {{14.4, 14.4}, {18.6, 13}, {22.9, 11.4}, 1.4, 2.0, 1.2, 0.4}};
    for (const Feather& one : kFeathers) add_feather(one, body_);
}

void BirdMaker::add_wing() {
    // The other one behind its back
    constexpr Feather kFar[] = {{{12, 9.4}, {15.6, 3.8}, {21.8, 3.0}, 1.3, -2.4, -2.8, 0.4}, {{12, 9.8}, {16, 5.4}, {21.4, 4.6}, 1.3, -2, -2.4, 0.4}};
    for (const Feather& one : kFar) add_feather(one, dark_);
    // Three rows of them, one over the other, each from its back down
    struct Row {
        int count;
        double far, wide, from, till, ridge;
    };
    constexpr Row kRows[] = {{5, 1.0, 1.55, 3.2, 4.4, 0.5}, {5, 0.69, 1.4, 3.9, 5.0, 0.42}, {4, 0.41, 1.4, 4.6, 5.4, 0.3}};
    constexpr Dot kShoulder{9.0, 12.2};
    for (const Row& row : kRows) {
        for (int i = 0; i < row.count; i++) {
            const double part = static_cast<double>(i) / (row.count - 1), away = part * part;
            const Dot tip{23.4 - 1.2 * part - 5.0 * away, 4.9 + 8.6 * part + 0.6 * away}, bend{15.4 - 1.6 * away, 5.0 + 9.4 * part};
            const auto nearer = [&](const Dot& there) { return Dot{mix(kShoulder.x, there.x, row.far), mix(kShoulder.y, there.y, row.far)}; };
            add_feather({{kShoulder.x + 0.8 - 0.4 * part, kShoulder.y - 1.2 + 2.6 * part}, nearer(bend), nearer(tip), row.wide, row.from, row.till, row.ridge}, body_);
        }
    }
}

void BirdMaker::add_crest() {
    constexpr Feather kFeathers[] = {{{5.6, 6.2}, {8.4, 3.6}, {12.0, 3.2}, 1.05, 0.2, 0, 0.4}, {{6.6, 7.2}, {9.2, 5.2}, {12.3, 5.1}, 1.05, 0.8, 0.6, 0.4}, {{7.4, 8.4}, {9.6, 7.0}, {11.8, 7.1}, 1.0, 1.4, 1.2, 0.4}};
    for (const Feather& one : kFeathers) add_feather(one, body_);
}

void BirdMaker::add_face() {
    const Paint pale = painted(Box::kPink, Matter::kArmour, 0.8, 0.8);
    // Its beak, which hangs straight down and ends in a point. Both halves have one together, in the middle.
    const bool around = AllAround::is_on();
    const auto beak = [&](double column, double row, double out, double thick) {
        const Vector there = at(column, row, out);
        return Knot{{there.x, there.y, around ? 0 : there.z}, thick * (around ? 1.25 : 1)};
    };
    if (side_ > 0) to_.rod({beak(4.0, 8.6, 1.5, 0.5), beak(2.9, 9.9, 1.4, 1.25), beak(1.9, 11.6, 1.6, 1.15), beak(1.4, 14, 1.5, 0.8), beak(1.25, 16.2, 1.2, 0.45), beak(1.3, 18.2, 0.9, 0.06)}, pale);
    // Its eye is a dark slit that lies in a pale ring, cut into the metal
    Modeller side = to_.set(on_side(at(4.0, 9.4, 3.0)), {side_, 0, 0}, {0, 1, 0}, {0, 0, side_});
    side.plate(oval({0, 0}, 1.25, 0.62, side.is_fine() ? 16 : 8), {0, 0}, -0.9, -0.1, 0, painted(Box::kBlack, Matter::kStone, 0.6, 0.6));
    side.surface(side.is_fine() ? 28 : 12, side.is_fine() ? 6 : 3, pale, [](double across, double below) {
        const double turn = 2 * kPi * across, x = std::cos(turn), y = std::sin(turn), in = ease(below);
        return Vector{x * mix(1.75, 1.0, in), y * mix(1.3, 0.42 * std::abs(y), in), below < 0.5 ? 0.5 * std::sin(kPi * below) - 0.1 : 0.4 - 0.5 * (2 * below - 1) * (2 * below - 1)};
    });
}

// The bone of its wing: a smooth edge over all of its feathers that rises from the breast, turns at the shoulder and runs out over the back. It has gone
// green where water stays behind it.
void BirdMaker::add_shoulder() {
    constexpr double kBone[][4] = {{11.4, 15.2, 4.6, 0.22}, {9.5, 14.4, 5.0, 0.40}, {8.7, 12.6, 5.2, 0.60}, {9.3, 10.7, 5.2, 0.66}, {11.2, 8.9, 5.0, 0.60},
                                   {14, 6.8, 4.7, 0.52}, {17.4, 5.0, 4.4, 0.42}, {20.6, 4.3, 4.2, 0.32}, {23.2, 4.35, 4.1, 0.14}};
    std::vector<Knot> bone, green;
    for (const auto& [column, row, out, thick] : kBone) {
        bone.push_back({on_side(at(column, row, out)), thick});
        if (column < 15) green.push_back({on_side(at(column + 0.26, row + 0.16, out - 0.1)), thick + 0.04});
    }
    if (to_.is_fine()) to_.rod(green, green_);
    to_.rod(bone, worn_);
}

void BirdMaker::make() {
    if (side_ > 0) add_axle(to_);
    add_crest();
    add_body();
    add_tail();
    add_wing();
    add_shoulder();
    add_face();
}

// --- The wheel -------------------------------------------------------------------------------------------------------

// Flat metal, a little twisted, on a wheel whose axle comes out of the drawing
void add_blade(Modeller& to, double angle, const Paint& paint, const Paint& edge) {
    const auto place = [&](double far, double aside, double more) {
        const double radius = mix(0.8, 6.0, far), turn = mix(1.05, 0.55, far), end = std::clamp((far - 0.78) / 0.22, 0.0, 1.0);
        const double half = mix(0.5, 1.25, ease(far / 0.7)) * std::sqrt(std::max(1 - end * end, 0.0)), across = aside * half + more;
        const double around = across * std::cos(turn), out = across * std::sin(turn);
        return Vector{std::cos(angle) * radius - std::sin(angle) * around, std::sin(angle) * radius + std::cos(angle) * around, out};
    };
    const int rows = to.is_fine() ? 7 : 4;
    const auto far = [](double below) { return 1 - 0.99 * below * (0.6 + 0.4 * below); };
    to.surface(2, rows, paint, [&](double across, double below) { return place(far(below), 2 * across - 1, 0); });
    to.surface(1, rows, edge, [&](double across, double below) { return place(far(below), -1, -0.28 * (1 - across)); });
    if (AllAround::is_on()) to.surface(2, rows, paint, [&](double across, double below) { return place(far(below), 1 - 2 * across, 0) - Vector{0, 0, 0.25}; });
}

void add_wheel(Modeller& bird) {
    const Paint blade = painted(Box::kMintStone, Matter::kIron, 1, 1), edge = painted(Box::kLightStone, Matter::kIron, 1, 1), hub = painted(Box::kStone, Matter::kIron, 0.9, 0.9);
    const Vector axle = axle_of_bird(), front = front_of_bird();
    Modeller wheel = bird.set(kHub, front, cross(axle, front), axle), turns = wheel.moving(Weathercock::kWheel);
    // The one behind it, those above and below, and the one before it, each at the beginning of its quarter
    for (const double quarter : {0.75, 0.25, 1.25}) add_blade(turns, kPi * quarter, blade, edge);
    if (AllAround::is_on()) wheel.turned(0, 0, {{0.01, -1.0}, {0.62, -1.0}}, hub);
    wheel.turned(0, 0, {{0.6, -1.0}, {0.95, -0.8}, {1.05, 0.5}, {0.8, 0.9}, {0.7, 1.2}, {0.3, 1.6}, {0.01, 1.7}}, hub);
    add_blade(turns, kPi * -0.25, blade, edge);
}

}  // namespace

void Weathercock::add(Modeller& to) {
    constexpr Vector pole = kPole;
    Modeller bird = to.leaning(pole, kLeans).moving(kBird);
    // A collar on the pole, and the stem of the bird in it
    const Paint collar = painted(Box::kDarkStone, Matter::kIron, 0.9, 0.9);
    to.turned(pole.x, pole.y, {{1.3, pole.z - 3.6}, {1.9, pole.z - 3.2}, {2.0, pole.z - 1.7}, {1.6, pole.z - 1.0}, {0.9, pole.z - 0.7}, {0.01, pole.z - 0.6}}, collar);
    bird.rod({{at(kColumn, 23.8), 0.95}, {at(kColumn, 22), 0.95}, {at(kColumn, 19.6), 1.05}, {at(kColumn - 0.2, 17.4), 1.25}}, painted(Box::kOldCopper, Matter::kGold, 1, 0.8));
    // The wheel is further away than its tail.
    if (AllAround::is_on()) BirdMaker(bird, -1).make();
    BirdMaker(bird, 1).make();
    add_wheel(bird);
}

Vector Weathercock::hub() { return in_room(kHub); }
Vector Weathercock::axle() { return in_room(axle_of_bird()); }

Weathercock::Turn Weathercock::turn(float x, float y, float time) {
    // In a lull the wheel still turns, once in three seconds. The bird follows the gusts, and is never quite at rest.
    constexpr double kLull = 0.034, kGust = 0.12, kQuarter = kPi / 2, kRound = 2 * kPi / 100000;  // after so many steps the time begins anew
    const double turned = kLull * static_cast<double>(time) + kGust * Wind::gusts(x, y, static_cast<double>(time)), step = kRound * static_cast<double>(time);
    const double bird = 0.030 * std::sin(209 * step) + 0.018 * std::sin(487 * step + 1) + 0.09 * (static_cast<double>(Wind::gust(x, y, time)) - 0.3);
    return {static_cast<float>(bird), static_cast<float>(turned - std::floor(turned / kQuarter) * kQuarter)};
}

}  // namespace beyond
