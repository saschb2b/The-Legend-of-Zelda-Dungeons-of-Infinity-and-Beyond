#include "view/still_things.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "view/all_around.h"
#include "view/arcade_joinery.h"
#include "view/crystal_switch.h"
#include "view/models.h"
#include "view/models_parts.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/sculptures.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
constexpr double kPi = 3.14159265358979323846;

// The colour of one pixel of its picture. None of them may belong to a black line: those are taken out (outlines.h).
Paint pixel(double column, double row, Matter::Kind matter, double light = 1, double foot = 0.75) { return {column, row, matter, light, foot, 0}; }

// The same on both sides of a line
void add_two_rods(Modeller& to, double line, const std::vector<Modeller::Knot>& left, const Paint& paint) {
    std::vector<Modeller::Knot> right = left;
    for (Modeller::Knot& knot : right) knot.at.x = 2 * line - knot.at.x;
    to.rod(left, paint);
    to.rod(right, paint);
}
void add_two_balls(Modeller& to, double line, const Vector& left, const Vector& size, const Paint& paint) {
    to.ball(left, size, paint);
    to.ball({2 * line - left.x, left.y, left.z}, size, paint);
}

// A round patch that lies on a ball, where that looks this way. `wide` is half of it, in parts of the ball's radius.
void add_patch(Modeller& to, const Vector& middle, double radius, const Vector& way, double wide, const Paint& paint) {
    const Vector out = unit(way), right = unit(cross(out, {0, 0, 1})), down = cross(out, right);
    const int pieces = (to.is_fine() ? 4 : 2) + (wide > 0.7 ? 2 : 0);
    to.surface(pieces, pieces, paint, [&](double across, double below) {
        constexpr double kBent = 0.4;  // a square nearly to a circle. By 0.5 it would be one, and its corners would have no way to face
        const double x = 2 * across - 1, y = 2 * below - 1;
        return middle + unit(out + right * (wide * x * std::sqrt(1 - kBent * y * y)) + down * (wide * y * std::sqrt(1 - kBent * x * x))) * (radius + 0.1);
    });
}

// What one never sees of a body. It is there for its shadow.
void add_back(Modeller& to, double left, double right, double y, double high, const Paint& paint) {
    to.surface(1, 1, paint, [&](double across, double below) { return Vector{right + (left - right) * across, y, high * (1 - below)}; });
}

// --- Medusa ----------------------------------------------------------------------------------------------------------

// The curls stay below the crown. Each one comes out of the same slab, with a quiet wave in the middle.
void add_locks(Modeller& to, double left, double right, double y, double high, const Paint& stone) {
    constexpr int kLocks = 6;
    const int steps = to.is_fine() ? 4 : 3;
    // The stone beneath closes the head. Only the exposed half of each lock rises out of it.
    to.surface(kLocks * steps, steps, stone, [&](double across, double below) {
        const double turn = kPi * kLocks * across, wave = std::sin(kPi * below);
        const double x = right - (right - left) * across;
        const double out = 0.95 * std::fabs(std::sin(turn)) * wave;
        return Vector{x, y + 0.1 - out, 0.75 + (high - 1.65) * (1 - below)};
    });
}

// Rows above the eyes belong to the crown. Below it the old relief stands on its last row, including the folds of both cheeks.
void add_medusa(Modeller& to) {
    constexpr double kMiddle = 8, kLeft = 0.7, kRight = 15.3, kBack = -7.8, kFront = -2.95;
    constexpr double kFoot = 14.8, kLip = 5.1;
    const bool around = AllAround::is_on();
    const double rise = around ? 1.23 : kPropRise;
    const double high = (kFoot - kLip) * rise;
    const Paint stone = pixel(8, 1, Matter::kStone), dull = pixel(2, 8, Matter::kStone), white = pixel(2, 4, Matter::kStone),
                red = pixel(4, 10, Matter::kSlime, 1.05), black = painted(PaintBox::kBlack, Matter::kStone, 0.8);
    const double back = around ? kBack : -8.5, top = around ? high + 1.1 : high - 2.45;
    to.grounded().block({kLeft, back, 0}, {kRight, kFront, top}, 0.8, dull);
    if (around) add_locks(to, kLeft, kRight, kBack, high + 0.9, stone);
    else add_back(to, kLeft, kRight, back, top, dull);
    // Keep the depth of the applied ornaments along the eye line. The front sits one row under the brow.
    const double row = around ? rise : (kFoot - 1.5) * rise / kFoot;
    Modeller face = to.laid({0, kFront, row * kFoot}, {0, 0, -row}, around ? Vector{0, 1, 0} : Modeller::kViewer);
    face.grounded().mounted().plate(rounded(0.6, kLip, 15.4, kFoot, 1.6), {kMiddle, 9.2}, 0, 0.8, 0.7, dull);
    face.mounted().plate(softened({{4, 5.55}, {12, 5.55}, {12.8, 13}, {11.4, 14.7}, {4.6, 14.7}, {3.2, 13}}), {kMiddle, 10}, 0.6, 0.95, 0.1, black);
    // One wet surface. The two lobes meet at the rounded tip and catch the lamps as the fire passes.
    Modeller tongue = around ? face.laid({0, 6.6, -4.2}, {0, 0.5, 0.48}, {0, -0.48, 0.5})
                             : to.laid({0, -7.65, 16.5}, {0, 0.58, -0.81}, Modeller::kViewer);
    tongue.plate(softened({{5.6, 8.8}, {10.4, 8.8}, {11.9, 11}, {11.4, 14.4}, {4.6, 14.4}, {4.1, 11}}), {kMiddle, 11.6}, 0.8, 1.8, 0.6, red, 0.3);
    add_two_balls(tongue, kMiddle, {6.2, 11.2, 1.9}, {1.2, 1.9, 0.7}, red);
    tongue.ball({kMiddle, 13.1, 1.8}, {2.1, 0.85, 0.65}, red);
    // The cheeks, folded twice, and the points at the corners of the mouth
    Modeller cheeks = face.mounted();
    add_two_rods(cheeks, kMiddle, {{{3, 5.6, 1}, 0.8}, {{3, 9.6, 1.3}, 0.8}, {{3.3, 13.4, 1}, 0.8}}, dull);
    add_two_rods(cheeks, kMiddle, {{{1.6, 5.5, 1}, 0.9}, {{1.5, 9, 1.5}, 1}, {{1.9, 13, 1.2}, 1}}, stone);
    add_two_rods(face, kMiddle, {{{2.7, 13.8, 1.4}, 0.8}, {{3.8, 12.9, 1.9}, 0.6}, {{4.3, 11.8, 2}, 0.2}}, white);
    // The lip with its two fangs
    face.mounted().plate(softened({{4, 4.75}, {12, 4.75}, {11.6, 5.9}, {4.4, 5.9}}), {kMiddle, 4.8}, 0.8, 2.1, 0.6, stone, 0.2);
    add_two_rods(face, kMiddle, {{{4.9, 5, 1.9}, 0.8}, {{4.9, 6.4, 2.4}, 0.8}, {{5.3, 8.3, 2.2}, 0.2}}, white);
    face.rod({{{6, 5.6, 2.1}, 0.4}, {{kMiddle, 5.8, 2.4}, 0.5}, {{10, 5.6, 2.1}, 0.4}}, white);
    // The short slope across the brow leaves its pale ridge visible above the fangs.
    Modeller brow = around ? to.laid({0, -7.5, high + 3.65}, {0, 0.34, -0.86}, {0, 0.96, 0.36})
                           : to.laid({0, -8.7, 15.96}, {0, 0.78, -0.56}, {0, 0.56, 0.68});
    brow.grounded().plate(softened({{2.2, 0.8}, {13.8, 0.8}, {15.2, 2}, {15, 4.4}, {10.4, 4.6}, {kMiddle, 5.4}, {5.6, 4.6}, {1, 4.4}, {0.8, 2}}), {kMiddle, 2.8}, 1.4, 3.2, 0.9, stone, 0.4);
    add_two_rods(brow, kMiddle, {{{3.9, 2.1, 3.3}, 0.45}, {{5.2, 2.7, 3.6}, 0.7}, {{6.9, 3.7, 3.6}, 0.5}}, black);
    add_two_rods(brow, kMiddle, {{{1.4, 4.2, 2.4}, 0.4}, {{2.8, 4.4, 2.9}, 0.55}, {{4.4, 4.5, 3.2}, 0.35}}, white);
}

// --- The cannon ------------------------------------------------------------------------------------------------------

// A drum of bronze with a lid, and a wide mouth to each side. Whoever strikes with a sword sees a shot come out of the one that looks at them.
void add_cannon(Modeller& to) {
    constexpr double kX = 8, kY = -7.5, kAxis = 3.7;
    constexpr Matter::Kind kBronze = Matter::kGold;
    const Paint gold = pixel(8, 3, kBronze), brown = pixel(8, 6, kBronze), dark = pixel(4, 2, Matter::kIron), pale = pixel(8, 1, kBronze, 0.85), black = painted(PaintBox::kBlack, Matter::kStone, 0.8);
    const bool around = AllAround::is_on();
    if (!around) add_back(to, 4.6, 11.4, kY - 5, 6, dark);
    // Its neck, and the flange around its mouth
    const std::vector<Modeller::Ring> neck{{2.3, 4.9}, {2.4, 5.3}, {3, 5.9}}, flange{{2.9, 5.8}, {3.5, 6.2}, {3.6, 6.7}, {3.4, 7.1}, {2.6, 7.3}};
    if (!around) {
        // One sees nothing but the edge of the one that points away.
        Modeller far = to.laid({kX, kY, kAxis}, {0, 0, 1}, {0, -1, 0});
        far.turned(0, 0, {{2.9, 5.8}, {3.5, 6.2}, {3.6, 6.7}, {3.4, 7.1}}, gold);
        far.turned(0, 0, {{2.3, 4.6}, {2.4, 5.2}, {3, 5.9}}, brown);
    }
    to.turned(kX, kY, {{4.7, 0}, {5.1, 0.5}, {5.3, 1.4}, {5.3, 4.8}, {4.9, 5.8}}, dark);
    to.turned(kX, kY, {{4.8, 5.4}, {5.1, 6}, {4.9, 6.8}, {4.2, 7.1}, {3.5, 6.9}}, gold);
    to.turned(kX, kY, {{3.6, 6.7}, {3.1, 7.3}, {1.8, 7.7}, {0.01, 7.9}}, brown);
    for (const bool is_east : {false, true}) {
        if (around) continue;
        add_level_turned(to, {kX, kY, kAxis}, is_east, neck, brown);
        add_level_turned(to, {kX, kY, kAxis}, is_east, flange, gold);
        const double x = kX + (is_east ? 7 : -7);
        to.rod({{{x, kY - 1.2, kAxis + 3.2}, 0.3}, {{x, kY + 0.4, kAxis + 3.5}, 0.4}, {{x, kY + 1.8, kAxis + 2.9}, 0.3}}, pale);
    }
    // The one that looks this way, and all four for an eye that goes around it
    const int dots = to.is_fine() ? 18 : 10;
    constexpr Vector kWays[] = {{0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, -1, 0}};
    for (int i = 0; i < (around ? 4 : 1); i++) {
        Modeller mouth = to.set({kX, kY, kAxis}, cross(kWays[i], {0, 0, 1}), {0, 0, -1}, kWays[i]);
        mouth.turned(0, 0, {{2.3, 4.9}, {2.4, 5.3}, {3, 5.9}}, brown);
        mouth.turned(0, 0, {{2.9, 5.8}, {3.5, 6.2}, {3.6, 6.7}, {3.4, 7.1}, {2.7, 7.2}, {2.3, 6.6}}, gold);
        mouth.plate(oval({0, 0}, 2.5, 2.5, dots), {0, 0}, 6.4, 6.7, 0.1, black);
        mouth.cord(oval({0, 0}, 3, 3, dots), 7.1, 0.28, pale);
    }
}

// --- The statue that watches -----------------------------------------------------------------------------------------

// As high as it is drawn it would be higher than the walls. So it leans back a little, which nobody sees from the front. An eye that goes around it would.
double leans() { return AllAround::is_on() ? 0 : 0.28; }

// A ball in a bowl with two horns, on an open stand with an egg before its dark core, on a plinth (tools/models/watcher.py). Without its file it is a heavy foot with a light edge, a pillar of eight ribs with a gem between them, above
// that the dark slot in which the eye runs, and a round head in a ring with two horns. It is the same all around.
constexpr double kSlotX = 8, kSlotY = -5.8, kSlotFoot = 6.4, kSlot = 13.9;  // the middle of the pillar, how high its foot is, and the slot over that
constexpr double kEgg = 19.8;                                               // so high its eye runs around the egg, seen from behind the player
void add_beamos(Modeller& to, bool warns, Sculpture::Sides sides) {
    if (Sculpture::show(Sculpture::kWatcher, to, sides, warns)) return;
    constexpr double kX = kSlotX, kY = kSlotY, kFoot = kSlotFoot, kRound = 2 * kPi;
    constexpr Matter::Kind kJade = Matter::kMarble;
    const auto of = [&](double row) { return pixel(8, row, warns ? Matter::kFire : kJade, warns ? 0 : 1); };
    const Paint dark = of(28), mid = of(24), light = of(25), black = painted(PaintBox::kBlack, kJade, 0.6, 0.6);
    const bool around = AllAround::is_on();
    const double lean = leans();
    const Outline edge = rounded(1.5, -11, 14.5, -1.1, 1);
    to.tapered({0.4, -11.6, 15.6, -0.3, 0}, {1.4, -10.9, 14.6, -1.2, 5.6}, 0.6, dark);
    // Its edges are worn.
    for (const bool is_right : {false, true}) {
        for (const bool is_far : {false, true}) {
            if (is_far && !around) continue;
            const double x = is_right ? 15.2 : 0.8, y = is_far ? -11.2 : -0.7, in_x = is_right ? -1 : 1, in_y = is_far ? 0.7 : -0.6;
            to.rod({{{x, y, 0.5}, 0.65}, {{x + in_x * 0.35, y + in_y * 0.35, 2.4}, 0.45}, {{x + in_x * 0.85, y + in_y * 0.85, 4.8}, 0.45}, {{x + in_x * 1.1, y + in_y * 1.1, 6.1}, 0}}, mid);
        }
    }
    to.block({1.6, -10.8, 5}, {14.4, -1.3, 6.3}, 0.4, dark);
    to.cord(edge, 5.0, 0.5, mid);
    to.cord(edge, 5.9, 0.75, light);
    Modeller up = to.laid({kX, kY, kFoot}, {0, std::cos(lean), std::sin(lean)}, {0, -std::sin(lean), std::cos(lean)});
    // The ribs, from the far side to the near one. Today one sees no more than those in front.
    constexpr double kRib = kRound / 16;
    const auto at = [](double turn, double far, double z) { return Vector{std::sin(turn) * far, std::cos(turn) * far, z}; };
    const auto add_rib = [&](double turn, const Paint& paint) {
        const int rows = to.is_fine() ? 9 : 5;
        up.surface(to.is_fine() ? 6 : 4, rows, paint, [&](double across, double below) {
            // Its upper end is round.
            const double row = below * rows, z = row < 2 ? 11.5 - 0.35 * row : 10.8 - 10.4 * (row - 2) / (rows - 2), bent = (z - 5.6) / 5, round = (across - 0.5) * 4;
            const double thick = (0.95 + 0.1 * bent * bent) * (row < 0.5 ? 0 : row < 1.5 ? 0.72 : 1);
            return at(turn, 4.7 + 1.25 * bent * bent + std::cos(round) * thick, z) + Vector{std::cos(turn), -std::sin(turn), 0} * (std::sin(round) * thick);
        });
    };
    if (around) {
        for (const double turn : {9.0, 7.0, 11.0, 5.0}) add_rib(turn * kRib, light);
    }
    up.turned(0, 0, {{5.2, 0}, {4.4, 1.4}, {4.2, 5}, {4.4, 9}, {5.2, 11.6}}, dark, 1);
    const auto add_gem = [&](double turn) {
        const double wide = std::fabs(std::cos(turn)) * 0.8 + 0.6, deep = std::fabs(std::sin(turn)) * 0.8 + 0.6;
        up.ball(at(turn, 4.4, 6.6), {wide, deep, 3.1}, mid);
        up.ball(at(turn + 0.08, 4.9, 7.6), {wide * 0.5, deep * 0.5, 1.6}, light);
    };
    if (around) {
        for (const double turn : {8.0, 12.0, 4.0}) add_gem(turn * kRib);
    }
    add_gem(0);
    for (const double turn : {13.0, 3.0, 15.0, 1.0}) add_rib(turn * kRib, light);
    // The slot, with a lip below it
    up.turned(0, 0, {{4.6, 11}, {6.1, 11.4}, {6.3, 12}, {5.9, 12.6}, {5.2, 12.8}}, mid, 1);
    up.turned(0, 0, {{5.2, kSlot - 1.4}, {5.0, kSlot}, {5.4, kSlot + 1.4}}, black, 1);
    // The ring, and the bowl in it that holds the head
    up.turned(0, 0, {{5.2, 15}, {6.2, 15.4}, {6.8, 16.6}, {7, 17.8}, {6.8, 18.6}, {6.1, 19.1}, {5.2, 18.6}}, mid, 1);
    up.plate(oval({0, 0}, 6, 6, to.is_fine() ? 20 : 10), {0, 0}, 18, 18.5, 0.1, dark);
    up.cord(oval({0, 0}, 6.3, 6.3, to.is_fine() ? 24 : 14), 18.6, 0.75, light);
    add_two_rods(up, 0, {{{-6.2, 0.2, 18.8}, 1}, {{-7, 0, 20.6}, 0.85}, {{-6.9, -0.2, 22.2}, 0.4}}, light);
    // Its head, with the light at the upper right
    up.ball({0, 0, 21.8}, {5.1, 5.1, 5.1}, dark);
    add_patch(up, {0, 0, 21.8}, 5.1, {0.05, 0.35, 0.93}, 1.2, mid);
    add_patch(up, {0, 0, 21.8}, 5.2, {0.32, 0.45, 0.83}, 0.36, light);
}

int step_of(double angle) {
    const int step = static_cast<int>(std::lround(angle / (2 * kPi) * kEyeSteps)) % kEyeSteps;
    return step < 0 ? step + kEyeSteps : step;
}

// One round lens. The pupil looks up a little, so one sees the direction even from above.
constexpr double kEyeX = 4, kEyeY = -2.6, kEyeRadius = 3.55;
void add_eye(Modeller& parent, int turned) {
    constexpr double kUp = 0.42;
    const int picture = (turned * 2 + 5) / 10 % 12;
    const Paint white = pixel(3, 1, Matter::kGlaze), green = pixel(picture >= 10 ? 2 : 5, 6, Matter::kGlaze),
                black = painted(PaintBox::kBlack, Matter::kGlaze);
    const double angle = 2 * kPi * turned / kEyeSteps, level = std::sqrt(1 - kUp * kUp);
    const Vector way{std::cos(angle) * level, -std::sin(angle) * level, kUp}, right{std::sin(angle), std::cos(angle), 0};
    Modeller to = parent.set({kEyeX, kEyeY, kEyeRadius}, right, cross(way, right), way);
    const bool fine = to.is_fine();
    const int count = fine ? 12 : 8;
    Vector last[12], next[12];
    const auto face = [&](const Paint& paint, Vector a, Vector b, Vector c, Vector d) {
        const auto corner = [](Vector out) { return Modeller::Skin{out * kEyeRadius, out, 1, {}}; };
        Paint even = paint;
        even.foot = 1;
        to.face({corner(a), corner(b), corner(c), corner(d)}, even);
    };
    // The white, the rim and the iris meet on the same sphere. Close each end with parallel strips.
    const auto band = [&](double tilt, const Paint& paint, bool first = false) {
        for (int i = 0; i < count; i++) {
            const double arc = 2 * kPi * i / count;
            next[i] = {std::cos(arc) * std::cos(tilt), std::sin(arc) * std::cos(tilt), std::sin(tilt)};
        }
        if (first) {
            for (int i = 0, k = count - 1; i < count / 2 - 1; i++, k--) face(paint, next[k], next[k - 1], next[i + 1], next[i]);
        } else {
            for (int i = 0; i < count; i++) {
                const int j = (i + 1) % count;
                face(paint, last[i], last[j], next[j], next[i]);
            }
        }
        std::copy_n(next, count, last);
    };
    band(-1.26, green, true);
    if (fine) band(-0.88, green);
    band(-0.46, green);
    band(0.08, white);
    if (fine) band(0.54, white);
    band(0.98, white);
    // From the fixed camera the game hides the pupil as it turns away, before it slips around the rim.
    const bool looks_here = AllAround::is_on() || way.y * 0.559 + way.z * 0.829 >= 0.05;
    band(1.24, looks_here ? black : white);
    for (int i = 0, k = count - 1; i < count / 2 - 1; i++, k--) face(looks_here ? green : white, last[i], last[i + 1], last[k - 1], last[k]);
}

// --- The last gate ---------------------------------------------------------------------------------------------------

// A ball of fire on a stem, in a foot with two claws
void add_gate_post(Modeller& to) {
    constexpr double kX = 3.5, kY = -2;
    const Paint green = pixel(3, 14, Matter::kMarble), light = pixel(1, 13, Matter::kMarble), white = pixel(1, 12, Matter::kMarble);
    const double lean = leans();
    Modeller up = to.laid({kX, kY, 0.9}, {0, std::cos(lean), std::sin(lean)}, {0, -std::sin(lean), std::cos(lean)});
    if (!AllAround::is_on()) add_back(to, kX - 2, kX + 2, kY - 1.6, 1.4, green);
    to.turned(kX, kY, {{2.6, 0}, {2.9, 0.5}, {2.6, 1.3}, {1.4, 1.9}, {0.01, 2}}, green);
    add_two_rods(up, 0, {{{-1.2, 0.8, 0.8}, 0.7}, {{-2.6, 0.8, 1.4}, 0.8}, {{-2.9, 0.4, 3}, 0.7}, {{-2.6, 0, 4.4}, 0.3}}, light);
    add_two_balls(up, 0, {-2.9, 0.8, 2.6}, {0.5, 0.5, 0.8}, white);
    up.rod({{{0, 0, 1.6}, 0.8}, {{0, 0, 5}, 0.7}, {{0, 0, 9}, 0.7}}, green);
    up.turned(0, 0, {{0.7, 8}, {1.7, 9.2}, {1.9, 10}, {1.2, 10.2}}, light);
    up.ball({0, 0, 12.4}, {2.8, 2.8, 2.8}, pixel(5, 4, Matter::kGlaze, 1, 0.9));
    add_patch(up, {0, 0, 12.4}, 2.8, {-0.15, 0.6, 0.8}, 1.1, pixel(1, 3, Matter::kFire, 0.8, 0.9));
    add_patch(up, {0, 0, 12.4}, 2.9, {-0.3, 0.5, 0.8}, 0.45, pixel(2, 2, Matter::kFire));
}

// --- A rod that one has put into its ring ----------------------------------------------------------------------------

// Its foot is a knob that sits on the hole, its guard has two horns, and by its head one tells which of the game's rods it is: two have a ball, those of ice,
// fire and wealth end in a point, and one is a heart. As high as it is drawn, and leaning like the statue.
void add_rod(Modeller& to, int which) {
    enum { kPlain, kIce, kFire, kStone, kHeart };
    constexpr double kX = 8, kSits = 2;
    const Paint shaft = pixel(8, 11, Matter::kGlaze), knob = pixel(8, 15, Matter::kGlaze), white = pixel(7, 14, Matter::kSteel), horn = pixel(4, 5, Matter::kSteel);
    const Paint guard = which == kHeart ? pixel(6, 7, Matter::kSteel) : pixel(7, 6, Matter::kSteel), head = pixel(which == kHeart ? 6 : 8, 2, Matter::kGlaze), deep = pixel(9, 3, Matter::kGlaze);
    const double lean = leans();
    Modeller up = to.laid({kX, 0, kSits}, {0, std::cos(lean), std::sin(lean)}, {0, -std::sin(lean), std::cos(lean)});
    up.turned(0, 0, {{1.2, -0.6}, {2.1, 0}, {2.3, 0.7}, {2.1, 1.4}}, knob);
    up.turned(0, 0, {{2.1, 1.3}, {1.9, 2}, {1.1, 2.4}}, white);
    up.turned(0, 0, {{1.1, 2.2}, {1.05, 5}, {1.1, 8.2}}, shaft);
    add_two_rods(up, 0, {{{-1.2, 0, 9.2}, 0.8}, {{-2.8, 0.1, 9.2}, 0.85}, {{-3.8, 0.1, 10.3}, 0.8}, {{-3.9, 0.1, 11.8}, 0.3}}, horn);
    up.turned(0, 0, {{1.1, 7.6}, {1.8, 8.4}, {2, 9.4}, {1.5, 10.4}, {0.01, 10.9}}, guard);
    if (which == kPlain || which == kStone) {
        up.ball({0, 0, 13.2}, {2.2, 2.2, 2.5}, deep);
        add_patch(up, {0, 0, 13.4}, 2.3, {-0.3, 0.4, 0.85}, 0.95, head);
    } else if (which == kHeart) {
        up.turned(0, 0, {{0.3, 10.6}, {1.3, 11.6}, {2.6, 13.2}, {2.6, 14}}, head, 0.6);
        up.ball({1.45, 0, 14.2}, {1.6, 1.3, 1.6}, deep);
        up.ball({-1.45, 0, 14.2}, {1.6, 1.3, 1.6}, head);
    } else {
        up.turned(0, 0, {{0.8, 10.6}, {2.1, 11.7}, {2.5, 12.7}, {2, 14}, {1, 15.8}, {0.01, 17.4}}, deep);
        add_patch(up, {0, 0.1, 12.8}, 2.4, {-0.35, 0.7, 0.6}, 0.75, head);
    }
}

void add_body(ThingShape shape, Modeller& to, int turned, Sculpture::Sides sides) {
    switch (shape) {
        case ThingShape::kMedusa: return add_medusa(to);
        case ThingShape::kCannon: return add_cannon(to);
        case ThingShape::kBeamos: return add_beamos(to, turned == kWarns, sides);
        case ThingShape::kBeamosEye: return add_eye(to, turned);
        case ThingShape::kGatePost: return add_gate_post(to);
        case ThingShape::kRod: return add_rod(to, turned);
        case ThingShape::kSwitch: return add_crystal_switch(to);
        default: return;
    }
}

}  // namespace

int eye_step(double right, double down) { return step_of(std::atan2(-down / kEyeDeep, right / kEyeWide)); }

double eye_out() { return Sculpture::has(Sculpture::kWatcher) ? kEyeWide : 8; }

Vector eye_corner(int step) {
    const double angle = 2 * kPi * step / kEyeSteps, z = Sculpture::has(Sculpture::kWatcher) ? kEgg : kSlotFoot + kSlot;
    return {kSlotX + eye_out() * std::cos(angle) - kEyeX, kSlotY - eye_out() * std::sin(angle) - kEyeY, z - kEyeRadius};
}

void add_still_thing(ThingShape shape, const SolidPlace& place, int turned, bool fine, ShapeFaces& to) {
    const auto build = [&](bool is_fine, Sculpture::Sides sides, std::vector<Corner>& corners) {
        Modeller maker(space_on_floor(place.x, place.y, place.z, place.u, place.v), is_fine, corners);
        add_body(shape, maker, turned, sides);
    };
    ShapeFaces rough;
    build(fine, Sculpture::kSeen, to.seen);
    // The carving and its eye are closed. Only the fixed camera may discard their backs.
    if (!AllAround::is_on() || (shape != ThingShape::kBeamosEye && shape != ThingShape::kBeamos)) {
        build(false, Sculpture::kAllSides, rough.seen);
        finish_joinery(rough, to);
        // The stand is open. Let the shadow through the ribs and around the egg.
        if (shape == ThingShape::kBeamos && Sculpture::has(Sculpture::kWatcher)) {
            finish_joinery({}, rough, 0);
            to.behind = std::move(rough.behind);
        }
    }
    const auto foot = [&](double x, double y, double wide, double deep, bool round) { to.feet.push_back({place.x + x, place.y + y, place.z, wide, deep, round}); };
    switch (shape) {
        case ThingShape::kMedusa: return foot(8, -5.8, 9, 4.6, false);
        case ThingShape::kCannon: return foot(8, -7.5, 8.6, 8, true);
        case ThingShape::kBeamos: return foot(8, -5.8, 9.4, 7.4, false);
        case ThingShape::kGatePost: return foot(3.5, -2, 4.2, 3.4, true);
        case ThingShape::kRod: return foot(8, 0, 2, 1.6, true);
        case ThingShape::kSwitch: return foot(kSwitchX, kSwitchY, kSwitchWide + 1.6, kSwitchWide + 1, true);
        default: return;
    }
}

}  // namespace beyond
