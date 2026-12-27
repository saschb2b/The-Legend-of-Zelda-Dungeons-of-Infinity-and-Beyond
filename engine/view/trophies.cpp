#include "view/trophies.h"

#include <algorithm>

#include "view/carving_faces.h"
#include "view/hangings.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/prop_builder.h"
#include "view/relief.h"
#include "view/room_cells.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;
constexpr int kFirstColumn = 54, kFirstRow = 86;  // of the sheet, one below the other
constexpr double kMiddle = 16;

Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light); }
Paint bone(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kBone, light); }
Paint clay(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kClay, light); }

// The same on both sides. `side` is -1 on the left.
template <typename Part>
void on_both_sides(Part&& part) {
    for (const int side : {-1, 1}) part([side](double aside) { return kMiddle + side * aside; }, side);
}
void add_spot(Modeller& to, const Dot& middle, double wide, double high, double from, double out, const Paint& paint, double bulge = 0) {
    to.plate(oval(middle, wide, high, to.is_fine() ? 12 : 8), middle, from, from + out, 0.15, paint, bulge);
}

// Somebody's grandfather, whose beard has outlived his hair
void add_portrait(Modeller& to) {
    to.block({5, 2, 0}, {27, 14.4, 0.7}, 0.2, wood(Box::kUmber, 0.8));
    const auto brush = [](PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kClay, light); };  // thick paint, through which one sees no wood
    const Paint skin = brush(Box::kSpice, 1.12), grey = brush(Box::kGreyLinen, 0.95), dark = brush(Box::kHollow, 0.9);
    to.plate(rounded(6, 3, 26, 13.6, 0.2), {kMiddle, 8}, 0.6, 0.9, 0.1, brush(Box::kBlack, 1.3));
    on_both_sides([&](const auto& x, int side) {
        Outline coat{{x(5), 13.5}, {x(5.4), 10.4}, {x(8), 9.6}, {x(9.4), 13.5}};
        if (side > 0) std::reverse(coat.begin(), coat.end());
        to.plate(coat, {x(7), 12}, 0.85, 1, 0.05, brush(Box::kBlueGlass, 0.85));
    });
    add_spot(to, {kMiddle, 8}, 5.2, 5, 0.95, 0.2, skin);
    add_spot(to, {kMiddle + 1.4, 4.6}, 1.5, 0.8, 1.1, 0.15, brush(Box::kPaper, 0.9));
    on_both_sides([&](const auto& x, int) {
        add_spot(to, {x(6), 6.2}, 1.6, 2.6, 1, 0.2, grey);
        add_spot(to, {x(2.3), 8}, 1.3, 0.7, 1.12, 0.1, dark);
        if (to.is_fine()) add_spot(to, {x(2.2), 8.4}, 0.5, 0.35, 1.2, 0.1, brush(Box::kPine));
    });
    // The beard under his nose is as wide as his face.
    to.plate(softened({{kMiddle - 5.4, 13.4}, {kMiddle - 4.2, 11}, {kMiddle, 9.8}, {kMiddle + 4.2, 11}, {kMiddle + 5.4, 13.4}}), {kMiddle, 12}, 1.1, 1.35, 0.1, grey);
    add_spot(to, {kMiddle, 9.6}, 1.1, 0.9, 1.3, 0.2, skin);
    add_spot(to, {kMiddle, 12.6}, 1.4, 0.45, 1.3, 0.1, brush(Box::kDark));
    // Four bars around it
    to.block({4, 0.8, 0}, {28, 3.4, 2}, 0.6, wood(Box::kHoney, 0.95));
    for (const double x : {4.0, 25.4}) to.block({x, 3, 0}, {x + 2.6, 13.4, 1.9}, 0.6, wood(Box::kBrown, 1.1));
    to.block({4, 13, 0}, {28, 15.6, 2.1}, 0.6, wood(Box::kHoney, 0.8));
}

void add_skull(Modeller& to) {
    // Its horns lie on the wall and come forward at their points.
    on_both_sides([&](const auto& x, int) {
        to.rod({{{x(2), 3.4, 2}, 1.7}, {{x(6), 4.2, 2.2}, 1.6}, {{x(10.4), 4.4, 2.8}, 1.2}, {{x(13.6), 2.8, 3.8}, 0.75}, {{x(14.8), 0.2, 4.8}, 0.25}}, bone(Box::kSandStone, 1.05));
    });
    const Outline head = softened({{kMiddle - 5, 2}, {kMiddle + 5, 2}, {kMiddle + 5.2, 6}, {kMiddle + 2.7, 9.4}, {kMiddle + 2.2, 13.6}, {kMiddle - 2.2, 13.6}, {kMiddle - 2.7, 9.4}, {kMiddle - 5.2, 6}}, to.is_fine() ? 2 : 1);
    to.plate(head, {kMiddle, 6.5}, 0.4, 3.2, 1.1, bone(Box::kCreamStone, 0.92), 0.8);
    to.ball({kMiddle, 2.6, 2.6}, {4.4, 1.7, 1.7}, bone(Box::kCreamStone));
    on_both_sides([&](const auto& x, int) {
        add_spot(to, {x(3.3), 6.2}, 1.25, 1.5, 3, 0.5, bone(Box::kBlack, 0.6));
        add_spot(to, {x(0.85), 12}, 0.45, 0.9, 3.1, 0.6, bone(Box::kBlack, 0.6));
    });
    to.rod({{{kMiddle, 4.4, 3.8}, 0.9}, {{kMiddle, 8, 4.1}, 0.8}, {{kMiddle, 10.6, 3.8}, 0.6}}, bone(Box::kWarmCream, 1.14));
}

void add_demon(Modeller& to) {
    const Outline board = softened({{4, 1}, {28, 1}, {27, 9}, {kMiddle + 4, 15.4}, {kMiddle - 4, 15.4}, {5, 9}});
    to.plate(board, {kMiddle, 7}, 0, 1.3, 0.5, wood(Box::kBrown));
    to.plate(softened({{6, 2.6}, {26, 2.6}, {25.2, 8.4}, {kMiddle + 3.4, 13.8}, {kMiddle - 3.4, 13.8}, {6.8, 8.4}}), {kMiddle, 7}, 1.2, 1.5, 0.1, wood(Box::kUmber));
    const Paint skin = clay(Box::kSea, 1.1), shine = clay(Box::kTeal, 0.95);
    on_both_sides([&](const auto& x, int) {
        // Ears like wings
        to.rod({{{x(4), 5, 2.6}, 1.6}, {{x(7.2), 2.4, 3.6}, 2}, {{x(10.4), 2.6, 3.6}, 1.5}, {{x(12), 6.6, 3}, 0.35}}, shine);
    });
    to.ball({kMiddle, 6.4, 3}, {5.6, 5, 3.8}, skin);
    to.ball({kMiddle, 3.4, 5}, {2.6, 2, 1.7}, shine);
    to.ball({kMiddle, 10.4, 5}, {3.4, 2.6, 2.6}, clay(Box::kSea));
    on_both_sides([&](const auto& x, int) {
        to.ball({x(2.9), 6.8, 6}, {1.2, 0.8, 0.8}, painted(Box::kFlame, Matter::kGlaze));
        to.rod({{{x(5), 4.2, 5.4}, 0.9}, {{x(1.2), 6.4, 7}, 0.7}}, clay(Box::kDarkSlate));
        to.rod({{{x(2.6), 11.6, 6}, 0.6}, {{x(3.6), 9.4, 6.6}, 0.2}}, bone(Box::kLinen));
        if (to.is_fine()) add_spot(to, {x(1.1), 9.8}, 0.45, 0.4, 7.2, 0.3, clay(Box::kNight, 0.7));
    });
}

// It is angry: bands of gold run around its eyes and meet above its nose.
void add_red_mask(Modeller& to) {
    const Outline face = softened({{kMiddle - 4.6, 0.6}, {kMiddle + 4.6, 0.6}, {kMiddle + 7.4, 3.4}, {kMiddle + 7.2, 10.6}, {kMiddle + 5, 14.8}, {kMiddle - 5, 14.8}, {kMiddle - 7.2, 10.6}, {kMiddle - 7.4, 3.4}}, to.is_fine() ? 2 : 1);
    const Paint red = clay(Box::kScarlet, 1.02), dark = clay(Box::kDarkRed, 0.9), hot = clay(Box::kEmber, 0.95), gold = clay(Box::kGold, 0.92), night = clay(Box::kNight, 0.6);
    to.plate(face, {kMiddle, 7.5}, 0, 3, 1.2, red, 1);
    on_both_sides([&](const auto& x, int) {
        // The band over its forehead, and the brows below it
        to.rod({{{x(0), 1.3, 4}, 0.75}, {{x(3.6), 1.4, 3.7}, 0.75}, {{x(6.6), 3.2, 2.8}, 0.6}}, gold);
        to.rod({{{x(1), 5.6, 4.8}, 0.7}, {{x(3.4), 4, 4.4}, 0.6}, {{x(6.6), 4.4, 3}, 0.5}}, dark);
        to.rod({{{x(2.4), 6.4, 4.5}, 0.5}, {{x(4.2), 5.4, 4.4}, 0.6}, {{x(6.6), 6, 3.2}, 0.5}}, gold);
        // Its eyes
        add_spot(to, {x(4.4), 8.6}, 2.3, 1.9, 3.2, 0.7, gold);
        add_spot(to, {x(4.3), 8.7}, 1.3, 1.1, 3.8, 0.25, night);
        to.ball({x(4.6), 11, 3.4}, {1.8, 0.8, 0.9}, hot);
        to.ball({x(1.9), 7.6, 4.3}, {0.8, 1.1, 0.7}, hot);
    });
    to.rod({{{kMiddle, 3, 4.1}, 0.9}, {{kMiddle, 7, 4.9}, 1.1}, {{kMiddle, 9, 5.2}, 1.4}}, red);
    to.ball({kMiddle, 10, 5.4}, {1.3, 0.7, 0.8}, gold);
    // Its lip and all of its teeth
    to.rod({{{kMiddle - 3.8, 11.6, 3.8}, 0.5}, {{kMiddle, 11.2, 4.4}, 0.6}, {{kMiddle + 3.8, 11.6, 3.8}, 0.5}}, gold);
    to.plate(rounded(kMiddle - 4.8, 11.8, kMiddle + 4.8, 13.8, 0.6), {kMiddle, 12.8}, 2.8, 3.6, 0.2, night);
    const int teeth = to.is_fine() ? 6 : 3;
    for (int i = 0; i < teeth; i++) {
        const double wide = 8.8 / teeth, left = kMiddle - 4.4 + i * wide;
        to.block({left + 0.2, 12, 3.4}, {left + wide - 0.2, 13.5, 4.1}, 0.2, bone(Box::kPaper, 1));
    }
}

// And this one has wept.
void add_blue_mask(Modeller& to) {
    const Paint blue = clay(Box::kSapphire, 0.86), pale = clay(Box::kSky, 1.06), dark = clay(Box::kSea, 0.9), night = clay(Box::kNight, 0.6);
    const Outline face = softened({{kMiddle - 3.8, 0.4}, {kMiddle + 3.8, 0.4}, {kMiddle + 7.4, 4}, {kMiddle + 7.2, 10}, {kMiddle + 4.2, 14.8}, {kMiddle - 4.2, 14.8}, {kMiddle - 7.2, 10}, {kMiddle - 7.4, 4}}, to.is_fine() ? 2 : 1);
    to.plate(face, {kMiddle, 7}, 0, 3.2, 1.4, blue, 1.4);
    to.ball({kMiddle, 3, 2.6}, {4.6, 2.4, 2}, pale);
    to.plate(softened({{kMiddle - 4.4, 12.6}, {kMiddle + 4.4, 12.6}, {kMiddle + 3.4, 14.7}, {kMiddle - 3.4, 14.7}}), {kMiddle, 13.6}, 2.6, 3.6, 0.4, dark);
    on_both_sides([&](const auto& x, int) {
        // Two short horns that lie on its temples
        to.rod({{{x(3.4), 5.2, 3.9}, 0.4}, {{x(4.8), 4.6, 4}, 1.1}, {{x(6.4), 3.6, 3.6}, 1.1}, {{x(7.2), 2.4, 3.2}, 0.5}}, painted(Box::kGold, Matter::kBone, 1));
        // Eyes that hang down at their outer ends
        to.plate(softened({{x(1.6), 7.4}, {x(5), 8}, {x(5.6), 10.6}, {x(2.6), 10}}), {x(3.7), 9}, 3.4, 4.7, 0.15, night);
        to.rod({{{x(1), 6.4, 4.8}, 0.6}, {{x(5.8), 7.6, 4}, 0.5}}, pale);
        if (to.is_fine()) to.ball({x(4.6), 11.4, 4.1}, {0.6, 0.9, 0.4}, pale);
    });
    to.rod({{{kMiddle - 3, 13.2, 4}, 0.55}, {{kMiddle - 1.4, 12.2, 4.4}, 0.6}, {{kMiddle + 1.4, 12.2, 4.4}, 0.6}, {{kMiddle + 3, 13.2, 4}, 0.55}}, night);
}

constexpr void (*kModels[Trophy::kKinds])(Modeller&) = {add_portrait, add_skull, add_demon, add_red_mask, add_blue_mask};

}  // namespace

int Trophy::tile(int kind, int at) { return (kFirstRow + kind * kRows + at / kColumns) * Sheet::kColumns + kFirstColumn + at % kColumns; }

std::vector<Trophy> find_trophies(const RoomTiles& tiles) {
    std::vector<Trophy> trophies;
    const auto is_there = [&](const Trophy& trophy) {
        for (int at = 0; at < Trophy::kColumns * Trophy::kRows; at++) {
            const int column = trophy.column + at % Trophy::kColumns, row = trophy.row + at / Trophy::kColumns;
            if (tiles.at(RoomTiles::kDecor, column, row) != static_cast<uint32_t>(Trophy::tile(trophy.kind, at))) return false;
        }
        return Sheet::is_wall(tiles.at(RoomTiles::kWalls, trophy.column, trophy.row));
    };
    for (int at = 0; at < tiles.columns * tiles.rows; at++) {
        for (int kind = 0; kind < Trophy::kKinds; kind++) {
            const Trophy trophy{kind, at % tiles.columns, at / tiles.columns};
            if (is_there(trophy)) trophies.push_back(trophy);
        }
    }
    return trophies;
}

void add_trophy(Modeller& to, int kind) { kModels[kind](to); }

void add_trophies(PropBuilder& to, const std::vector<Trophy>& trophies, const Relief& relief, double x, double y) {
    constexpr double kWide = Trophy::kColumns * kTile, kTall = Trophy::kRows * kTile, kWall = Walls::kDeep * kTile;
    for (const Trophy& trophy : trophies) {
        const Walls* const walls = relief.walls_of(false);
        // They hang under the upper edge of a wall, whose picture is a row higher than theirs.
        WallFrame frame(WallFrame::kNorth, x + trophy.column * kTile, y + trophy.row * kTile, kWide, kWall);
        if (!walls || !frame.hang(*walls, kWide / 2)) continue;
        ModelSpace space = space_on_wall(frame);
        // Its colours are its own.
        space.u = space.v = space.right_v = space.down_u = 0;
        space.right_u = space.down_v = 1;
        std::vector<Corner> corners;
        add_wall_shade({2, 1, kWide + 1, kTall + 5, 0.5}, frame, corners);
        Modeller model(space, to.is_fine(), corners);
        add_trophy(model, trophy.kind);
        add_to_wall(to, Props::kHungUpper, frame, corners, true);
    }
}

}  // namespace beyond
