// The furniture of dungeons, what lies on it, and what hangs on their walls (view/models.h). Each has the colours of its own drawing and stands
// where that is, so that nobody walks into a statue that the game does not have there.
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "tests/model_pack.h"
#include "view/all_around.h"
#include "view/carvings.h"
#include "view/door_carvings.h"
#include "view/paint_box.h"
#include "view/pieces.h"
#include "view/props.h"
#include "view_bodies.h"

using namespace beyond;

namespace {

// The village builds what stands in the caves and mines below it, and the third piece of the sewers is a hole (rims.h).
bool is_of_village(int kind) { return kind == 5 || kind == 9; }
constexpr int kSewers = 4, kFirstRow = 4, kRowsOfKind = 6, kFirstColumn = 116, kWide = 4;

// Whether all pixels that it shows are of its own drawing, which is so many pixels large, or tones of the walls around it (paint_box.h). Dark steel
// and what glows on it are there, too, the lighter reds of the masks, the wet eye of a guard, and the black of the lines that are taken out of a drawing.
bool shows_own(const Corners& corners, float wide, float tall, int kind = -1) {
    constexpr float kPlain = static_cast<float>(Modeller::kPlain);
    const auto is_of = [](const Corner& corner, PaintBox::Colour colour) {
        const float from = static_cast<float>(Props::kOnCanvas) + static_cast<float>(colour * PaintBox::kField);
        return corner.u >= from && corner.u < from + PaintBox::kField;
    };
    const float walls = static_cast<float>(Props::kOnCanvas) + static_cast<float>(PaintBox::of_wall(std::max(kind, 0), 0) * PaintBox::kField);
    return std::all_of(corners.begin(), corners.end(), [&](const Corner& corner) {
        if (kind >= 0 && corner.u >= walls && corner.u < walls + static_cast<float>(kTones * PaintBox::kField)) return true;
        for (const PaintBox::Colour colour : {PaintBox::kBlack, PaintBox::kDullSteel, PaintBox::kPaleGlass, PaintBox::kCarmine, PaintBox::kCoral, PaintBox::kBlush, PaintBox::kOre}) {
            if (is_of(corner, colour)) return true;
        }
        return corner.u >= 0 && corner.u < wide && corner.v >= kPlain && corner.v < kPlain + tall;
    });
}

// How high a body is at a place: its faces have four corners each, row by row.
double height_at(const Corners& corners, double x, double y) {
    double high = 0;
    for (size_t first = 0; first + 4 <= corners.size(); first += 4) {
        for (const auto& [a, b, c] : {std::array<size_t, 3>{0, 1, 2}, {1, 3, 2}}) {
            const auto at = [&](size_t i) { return Vector{static_cast<double>(corners[first + i].x), static_cast<double>(corners[first + i].y), static_cast<double>(corners[first + i].z)}; };
            const Vector from = at(a), one = at(b) - from, other = at(c) - from;
            const double area = one.x * other.y - one.y * other.x;
            if (std::abs(area) < 1e-6) continue;
            const double along = ((x - from.x) * other.y - (y - from.y) * other.x) / area, across = (one.x * (y - from.y) - one.y * (x - from.x)) / area;
            if (along >= 0 && across >= 0 && along + across <= 1) high = std::max(high, from.z + one.z * along + other.z * across);
        }
    }
    return high;
}

// A relief can stand upright and still receive the light of the old sloping panel in the main view.
void test_light_of_relief() {
    const auto panel = [](bool leaning, bool relit) {
        Corners corners;
        ModelSpace floor = space_on_floor(0, 0, 0, 0, 0);
        floor.light = 1;
        floor.light_out = 0;
        Modeller to(floor, true, corners);
        const Modeller old = to.leaning({0, 0, 8}, 0.88);
        const Modeller standing = to.laid({0, 0, 8}, {0, 0, -kPropRise}, Modeller::kViewer * 0.4);
        const Modeller& shape = leaning ? old : standing;
        Modeller front = relit ? shape.lit_as(old) : shape;
        front.surface(1, 1, {}, [](double x, double y) { return Vector{4 * x, 4 * y, x + y}; });
        return corners;
    };
    const Corners old = panel(true, false), standing = panel(false, false), lit = panel(false, true);
    AllAround::set(true);
    const Corners behind = panel(false, true);
    AllAround::set(false);
    check(old.size() == 4 && standing.size() == 4 && lit.size() == 4 && behind.size() == 4, "the relief keeps all four corners");
    if (old.size() != 4 || standing.size() != 4 || lit.size() != 4 || behind.size() != 4) return;
    check(standing[0].colour != old[0].colour, "the two slopes catch different light");
    for (size_t i = 0; i < 4; i++) {
        check(lit[i].x == standing[i].x && lit[i].y == standing[i].y && lit[i].z == standing[i].z, "only the light moves");
        check(lit[i].colour == old[i].colour && behind[i].colour == standing[i].colour, "the lighting pose applies only from above");
    }
}

void test_furniture() {
    Verdict all;
    bool every = true, own = true;
    for (int kind = 0; kind < kFloorKinds; kind++) {
        for (int at = 0; at < 4; at++) {
            const Model model = find_piece_model(kFirstColumn + at * kWide, kFirstRow + kind * kRowsOfKind);
            every = every && (model != nullptr) == (!is_of_village(kind) && !(kind == kSewers && at == 2));
            if (!model) continue;
            const Corners fine = build(true, model);
            // It may lean over its tiles by its round edges, and by nothing more.
            all.add(fine, build(false, model), {{-0.9, -0.5, -4}, {32.9, 33.3, 30}});
            own = own && shows_own(fine, 32, 32, kind);
        }
    }
    all.tell("the furniture of dungeons", 2400);
    check(every, "every piece of furniture has a body, whichever dungeon it is in");
    check(own, "in the colours of its own drawing");
    check(!find_piece_model(117, 4) && !find_piece_model(116, 5) && !find_piece_model(132, 4) && !find_piece_model(116, 76), "and other tiles have none");
}

// They stand in the middle of halls, on tiles that take the place of the floor. Nobody shall see a hole there.
void test_pillars() {
    constexpr int kFirstPillar = 136, kOther = 140, kLine = 4;
    Verdict all;
    bool every = true, own = true, covered = true, upright = true;
    for (int kind = 0; kind < kFloorKinds; kind++) {
        for (const int column : {kFirstPillar, kOther}) {
            const Model model = find_piece_model(column, kFirstRow + kind * kRowsOfKind + kLine);
            every = every && model;
            if (!model) continue;
            const Corners fine = build(true, model);
            const Corners coarse = build(false, model);
            if (column == kFirstPillar) {
                for (const Corners* body : {&fine, &coarse}) {
                    for (const double x : {3.5, 8.0, 12.5}) upright = upright && std::abs(height_at(*body, x, 24.2) - 19 * kPropRise) < 0.01;
                }
            }
            // The horns of knights end a little below the tops of walls.
            all.add(fine, coarse, {{-1.2, 15, -0.1}, {17.2, 33, 33}});
            own = own && shows_own(fine, 16, 32, kind);
            for (const double x : {0.2, 15.8}) {
                for (const double y : {16.2, 31.8}) covered = covered && height_at(fine, x, y) > 0;
            }
        }
    }
    all.tell("the pillars of halls", 1600);
    check(every, "every kind of floor has two of them");
    check(own, "in the colours of their own drawing");
    check(upright, "both levels keep the flat sign nineteen upright rows above the floor");
    check(covered, "and each hides the tiles that it stands on");
    check(!find_piece_model(137, 8) && !find_piece_model(136, 9) && !find_piece_model(136, 80), "and other tiles have none");
}

void test_murals() {
    Verdict all;
    bool own = true;
    int count = 0;
    for (int kind = 0; kind < kFloorKinds; kind++) {
        for (int style = 0; style < kMuralStyles; style++) {
            const Model model = find_mural_model(kind, style);
            if (!model) continue;
            count++;
            const Corners fine = build(true, model);
            // Its lower edge ends above the floor, and it stands out no further than a light does.
            all.add(fine, build(false, model), {{-2.2, -0.5, -6}, {34.2, 26, 10.1}});
            own = own && shows_own(fine, 32, 24, kind);
        }
    }
    all.tell("what hangs on walls", 2000);
    check(count >= 17, "most decorations have a body: " + std::to_string(count));
    check(own, "in the colours of their own drawing");
}

// What is twice as wide on the walls of the fortress, the block of the last floor, the two pedestals that Link climbs, on whose tops he stands, and
// the basin of the fairies.
void test_great_things() {
    Verdict murals, blocks;
    bool own = true, flat = true;
    for (const int style : {0, 1}) {
        const Corners fine = build(true, find_great_mural_model(style));
        murals.add(fine, build(false, find_great_mural_model(style)), {{-0.5, -0.5, -4}, {64.5, 25.5, 12}});
        own = own && shows_own(fine, 64, 24, 11);
    }
    murals.tell("the large carvings of the fortress", 3600);
    for (const auto& [column, row, high] : {std::array<int, 3>{32, 0, 13}, {36, 0, 13}, {134, 84, 11}}) {
        const Model model = find_piece_model(column, row);
        check(model, "the block at " + std::to_string(column) + ", " + std::to_string(row) + " has a body");
        if (!model) continue;
        const Corners fine = build(true, model);
        blocks.add(fine, build(false, model), {{-0.5, -0.5, -0.1}, {32.5, 32.5, 17.4}});
        own = own && shows_own(fine, 32, 32, 11);
        for (const double x : {7.0, 25.0}) flat = flat && std::abs(height_at(fine, x, 24) - high) < 1.2;
    }
    blocks.tell("large blocks", 2400);
    const Corners basin = build(true, find_piece_model(28, 0));
    Verdict basins;
    basins.add(basin, build(false, find_piece_model(28, 0)), {{-0.5, -0.5, -0.1}, {32.5, 32.5, 22}});
    basins.tell("the basin of the fairies", 2400);
    own = own && shows_own(basin, 32, 32);
    check(own, "in the colours of their own drawing");
    check(flat, "and one stands on their tops");
    check(!find_great_mural_model(2) && !find_great_mural_model(-1), "there are no others");
}

// The two beside the door to a boss. Between them they leave the door free, and they are no higher than the wall behind them.
void test_guards() {
    constexpr int kPillarKinds[] = {2, 6, 10};
    Verdict pillars, heads;
    bool own = true, differ = true;
    for (const GuardLook look : {GuardLook::kPrisonPillar, GuardLook::kLanmolaPillar, GuardLook::kMoldormPillar, GuardLook::kHead}) {
        const bool is_head = look == GuardLook::kHead;
        const double wide = is_head ? 24 : 16;
        Corners sides[2];
        for (const bool right : {false, true}) {
            sides[right] = build(true, find_guard_model(look, right));
            (is_head ? heads : pillars).add(sides[right], build(false, find_guard_model(look, right)), {{-0.6, -1.2, -2.2}, {wide + 0.6, 25.2, 9.5}});
            if (!is_head) own = own && shows_own(sides[right], 0, 0, kPillarKinds[static_cast<int>(look)]);
        }
        differ = differ && sides[0].size() == sides[1].size();
    }
    pillars.tell("the pillars beside the door to a boss", 1600);
    heads.tell("the two halves of a head around it", 2400);
    check(own, "the pillars have the tones of the walls around them");
    check(differ, "and the right one is built like the left one");
}

void test_small_things() {
    Verdict all;
    bool own = true;
    int count = 0;
    for (const Upon& upon : kUponTable) {
        const Model model = find_upon_model(upon.left, upon.top);
        if (!model) continue;
        count++;
        const Corners fine = build(true, model);
        const double wide = upon.width * 8, deep = upon.height * 8;
        all.add(fine, build(false, model), {{-0.2, -0.2, -0.5}, {wide + 0.2, deep + 0.7, 12}});
        own = own && shows_own(fine, static_cast<float>(wide), static_cast<float>(deep));
    }
    all.tell("small things on furniture", 1700);
    check(count == 7, "tools and bones have bodies: " + std::to_string(count));
    check(own, "in the colours of their own drawing");
}

// The dead of the catacombs lie in one, whose middle is lower than its ends.
bool is_vault(const Piece& piece) { return piece.left == 120 && piece.top == 22; }

// What lies on furniture lies on its top (Props::find_spot), so a piece's parts are as high there as its model.
void test_tops() {
    bool good = true;
    for (const Piece& piece : kPieceTable) {
        if (!piece.is_furniture()) continue;
        const Model model = find_piece_model(piece.left, piece.top);
        if (!model || piece.parts[0].body == Solid::kCard || piece.parts[0].body == Solid::kBall || piece.parts[1].body == Solid::kBall) continue;
        // Its height where one would lay a thing: in front of its middle, and in a vault before its roof
        constexpr double kX = 12.5;
        const double y = is_vault(piece) ? 23 : 21;
        const SolidSpot spot = find_solid(piece.parts, piece.count_parts(), 32, kX, y);
        const double high = height_at(build(true, model), kX, y);
        if (spot.kind != SolidSpot::kSolid || std::abs(spot.rise - high) > 1) {
            good = false;
            check(false, "what lies on " + std::to_string(piece.left) + ", " + std::to_string(piece.top) + " would be " + std::to_string(spot.rise) + " high, and its top is at " + std::to_string(high));
        }
    }
    check(good, "things lie on the tops of furniture, neither in it nor above it");
}

}  // namespace

int main() {
    open_models();
    test_light_of_relief();
    test_furniture();
    test_pillars();
    test_murals();
    test_great_things();
    test_guards();
    test_small_things();
    test_tops();
    return result();
}
