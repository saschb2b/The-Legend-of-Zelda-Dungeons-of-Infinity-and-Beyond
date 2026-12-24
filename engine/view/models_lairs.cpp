// The lairs of Lanmola and Moldorm: beasts in shells, a skull, split rock, a face with green eyes and gems below arches.
#include <cmath>

#include "view/chance.h"
#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// A plate of its shell where the dome looks this way, seen from the middle
void add_scute(Modeller& to, const Vector& middle, const Vector& size, const Vector& way, double wide, const Paint& fill, const Paint& edge) {
    const Vector out = unit({way.x / size.x, way.y / size.y, way.z / size.z}), south{0, 1, 0};
    const Vector down = unit(south + out * -dot(south, out));
    Modeller on = to.laid(middle + Vector{way.x * size.x, way.y * size.y, way.z * size.z}, down, out);
    const Outline outline = {{-wide * 0.55, -wide * 0.9}, {wide * 0.55, -wide * 0.9}, {wide, 0}, {wide * 0.55, wide * 0.9}, {-wide * 0.55, wide * 0.9}, {-wide, 0}};
    on.plate(softened(outline), {0, 0}, -1.4, 0.5, 0.5, fill, 0.7);
    on.cord(outline, 0.1, 0.5, edge);
}

// It lies on its plinth and shows its teeth.
void add_beast(Modeller& to) {
    const Paint scute{8, 3, Matter::kStone, 0.94}, edge{6, 3, Matter::kStone, 0.62}, body{5, 3, Matter::kStone}, shade{4, 3, Matter::kStone}, dark{3, 3, Matter::kStone, 0.6},
        white{10, 19, Matter::kBone, 0.78}, nose{16, 18, Matter::kStone, 0.9};
    add_plinth(to, {1, 10, Matter::kStone, 0.9}, {1, 10, Matter::kStone, 0.8});
    const Vector middle{16, 13.6, 5.5}, size{12, 9.8, 10.9};
    to.ball({16, 14, 4.8}, {13.6, 11.4, 3}, shade);
    to.ball(middle, size, body);
    constexpr double kSixth = 1.0471976;
    for (const int i : {3, 2, 4, 1, 5, 0}) {
        const double turn = i * kSixth, lean = i == 3 ? 0.66 : 0.84;
        add_scute(to, middle, size, {std::sin(turn) * std::sin(lean), std::cos(turn) * std::sin(lean), std::cos(lean)}, 4.6, scute, edge);
    }
    add_scute(to, middle, size, {0, 0.1, 0.995}, 4.6, scute, edge);
    for (const double side : {-1.0, 1.0}) {
        const double x = 16 + side * 11.4;
        to.ball({x, 26.2, 4.2}, {3.2, 3.8, 2.4}, shade);
        for (int i = -1; i < 2; i++) to.rod({{{x + i * 1.7, 28.6, 4.2}, 0.7}, {{x + i * 2, 30.4, 3.3}, 0.25}}, white);
    }
    // Its lower jaw, the dark between, and its head over that
    to.block({9, 21, 3}, {23, 31, 4.8}, 1, shade);
    to.block({9.6, 21, 4.4}, {22.4, 30, 7}, 0.6, dark);
    to.block({8, 19.6, 6.8}, {24, 30.2, 11.8}, 2.4, body, 0.6);
    for (const double side : {-1.0, 1.0}) {
        for (const double far : {1.8, 5.4}) to.tapered({16 + side * far - 0.2, 29.6, 16 + side * far + 0.2, 30, 3.8}, {16 + side * far - 0.9, 28.8, 16 + side * far + 0.9, 30.2, 7}, 0.3, white);
        to.ball({16 + side * 4.7, 29.4, 9.4}, {2.3, 1.2, 1.2}, white);
        to.rod({{{16 + side * 8.2, 27.4, 12}, 1}, {{16 + side * 5, 29.6, 11.4}, 1.3}, {{16 + side * 1.6, 30.6, 9.6}, 1.1}}, body);
    }
    to.rod({{{16, 28.4, 10}, 2}, {{16, 30.2, 11.6}, 1.4}, {{16, 30.6, 14.4}, 0.4}}, nose);
}

// Split rock: sharp pieces that lean on each other, the highest in the middle
void add_rocks(Modeller& to) {
    const Paint light{6, 4, Matter::kRough, 0.9}, mid{6, 3, Matter::kRough}, shade{6, 3, Matter::kRough, 0.78}, dark{4, 3, Matter::kRough};
    struct Piece {
        double x, y, wide, high;
        int tone;
    };
    // From the north to the south
    constexpr Piece kRocks[] = {{9.4, 7.4, 6.4, 9, 2}, {22.8, 7.2, 6.6, 10.5, 2}, {16.2, 6.8, 5.4, 13, 1}, {5.6, 14.4, 5.2, 7, 3},  {26.6, 14.8, 5, 8, 2},
                                {16, 14, 7.4, 17, 0},    {9, 19.6, 6, 9.5, 1},    {23.4, 20, 6.2, 8.5, 1},   {16, 22.8, 5.8, 9, 2}, {11.4, 26.6, 4.2, 5, 3}, {21.4, 26.8, 4.4, 4.4, 3}};
    const Paint* const tones[] = {&light, &mid, &shade, &dark};
    to.rock({{8, 3}, {24, 3}, {31, 10}, {31, 22}, {24, 30.4}, {9, 30.4}, {1, 23}, {1, 9}}, {16, 15, 5}, 0, 2, dark);
    int number = 0;
    for (const Piece& piece : kRocks) {
        Outline outline;
        constexpr int kCorners = 6;
        for (int i = 0; i < kCorners; i++) {
            const double turn = (i + 0.7 * chance(number, i, 1)) * 6.2831853 / kCorners, far = piece.wide * (0.84 + 0.3 * chance(number, i, 2));
            outline.push_back({piece.x + std::sin(turn) * far, piece.y - std::cos(turn) * far * 0.84});
        }
        const Vector peak{piece.x + (chance(number, 7, 3) - 0.5) * piece.wide * 0.7, piece.y - piece.wide * (0.1 + 0.3 * chance(number, 8, 3)), piece.high};
        to.rock(outline, peak, 0, piece.high * 0.42, *tones[piece.tone]);
        number++;
    }
}

// It looks out of the wall below heavy brows.
void add_face(Modeller& to) {
    const Paint light{0, 0, Matter::kStone, 0.8}, mid{1, 2, Matter::kStone, 0.92}, shade{4, 1, Matter::kStone}, plum{8, 15, Matter::kStone}, black{5, 9, Matter::kStone, 0.8},
        eye{7, 9, Matter::kCrystal}, shine{6, 6, Matter::kCrystal};
    Modeller face = looking_up(to, {16, 12, 1.4});
    // Everything here is seen from its middle: the skull, and the jaw below it
    face.plate(softened({{-13.4, -5.6}, {-7, -9}, {7, -9}, {13.4, -5.6}, {13, 2.4}, {9.4, 9.4}, {-9.4, 9.4}, {-13, 2.4}}, 2), {0, 0}, -5, 1.4, 1.4, shade, 0.4);
    face.plate(softened({{-8.6, 9.4}, {-6.6, 4.6}, {0, 2.8}, {6.6, 4.6}, {8.6, 9.4}, {4, 7.6}, {-4, 7.6}}, 1), {0, 5.6}, 1.2, 1.9, 0.2, black);
    face.rod({{{-8.4, 9.2, 1.8}, 1}, {{-4.4, 8.8, 2.6}, 1.3}, {{4.4, 8.8, 2.6}, 1.3}, {{8.4, 9.2, 1.8}, 1}}, plum);
    for (const double side : {-1.0, 1.0}) {
        face.rod({{{side * 12.4, -1, 1}, 1.4}, {{side * 11, 4.6, 1.8}, 1.7}, {{side * 9, 9, 1.4}, 1}}, mid);
        const Outline hollow = {{4.2, 0.4}, {7.6, -3.6}, {10, -3}, {9.4, 0.6}, {6.8, 1.9}};
        face.plate(softened(side > 0 ? hollow : flipped(hollow, 0)), {side * 7.4, -0.8}, 1, 1.8, 0.2, black);
        face.ball({side * 7.4, -0.9, 1.9}, {1.7, 1.6, 1.1}, eye);
        face.ball({side * 7, -1.5, 2.8}, {0.6, 0.6, 0.4}, shine);
        // Brows that come together over its nose
        face.rod({{{side * 13.4, -7, 1.6}, 1.2}, {{side * 8.6, -5.2, 3}, 1.9}, {{side * 3.6, -1.6, 3.8}, 1.8}, {{side * 1.6, 1.4, 3.6}, 1.2}}, mid);
        face.rod({{{side * 6.4, -9, 1.6}, 0.9}, {{side * 3.8, -5.6, 2.8}, 1.2}, {{side * 1.8, -2, 3.8}, 0.9}}, light);
        face.tapered({side * 5.6 - 0.2, 5, side * 5.6 + 0.2, 7.6, 2.6}, {side * 5.6 - 0.8, 4.4, side * 5.6 + 0.8, 5.4, 2.7}, 0.2, light);
    }
    face.rod({{{0, -6, 2.6}, 1.4}, {{0, -1, 4}, 1.7}, {{0, 2.6, 4.2}, 2.2}}, light);
}

// Wedges of stone around a gem
void add_gem_arch(Modeller& to) {
    const Paint light{1, 2, Matter::kStone, 0.78}, mid{12, 7, Matter::kStone, 0.96}, shade{1, 6, Matter::kStone}, dark{3, 14, Matter::kStone}, black{0, 9, Matter::kStone, 0.7},
        gem{15, 16, Matter::kCrystal}, shine{14, 13, Matter::kCrystal};
    const Dot middle{16, 15.6};
    const auto at = [&](double turn, double far) { return Dot{middle.x + std::sin(turn) * far * 1.16, middle.y - std::cos(turn) * far * 0.94}; };
    to.plate(oval(middle, 9, 6.8, 18), middle, 0, 0.6, 0.2, black);
    constexpr int kStones = 7;
    for (const int i : {3, 4, 2, 5, 1, 6, 0}) {
        constexpr double kStep = 6.2831853 / kStones, kHalf = kStep * 0.47;
        const double turn = i * kStep, far = i ? 11.6 : 13;
        const Outline stone = {at(turn - kHalf, 7), at(turn - kHalf * 0.96, far - 0.6), at(turn, far), at(turn + kHalf * 0.96, far - 0.6), at(turn + kHalf, 7)};
        to.plate(stone, at(turn, 9.4), -2, i ? 2.4 : 3.4, 0.9, i == 0 ? light : i == 1 || i == 6 ? mid : i == 2 || i == 5 ? shade : dark, 0.3);
    }
    to.cord(oval(middle, 7.2, 5.4, 20), 1.6, 0.8, shade);
    to.ball({middle.x, middle.y, 1}, {6.4, 4.7, 3.4}, gem);
    to.ball({middle.x - 2, middle.y - 1.9, 3.6}, {1.8, 0.9, 0.6}, shine);
}

void add_lair_basin(Modeller& to) { add_basin(to, Matter::kStone); }

}  // namespace

const FloorModels kLanmolaModels{{add_beast, add_beast, add_lair_basin, add_lair_basin}, {add_face, add_gem_arch}};
const FloorModels kMoldormModels{{add_beast, add_skull_slab, add_rocks, add_pedestal}, {add_gem_arch, add_drops}};

}  // namespace beyond
