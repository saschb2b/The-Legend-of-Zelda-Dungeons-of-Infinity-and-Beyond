#include "view/still_things.h"

#include <cmath>
#include <vector>

#include "view/arcade_joinery.h"
#include "view/models.h"
#include "view/models_parts.h"
#include "view/paint_box.h"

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

// The game draws the face as if one stood before it. So it lies back on its block until it looks at the viewer, and x and y are pixels of the picture
// there while z comes out of it. Its forehead is heavy, its cheeks hang down at both sides like curtains, and between them its mouth is wide open: that
// is dark, and in it lies the tongue on which its fire begins.
void add_medusa(Modeller& to) {
    constexpr double kRows = 16, kThick = 1.6, kMiddle = 8, kLeft = 0.7, kRight = 15.3, kBack = -12, kFront = -0.7;
    constexpr double kDown = 0.829, kUp = 0.559;  // of a row of the picture, on the floor and above it
    const Paint stone = pixel(8, 1, Matter::kStone), dull = pixel(2, 8, Matter::kStone), white = pixel(2, 4, Matter::kStone), red = pixel(4, 10, Matter::kGlaze), brown = pixel(6, 11, Matter::kGlaze),
                gold = pixel(5, 12, Matter::kGold), black = painted(PaintBox::kBlack, Matter::kStone, 0.8);
    const auto high = [&](double y) { return kRows * kUp + kThick * kDown - (y + kRows * kDown - kThick * kUp) * (kUp / kDown); };
    // The block, with a side on each hand
    constexpr Dot kPlan[] = {{kLeft, kBack}, {kLeft, kFront - 1.6}, {kLeft + 1.6, kFront}, {kRight - 1.6, kFront}, {kRight, kFront - 1.6}, {kRight, kBack}};
    constexpr int kSides = static_cast<int>(std::size(kPlan)) - 1;
    to.mantle(kSides, 1, dull, [&](double across, double above) {
        const Dot& dot = kPlan[std::lround(across * kSides)];
        return Vector{dot.x, dot.y, above * (high(dot.y) + 0.2)};
    });
    add_back(to, kLeft, kRight, kBack, high(kBack), dull);
    Modeller face = to.laid({0, -kRows * kDown + kThick * kUp, kRows * kUp + kThick * kDown}, {0, kDown, -kUp}, {0, kUp, kDown});
    face.plate(rounded(0.6, 0.7, 15.4, 14.6, 2.2), {kMiddle, 7.6}, -0.4, 0.8, 0.7, dull);
    face.plate(softened({{4, 5}, {12, 5}, {12.8, 13}, {11.4, 14.7}, {4.6, 14.7}, {3.2, 13}}), {kMiddle, 10}, 0.6, 0.95, 0.1, black);
    // The tongue, with two thick lobes and what glows on them
    face.plate(softened({{5.6, 8.8}, {10.4, 8.8}, {11.9, 11}, {11.4, 14.4}, {4.6, 14.4}, {4.1, 11}}), {kMiddle, 11.6}, 0.8, 1.8, 0.6, red, 0.3);
    add_two_balls(face, kMiddle, {6.2, 11, 1.9}, {1.2, 1.9, 0.7}, brown);
    face.ball({kMiddle, 13.2, 1.8}, {1.8, 0.8, 0.6}, brown);
    add_two_balls(face, kMiddle, {5.6, 12.9, 2}, {0.8, 0.7, 0.5}, gold);
    // The cheeks, folded twice, and the points at the corners of the mouth
    add_two_rods(face, kMiddle, {{{3, 5.6, 1}, 0.8}, {{3, 9.6, 1.3}, 0.8}, {{3.3, 13.4, 1}, 0.8}}, dull);
    add_two_rods(face, kMiddle, {{{1.6, 4.6, 1}, 0.9}, {{1.5, 9, 1.5}, 1}, {{1.9, 13, 1.2}, 1}}, stone);
    add_two_rods(face, kMiddle, {{{2.7, 13.8, 1.4}, 0.8}, {{3.8, 12.9, 1.9}, 0.6}, {{4.3, 11.8, 2}, 0.2}}, white);
    // The lip with its two fangs
    face.plate(softened({{4, 3.6}, {12, 3.6}, {11.6, 5.9}, {4.4, 5.9}}), {kMiddle, 4.8}, 0.8, 2.1, 0.6, stone, 0.2);
    add_two_rods(face, kMiddle, {{{4.9, 5, 1.9}, 0.8}, {{4.9, 6.4, 2.4}, 0.8}, {{5.3, 8.3, 2.2}, 0.2}}, white);
    face.rod({{{6, 5.6, 2.1}, 0.4}, {{kMiddle, 5.8, 2.4}, 0.5}, {{10, 5.6, 2.1}, 0.4}}, white);
    // The forehead comes down over two angry eyes
    face.plate(softened({{2.2, 0.8}, {13.8, 0.8}, {15.2, 2}, {15, 4.4}, {10.4, 4.6}, {kMiddle, 5.4}, {5.6, 4.6}, {1, 4.4}, {0.8, 2}}), {kMiddle, 2.8}, 1.4, 3.2, 0.9, stone, 0.4);
    add_two_rods(face, kMiddle, {{{3.9, 2.1, 3.3}, 0.45}, {{5.2, 2.7, 3.6}, 0.7}, {{6.9, 3.7, 3.6}, 0.5}}, black);
    add_two_rods(face, kMiddle, {{{1.4, 4.2, 2.4}, 0.4}, {{2.8, 4.4, 2.9}, 0.55}, {{4.4, 4.5, 3.2}, 0.35}}, white);
}

// --- The cannon ------------------------------------------------------------------------------------------------------

// A drum of bronze with a lid, and a wide mouth to each side. Whoever strikes with a sword sees a shot come out of the one that looks at them.
void add_cannon(Modeller& to) {
    constexpr double kX = 8, kY = -7.5, kAxis = 3.7;
    constexpr Matter::Kind kBronze = Matter::kGold;
    const Paint gold = pixel(8, 3, kBronze), brown = pixel(8, 6, kBronze), dark = pixel(4, 2, Matter::kIron), pale = pixel(8, 1, kBronze, 0.85), black = painted(PaintBox::kBlack, Matter::kStone, 0.8);
    add_back(to, 4.6, 11.4, kY - 5, 6, dark);
    // Its neck, and the flange around its mouth
    const std::vector<Modeller::Ring> neck{{2.3, 4.9}, {2.4, 5.3}, {3, 5.9}}, flange{{2.9, 5.8}, {3.5, 6.2}, {3.6, 6.7}, {3.4, 7.1}, {2.6, 7.3}};
    // One sees nothing but the edge of the one that points away.
    Modeller far = to.laid({kX, kY, kAxis}, {0, 0, 1}, {0, -1, 0});
    far.turned(0, 0, {{2.9, 5.8}, {3.5, 6.2}, {3.6, 6.7}, {3.4, 7.1}}, gold);
    far.turned(0, 0, {{2.3, 4.6}, {2.4, 5.2}, {3, 5.9}}, brown);
    to.turned(kX, kY, {{4.7, 0}, {5.1, 0.5}, {5.3, 1.4}, {5.3, 4.8}, {4.9, 5.8}}, dark);
    to.turned(kX, kY, {{4.8, 5.4}, {5.1, 6}, {4.9, 6.8}, {4.2, 7.1}, {3.5, 6.9}}, gold);
    to.turned(kX, kY, {{3.6, 6.7}, {3.1, 7.3}, {1.8, 7.7}, {0.01, 7.9}}, brown);
    for (const bool is_east : {false, true}) {
        add_level_turned(to, {kX, kY, kAxis}, is_east, neck, brown);
        add_level_turned(to, {kX, kY, kAxis}, is_east, flange, gold);
        const double x = kX + (is_east ? 7 : -7);
        to.rod({{{x, kY - 1.2, kAxis + 3.2}, 0.3}, {{x, kY + 0.4, kAxis + 3.5}, 0.4}, {{x, kY + 1.8, kAxis + 2.9}, 0.3}}, pale);
    }
    Modeller near = to.laid({kX, kY, kAxis}, {0, 0, -1}, {0, 1, 0});
    const int dots = to.is_fine() ? 18 : 10;
    near.turned(0, 0, {{2.3, 4.9}, {2.4, 5.3}, {3, 5.9}}, brown);
    near.turned(0, 0, {{2.9, 5.8}, {3.5, 6.2}, {3.6, 6.7}, {3.4, 7.1}, {2.7, 7.2}, {2.3, 6.6}}, gold);
    near.plate(oval({0, 0}, 2.5, 2.5, dots), {0, 0}, 6.4, 6.7, 0.1, black);
    near.cord(oval({0, 0}, 3, 3, dots), 7.1, 0.28, pale);
}

// --- The statue that watches -----------------------------------------------------------------------------------------

// As high as it is drawn it would be higher than the walls. So it leans back a little, which nobody sees from the front.
constexpr double kLean = 0.28;

// Its round head lies in a ring with two horns, four legs stand around a stone before its chest, and all of it is on a heavy foot with a light edge.
void add_beamos(Modeller& to) {
    constexpr double kX = 8, kY = -5.6, kFoot = 6.2;
    constexpr Matter::Kind kJade = Matter::kMarble;
    const Paint deep = pixel(8, 28, kJade, 0.6), dark = pixel(8, 28, kJade), mid = pixel(8, 24, kJade), light = pixel(8, 25, kJade);
    const bool fine = to.is_fine();
    add_back(to, 1, 15, -11, 20, dark);
    to.tapered({0.4, -11.2, 15.6, -0.3, 0}, {1.5, -10.6, 14.5, -1.4, 5}, 0.6, dark);
    // Its two edges are worn.
    for (const bool is_right : {false, true}) {
        constexpr Dot kEdge[] = {{0, -1}, {0.2, -0.2}, {1, 0}};
        to.surface(2, 1, mid, [&](double across, double below) {
            const Dot& dot = kEdge[std::lround((is_right ? 1 - across : across) * 2)];
            const double x = 0.6 + 1.1 * (1 - below) + dot.x;
            return Vector{is_right ? 2 * kX - x : x, -0.35 - 1.1 * (1 - below) + dot.y, 0.4 + 4.6 * (1 - below)};
        });
    }
    to.block({1, -11, 4.6}, {15, -2.6, 6.4}, 0.5, dark);
    to.block({0.9, -3, 4.5}, {15.1, -1, 5.6}, 0.45, mid);
    to.block({0.9, -3.2, 5.3}, {15.1, -1.2, 7}, 0.7, light);
    Modeller up = to.laid({kX, kY, kFoot}, {0, std::cos(kLean), std::sin(kLean)}, {0, -std::sin(kLean), std::cos(kLean)});
    // What stands on the foot, from the far side to the near one
    up.turned(0, 0, {{6, 0}, {5.4, 1.6}, {5.2, 5}, {5.5, 9.4}, {4.8, 13}, {3.6, 16}}, deep, 0.3);
    add_two_rods(up, 0, {{{-6.4, 1, 10.6}, 0.8}, {{-5, 1.6, 8.8}, 1.15}, {{-4.5, 2, 5.8}, 1.05}, {{-4.9, 2.4, 3.2}, 1.05}, {{-6.2, 2.8, 1.4}, 1}}, light);
    add_two_rods(up, 0, {{{-3.6, 3.4, 7.2}, 0.7}, {{-2.7, 4, 4.4}, 0.85}, {{-2.4, 4.2, 2.6}, 0.9}, {{-3, 4.4, 1.2}, 0.9}}, mid);
    add_two_balls(up, 0, {-6, 1, 11.4}, {1, 1, 0.9}, mid);
    up.ball({0, 3.2, 10.4}, {2.8, 1.4, 4}, dark);
    up.ball({0, 4, 10.4}, {2, 1.4, 3.3}, mid);
    up.ball({0.4, 4.9, 11.2}, {1.1, 0.8, 1.9}, light);
    // The ring, and the bowl in it that holds the head
    up.turned(0, 0, {{3.2, 14.6}, {5, 16}, {6.4, 17.2}, {6.8, 18}, {6.6, 18.8}, {5.8, 19.2}, {5, 18.6}}, mid, 0.86);
    up.plate(oval({0, 0}, 6, 5, fine ? 20 : 10), {0, 0}, 18, 18.5, 0.1, deep);
    up.cord(oval({0, 0}, 6.2, 5.2, fine ? 24 : 14), 18.7, 0.8, light);
    add_two_rods(up, 0, {{{-6, 0.4, 18.8}, 1}, {{-6.8, 0, 20.6}, 0.8}, {{-6.6, -0.4, 22}, 0.4}}, light);
    // Its head, with the light at the upper right
    up.ball({0, 0, 22.8}, {5, 5, 5}, dark);
    add_patch(up, {0, 0, 22.8}, 5, {0.12, 0.5, 0.85}, 1.2, mid);
    add_patch(up, {0, 0, 22.8}, 5.1, {0.32, 0.45, 0.83}, 0.34, light);
}

int step_of(double angle) {
    const int step = static_cast<int>(std::lround(angle / (2 * kPi) * kEyeSteps)) % kEyeSteps;
    return step < 0 ? step + kEyeSteps : step;
}

// White, with a green rim below and a dark pupil. That is all by which one sees where the statue looks, so it is large.
void add_eye(Modeller& to, int turned) {
    constexpr double kX = 4, kY = -2.6, kRadius = 3.4, kUp = 0.42;  // the pupil looks up so far, or one would not see it from above
    // The game has twelve pictures of it, and in two of them the pupil hides the place where the others are green.
    const int picture = (turned * 2 + 5) / 10 % 12;
    const Paint white = pixel(3, 1, Matter::kGlaze), green = pixel(picture >= 10 ? 2 : 5, 6, Matter::kGlaze), black = painted(PaintBox::kBlack, Matter::kGlaze);
    to.ball({kX, kY, kRadius}, {kRadius, kRadius, kRadius}, green);
    to.ball({kX, kY + 0.2, kRadius + 0.35}, {kRadius - 0.25, kRadius - 0.25, kRadius - 0.25}, white);
    const double angle = 2 * kPi * turned / kEyeSteps, level = std::sqrt(1 - kUp * kUp);
    const Vector way{std::cos(angle) * level, -std::sin(angle) * level, kUp};
    if (way.y * 0.559 + way.z * 0.829 < 0.05) return;  // it looks away from us
    to.ball({kX + way.x * 2.6, kY + 0.2 + way.y * 2.6, kRadius + 0.35 + way.z * 2.6}, {1.5, 1.5, 1.5}, green);
    to.ball({kX + way.x * 3, kY + 0.2 + way.y * 3, kRadius + 0.35 + way.z * 3}, {1.15, 1.15, 1.15}, black);
}

// --- The last gate ---------------------------------------------------------------------------------------------------

// A ball of fire on a stem, in a foot with two claws
void add_gate_post(Modeller& to) {
    constexpr double kX = 3.5, kY = -2;
    const Paint green = pixel(3, 14, Matter::kMarble), light = pixel(1, 13, Matter::kMarble), white = pixel(1, 12, Matter::kMarble);
    Modeller up = to.laid({kX, kY, 0.9}, {0, std::cos(kLean), std::sin(kLean)}, {0, -std::sin(kLean), std::cos(kLean)});
    add_back(to, kX - 2, kX + 2, kY - 1.6, 1.4, green);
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
    Modeller up = to.laid({kX, 0, kSits}, {0, std::cos(kLean), std::sin(kLean)}, {0, -std::sin(kLean), std::cos(kLean)});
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

void add_body(ThingShape shape, Modeller& to, int turned) {
    switch (shape) {
        case ThingShape::kMedusa: return add_medusa(to);
        case ThingShape::kCannon: return add_cannon(to);
        case ThingShape::kBeamos: return add_beamos(to);
        case ThingShape::kBeamosEye: return add_eye(to, turned);
        case ThingShape::kGatePost: return add_gate_post(to);
        case ThingShape::kRod: return add_rod(to, turned);
        default: return;
    }
}

}  // namespace

int eye_step(double right, double down) { return step_of(std::atan2(-down / kEyeDeep, right / kEyeWide)); }

void add_still_thing(ThingShape shape, const SolidPlace& place, int turned, bool fine, ShapeFaces& to) {
    const auto build = [&](bool is_fine, std::vector<Corner>& corners) {
        Modeller maker(space_on_floor(place.x, place.y, place.z, place.u, place.v), is_fine, corners);
        add_body(shape, maker, turned);
    };
    ShapeFaces rough;
    build(fine, to.seen);
    build(false, rough.seen);
    finish_joinery(rough, to);
    const auto foot = [&](double x, double y, double wide, double deep, bool round) { to.feet.push_back({place.x + x, place.y + y, place.z, wide, deep, round}); };
    switch (shape) {
        case ThingShape::kMedusa: return foot(8, -6.4, 9, 7.6, false);
        case ThingShape::kCannon: return foot(8, -7.5, 8.6, 8, true);
        case ThingShape::kBeamos: return foot(8, -5.8, 9.4, 7.4, false);
        case ThingShape::kGatePost: return foot(3.5, -2, 4.2, 3.4, true);
        case ThingShape::kRod: return foot(8, 0, 2, 1.6, true);
        default: return;
    }
}

}  // namespace beyond
