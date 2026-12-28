// What the floors look like: the design is the game's, in its hues, and the stones are bodies (view/ground_styles.h, view/ground_looks.h,
// view/ground_painter.h, view/ground_pieces.h). Without a window.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "ground_room.h"
#include "system_checks.h"
#include "view/ground_cloth.h"
#include "view/ground_fields.h"
#include "view/ground_pieces.h"
#include "view/paint_box.h"
#include "view/plants.h"
#include "view/tones.h"

using namespace beyond;

namespace {

void test_styles() {
    bool all_known = true, all_flat = true, all_seen = true;
    for (int kind = 1; kind < Style::kKinds; kind++) {
        const Style& style = style_of(kind);
        all_known = all_known && style.sort != Style::kNone;
        if (style.sort != Style::kStones && style.sort != Style::kWood) continue;
        const Paint& paint = style.tint.colour;
        const float bright = 0.30f * paint.red + 0.59f * paint.green + 0.11f * paint.blue;
        all_seen = all_seen && std::max({paint.red, paint.green, paint.blue}) > 0.2f && bright < 0.67f;
        all_flat = all_flat && std::fabs(style.shape.dome) + style.laying.lift + 12 * style.laying.tilt < 1.35f;
    }
    check(all_known, "there is a style for every kind of ground");
    check(all_seen, "stones are neither black nor white");
    check(all_flat, "feet stand on all of them");
}

// The design is the game's: stones have the hue that is drawn there, a little weathered.
void test_hues() {
    for (int area = 0; area < 12; area++) {
        for (const int column : {42, 46}) {
            Room room(16, 16);
            room.lay(Map::kFloor, 1, 1, 14, 14, column, 4 + 6 * area);
            GroundPlan plan = room.read();
            plan.is_swept = true;  // Dust has a colour of its own.
            const Painted painted = paint(plan);
            if (painted.plan.sort(60, 60) != Style::kStones) continue;
            double across = 0, down = 0, all = 0;
            for (size_t at = 0; at < painted.picture.rgba.size(); at += 4) {
                const uint8_t* const pixel = &painted.picture.rgba[at];
                if (!pixel[3]) continue;
                across += pixel[0] - 0.5 * (pixel[1] + pixel[2]), down += std::sqrt(0.75) * (pixel[1] - pixel[2]), all += std::max({pixel[0], pixel[1], pixel[2]});
            }
            const double hue = std::atan2(down, across) * 180 / std::acos(-1), full = std::hypot(across, down) / all;
            const std::string who = "the floor of area " + std::to_string(area + 1) + (column > 42 ? ", the second one: " : ": ");
            check(std::fabs(hue - 30) < 25, who + "its hue is that of the drawing, 30 degrees, and not " + std::to_string(hue));
            check(full > 0.15 && full < 0.43, who + "it is not as full as there, 0.43, but has a colour: " + std::to_string(full));
        }
    }
}

float fullness(const Colour& colour) {
    const auto [least, most] = std::minmax({colour.red, colour.green, colour.blue});
    return (most - least) / most;
}

// In the light of the village it is like old copper: clearly green, and calmer than what grows beside it and than the roof of a green house.
void test_paving() {
    constexpr int kVillage = 6;
    const Tone tone = tone_of(kVillage);
    const float* const leaf = kPlantPalette[kHedgeColours * kColoursOfPlant + 1];
    const Pixels paints = PaintBox::picture();
    const uint8_t* const slate = &paints.rgba[static_cast<size_t>(PaintBox::kGreen * PaintBox::kField * 4)];
    const float hedge = fullness(toned(tone, {leaf[0], leaf[1], leaf[2]}, Matter::kLeaves));
    const float roof = fullness(toned(tone, {slate[0] / 255.0f, slate[1] / 255.0f, slate[2] / 255.0f}, Matter::kRoof));
    Room room(16, 16);
    room.lay(Map::kFloorLower, 1, 1, 14, 14, kMintLeft, kMintTop);
    const Painted painted = paint(room.read(true, false));
    Colour sum;
    for (size_t at = 0; at < painted.picture.rgba.size(); at += 4) {
        const uint8_t* const pixel = &painted.picture.rgba[at];
        // Only the stones: moss lies in the joints.
        if (pixel[3] && pixel[1] > 110) sum = sum + Colour{pixel[0] / 255.0f, pixel[1] / 255.0f, pixel[2] / 255.0f};
    }
    const Colour seen = toned(tone, sum * (0.6f / std::max({sum.red, sum.green, sum.blue, 1.0f})), Matter::kStone);
    const float hue = 60 * (2 + (seen.blue - seen.red) / (seen.green - std::min(seen.red, seen.blue)));
    check(sum.green > 1000 && seen.green > std::max(seen.red, seen.blue) && hue > 100 && hue < 170, "the paving of the village is mint green: " + std::to_string(hue));
    check(fullness(seen) < 0.85f * std::min(hedge, roof), "and calmer than hedges and roofs: " + std::to_string(fullness(seen)));
}

// Where the drawing runs on from tile to tile, nothing may show where one of them ends.
void test_one_piece() {
    Room room(16, 16);
    room.lay(Map::kFloor, 1, 1, 14, 14, kClayLeft, kClayTop);
    const Painted painted = paint(room.read());
    const int fine = painted.skin.width / painted.plan.width(), side = 16 * fine;
    const auto step_at = [&](bool at_edge) {
        double sum = 0;
        int count = 0;
        for (int y = 0; y < painted.skin.height; y++) {
            for (int x = 1; x < painted.skin.width; x++) {
                if (painted.plan.ground((x - 1) / fine, y / fine) != Style::kSewers || painted.plan.ground(x / fine, y / fine) != Style::kSewers) continue;
                if ((x % side == 0) != at_edge) continue;
                const auto high = [&](int at) { return static_cast<int>(painted.skin.texel(at, y) >> 16 & 255); };
                sum += std::abs(high(x) - high(x - 1));
                count++;
            }
        }
        return sum / count;
    };
    const double there = step_at(true), elsewhere = step_at(false);
    check(there < 1.3 * elsewhere, "the clay of the sewers has no joints around its tiles: " + std::to_string(there) + " is as uneven as " + std::to_string(elsewhere));
}

// One knows the basement by its red brown border and the prison by its green one, on both floors of a room, and the walls throw their shade on it.
void test_borders() {
    constexpr float kPiece[kKerbPieces] = {0, 0, 1};
    // The stones of the prison are painted lighter than one sees its floor: that shines less than its border, and has dark joints. On the lower floor its border is an eighth darker.
    const auto is_light = [](const GroundTexel& texel, Style::Kind floor) {
        const auto bright = [](const auto& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; };
        return bright(texel) > 0.70f * bright(style_of(floor).tint.colour);
    };
    for (const bool lower : {false, true}) {
        const GroundTexel red = shade_kerb(GroundPlace(), 1, lower, kPiece), green = shade_kerb(GroundPlace(), 2, lower, kPiece);
        check(red.red > 1.6f * red.green && red.green > red.blue && is_light(red, Style::kCellar), "the border of the basement is red brown and about as light as the floor");
        check(green.green > 1.8f * std::max(green.red, green.blue) && is_light(green, Style::kPrison), "that of the prison is green and about as light as the floor");
    }
}

// The mines: one large stone in each pattern, where it is drawn, small ones around it, and between them trodden earth
void test_sunken() {
    constexpr int kPatterns = 64;
    Room room(18, 18);
    room.lay(Map::kFloor, 1, 1, 16, 16, 42, 58);
    const GroundPlan plan = room.read();
    int large = 0, all = 0;
    float covered = 0;
    for (const Slab& slab : lay_slabs(plan)) {
        if (slab.count == 0) continue;
        const float wide = slab.right - slab.left, tall = slab.bottom - slab.top;
        all++;
        large += wide > 8.4f && tall > 6;
        covered += 0.8f * wide * tall / static_cast<float>(square_of(kPattern));
    }
    check(plan.ground(20, 20) == Style::kGravel && large > 0.8f * kPatterns && large < 1.3f * kPatterns && all > 3 * kPatterns,
          "in the mines one stone of each pattern is large: " + std::to_string(large) + " of " + std::to_string(all));
    check(covered > 0.35f * kPatterns && covered < 0.80f * kPatterns, "and there is earth between them: " + std::to_string(covered / kPatterns));
}

void test_painting() {
    // Every kind that has a pattern of its own, all over a room
    const std::pair<int, int> patterns[] = {{42, 4}, {46, 4}, {42, 10}, {42, 16}, {46, 16}, {42, 22}, {42, 28}, {46, 28}, {42, 34}, {44, 34}, {42, 40}, {46, 40}, {42, 46}, {42, 52},
                                            {44, 52}, {42, 58}, {44, 58}, {42, 64}, {46, 64}, {42, 70}, {46, 70}, {52, 2}, {30, 80}, {135, 88}, {20, 0}};
    bool all_there = true, all_same = true, all_low = true, all_even = true, all_dark = true;
    for (const auto& [column, row] : patterns) {
        Room room(14, 10);
        room.lay(Map::kFloor, 1, 1, 12, 8, column, row);
        room.at(Map::kFloor, 6, 5) = 0;
        const GroundPlan plan = room.read();
        const Painted one = paint(plan), again = paint(plan), light = paint(plan, 2, true);
        all_same = all_same && one.picture.rgba == again.picture.rgba && one.skin.rgba == again.skin.rgba;
        double sum = 0, light_sum = 0;
        int count = 0, dazzling = 0;
        for (int at = 0; at < plan.width() * plan.height(); at++) {
            const int x = at % plan.width(), y = at / plan.width();
            const bool is_ground = plan.ground(x, y) != Style::kNothing;
            all_there = all_there && one.picture.rgba[static_cast<size_t>(at) * 4 + 3] == (is_ground ? 1 : 255);
            if (!is_ground) continue;
            count++;
            for (int part = 0; part < 3; part++) sum += one.picture.rgba[static_cast<size_t>(at * 4 + part)], light_sum += light.picture.rgba[static_cast<size_t>(at * 4 + part)];
            const uint8_t* const texel = &one.skin.rgba[static_cast<size_t>((y * 3 + 1) * one.skin.width + x * 3 + 1) * 4];
            const float high = (static_cast<float>(texel[2]) / 255 - 0.5f) * 2.2f * GroundPainter::kBump / 3;
            all_low = all_low && high > -1.3f && high < 1.0f;
            dazzling += texel[3] == 255;
            all_dark = all_dark && texel[1] >= 120;
        }
        all_even = all_even && std::fabs(sum - light_sum) < 0.03 * sum && dazzling < count / 50;
        check(light.skin.width == plan.width() * 2 && one.skin.width == plan.width() * 3, "a skin has so many texels for each pixel");
    }
    check(all_there, "every pixel of the ground is painted, and no other one");
    check(all_same, "always in the same way");
    check(all_low, "nothing lies so high or so deep that a foot would hang in the air");
    check(all_even, "and the lighter qualities have the same colours");
    check(all_dark, "nothing glows in the joints where no lava is");
}

// Water in the dark shows what little light there is. A black puddle would be a hole in the floor.
void test_puddles() {
    bool all_seen = true;
    for (const auto& [column, row] : {std::pair(42, 10), {42, 28}}) {
        Room room(50, 40);
        room.lay(Map::kFloor, 1, 1, 48, 38, column, row);
        const GroundPlan plan = room.read();
        const Painted floor = paint(plan);
        double bright[2] = {};
        int count[2] = {};
        for (int at = 0; at < plan.width() * plan.height(); at++) {
            const int x = at % plan.width(), y = at / plan.width();
            if (plan.ground(x, y) == Style::kNothing) continue;
            const uint8_t *const texel = &floor.skin.rgba[static_cast<size_t>((y * 3 + 1) * floor.skin.width + x * 3 + 1) * 4], *const colour = &floor.picture.rgba[static_cast<size_t>(at) * 4];
            const bool is_wet = texel[0] > 240;
            bright[is_wet] += (colour[0] + colour[1] + colour[2]) * texel[3];
            count[is_wet]++;
        }
        all_seen = all_seen && count[1] > 500 && count[0] > 4 * count[1] && bright[1] / count[1] > 0.7 * bright[0] / count[0];
    }
    check(all_seen, "there are puddles, and none is much darker than the floor around it");
}

// A plate is cut into the floor: all of it is there, and around it the stones lie as they would without it.
void test_plates() {
    constexpr int kLeft = 8, kTop = 6, kFine = 3, kSide = 2 * kTile * kFine;
    bool all_stay = true, all_whole = true;
    std::vector<uint8_t> first;
    for (const auto& [column, row] : {std::pair(42, 4), {42, 10}, {42, 16}, {42, 22}, {42, 70}}) {
        Room room(20, 16);
        room.lay(Map::kFloor, 1, 1, 18, 14, column, row);
        const std::vector<Slab> before = lay_slabs(room.read());
        room.lay(Map::kWater, kLeft, kTop, 2, 2, 52, 2);
        const GroundPlan plan = room.read();
        for (const Slab& slab : lay_slabs(plan)) {
            const auto same = [&](const Slab& other) { return other.x == slab.x && other.y == slab.y && other.wide == slab.wide && other.tall == slab.tall; };
            all_stay = all_stay && (slab.ground == Style::kPlates || std::any_of(before.begin(), before.end(), same));
        }
        const GroundSkin skin = paint(plan, kFine).skin;
        std::vector<uint8_t> plate;
        for (int at = 0; at < square_of(kSide); at++) plate.push_back(skin.rgba[static_cast<size_t>(((kTop * kTile * kFine + at / kSide) * skin.width + kLeft * kTile * kFine + at % kSide) * 4 + 2)]);
        if (first.empty()) first = plate;
        all_whole = all_whole && plate == first;
    }
    check(all_stay, "stones around a plate lie as without it");
    check(all_whole, "and it is whole on every floor");
}

// The pavement of the village goes on from room to room: a stone at the border is the same one in both.
void test_next_room() {
    constexpr int kSide = 16, kWidth = kSide * kTile;
    const auto soft_at = [](GroundFields& fields, int x, int y) {
        GroundPlace here;
        here.x = x;
        fields.find_row(y, 0, kSide);
        fields.put(here);
        return here;
    };
    for (const bool is_below : {false, true}) {
        Room both(is_below ? kSide : 2 * kSide, is_below ? 2 * kSide : kSide);
        const Room one(kSide, kSide);
        // One tile aside, so that a row of stones lies across the border
        for (int at = 0; at < both.columns * both.rows; at++) both.at(Map::kFloor, at % both.columns, at / both.columns) = tile(kMintLeft + (at + 1) % 2, kMintTop + (at / both.columns + 1) % 2);
        GroundPlan plans[2];
        std::vector<Slab> slabs[2];
        for (int part = 0; part < 2; part++) {
            RoomTiles tiles = both.tiles(true);
            tiles.columns = tiles.rows = kSide;
            (is_below ? tiles.row : tiles.column) = part * kSide;
            (is_below ? tiles.y : tiles.x) = part * kWidth;
            plans[part] = read_ground(Sheet(), pictures(), tiles, one.cells, true, 7 + part);
            slabs[part] = lay_slabs(plans[part]);
        }
        const auto end = [&](const Slab& slab) { return is_below ? slab.bottom : slab.right; };
        const auto begin = [&](const Slab& slab) { return is_below ? slab.top : slab.left; };
        const float right = is_below ? 0 : kWidth, down = is_below ? kWidth : 0;
        const auto near = [](float a, float b) { return std::fabs(a - b) < 0.01f; };
        int count = 0, same = 0;
        for (const Slab& slab : slabs[0]) {
            if (slab.count == 0 || begin(slab) > kWidth - 1 || end(slab) < kWidth + 1) continue;
            count++;
            same += std::any_of(slabs[1].begin(), slabs[1].end(), [&](const Slab& other) {
                return near(other.x + right, slab.x) && near(other.y + down, slab.y) && near(other.wide, slab.wide) && near(other.tall, slab.tall) && near(other.lift, slab.lift) &&
                    near(other.colour.red, slab.colour.red) && near(other.colour.green, slab.colour.green) && near(other.colour.blue, slab.colour.blue);
            });
        }
        check(count > 4 && same == count, "stones at the border of two rooms: " + std::to_string(count) + ", the same in both: " + std::to_string(same));
        const auto most_at_border = [&] {
            GroundFields first(plans[0], 1), second(plans[1], 1);
            while (first.step() || second.step()) {}
            float most = 0;
            for (int i = 0; i < kWidth; i++) {
                const GroundPlace last = is_below ? soft_at(first, i, kWidth - 1) : soft_at(first, kWidth - 1, i), next = is_below ? soft_at(second, i, 0) : soft_at(second, 0, i);
                most = std::max({most, std::fabs(last.blotch - next.blotch), std::fabs(last.warp - next.warp)});
            }
            return most;
        };
        const float most = most_at_border();
        check(most < 0.35f, "and what changes softly goes on there, by no more than " + std::to_string(most));
        plans[0].goes_on = plans[1].goes_on = true;
        const float seen = most_at_border();
        check(most > 0 && seen == 0, "Where a window shows both there is no step at all: " + std::to_string(seen));
    }
}

// And the waves of sand are flat there: none ends in an edge of light and shade.
void test_next_sand() {
    constexpr int kSide = 16, kWidth = kSide * kTile;
    Room room(kSide, kSide);
    room.lay(Map::kFloor, 0, 0, kSide, kSide, 42, 4 + 6 * 6);
    for (int at = 0; at < square_of(kSide); at++) room.cells.grid.cell(at % kSide + kRim, at / kSide + kRim) = kCellCover | kCellInner;
    GroundPlan plan = room.read(true);
    const auto steepest = [&](bool at_border) {
        GroundFields fields(plan, 1);
        while (fields.step()) {}
        float most = 0;
        for (int at = 0; at < square_of(kWidth); at++) {
            GroundPlace here;
            here.x = at % kWidth;
            const int y = at / kWidth;
            if (here.x == 0) fields.find_row(y, 0, kSide);
            if (at_border && std::min({here.x, y, kWidth - 1 - here.x, kWidth - 1 - y}) > 0) continue;
            fields.put(here);
            most = std::max({most, std::fabs(here.lean), here.rise});
        }
        return most;
    };
    check(steepest(true) > 0.05f, "sand has a slope at the border of its room: " + std::to_string(steepest(true)));
    plan.goes_on = true;
    check(steepest(true) < 0.001f && steepest(false) > 1, "but where a window shows the next one it is flat there, and only there: " + std::to_string(steepest(true)) + ", " + std::to_string(steepest(false)));
}

// Sand is blown over all that lies in it, but whoever has laid stones there keeps most of each free.
void test_sand() {
    constexpr int kStones = 28, kInner = 10;
    const auto place = [](int stone, int at) { return ((4 + stone / 7 * 4) * kTile + 3 + at / kInner) * 34 * kTile + (4 + stone % 7 * 4) * kTile + 3 + at % kInner; };
    Room room(34, 22);
    room.lay(Map::kFloor, 1, 1, 32, 20, 42, 4 + 6 * 6);
    const Pixels sand = paint(room.read(true)).picture;
    for (int stone = 0; stone < kStones; stone++) room.lay(Map::kWater, 4 + stone % 7 * 4, 4 + stone / 7 * 4, 2, 2, 33, 80);
    const Pixels stones = paint(room.read(true)).picture;
    int seen = 0, free = 0;
    for (int stone = 0; stone < kStones; stone++) {
        int own = 0;
        for (int at = 0; at < square_of(kInner); at++) {
            const size_t pixel = static_cast<size_t>(place(stone, at)) * 4;
            int differs = 0;
            for (size_t part = 0; part < 3; part++) differs += std::abs(sand.rgba[pixel + part] - stones.rgba[pixel + part]);
            own += differs > 30;
        }
        seen += own > square_of(kInner) / 5;
        free += own;
    }
    check(seen > kStones * 9 / 10 && free > kStones * square_of(kInner) * 2 / 3, "stones that are laid in sand look out of it");
}

void test_pieces() {
    const Grit grit;
    GroundPainter painter(GroundPieces::plan(), grit, 3, false);
    while (painter.step()) {}
    const Pixels picture = painter.take_picture();
    const GroundSkin skin = painter.take_skin();
    const auto of_pixel = [&](int x, int y) { return &picture.rgba[static_cast<size_t>((y * picture.width + x) * 4)]; };
    const auto of_texel = [&](int x, int y) { return &skin.rgba[static_cast<size_t>((y * skin.width + x) * 4)]; };
    constexpr int kSide = GroundPieces::kSide, kFine = 3;
    check(picture.width == GroundPieces::kCount * kSide && picture.height == kSide && skin.width == picture.width * kFine, "all pieces lie side by side");
    for (int kind = 0; kind < GroundPieces::kCount; kind++) {
        const int moves = style_of(Style::kPieces + kind).moves;
        int even = 0, marked = 0, glowing = 0, same = 0;
        for (int y = 0; y < kSide; y++) {
            for (int x = 0; x < kSide; x++) {
                const bool is_across = moves > 2;
                const uint8_t *const here = of_pixel(kind * kSide + x, y), *const next = of_pixel(kind * kSide + (is_across ? (x + 1) % kSide : x), is_across ? y : (y + 1) % kSide);
                even += std::equal(here, here + 3, next);
            }
        }
        for (int at = 0; at < square_of(kSide * kFine); at++) {
            constexpr int kAll = kSide * kFine, kStep = 8 * kFine;
            const int x = at % kAll, y = at / kAll;
            const uint8_t* const here = of_texel(kind * kAll + x, y);
            marked += here[0] * 10 / 255 == moves - 1;
            glowing += here[1] < 120;
            const uint8_t* const later = moves > 2 ? of_texel(kind * kAll + (x + kStep) % kAll, y) : of_texel(kind * kAll + x, (y + kStep) % kAll);
            // Numbers with a point are not the same after some steps to the last place.
            same += std::equal(here, here + 4, later, [](int one, int other) { return std::abs(one - other) <= 1; });
        }
        const std::string name = "piece " + std::to_string(kind) + ": ";
        if (moves) {
            check(even == square_of(kSide), name + "its picture has no pattern along its way");
            check(marked == square_of(kSide * kFine), name + "its skin says everywhere where it goes");
            check(same == square_of(kSide * kFine), name + "its skin begins again after a step");
            // Whoever plays has to see from afar that this floor moves, and which way.
            const bool is_across = moves > 2;
            const int rail = of_pixel(kind * kSide + (is_across ? 8 : 0), is_across ? 0 : 8)[1], plate = of_pixel(kind * kSide + 8, 8)[1];
            check(rail < 30 && plate > 70, name + "it lies between black rails, " + std::to_string(rail) + " and " + std::to_string(plate));
            int darkest = 255, lightest = 0;
            for (int at = 0; at < 8 * kFine; at++) {
                const int bright = of_texel(kind * kSide * kFine + (is_across ? at : 6 * kFine), is_across ? 6 * kFine : at)[3];
                darkest = std::min(darkest, bright), lightest = std::max(lightest, bright);
            }
            check(darkest < 60 && lightest > 190, name + "black and light lines run across it");
        } else {
            check(of_texel(kind * kSide * kFine + 20, 20)[0] >= 150, name + "it does not move");
        }
        check((glowing > 200) == (Style::kPieces + kind == Style::kWarp), name + "only a warp has light of its own");
    }
}

// The castle: large dark slates, each with a light ring on it, and small light ones between them.
void test_slates() {
    const TilePictures sheet = draw_sheet([](int x, int y) {
        return std::abs(x % kPattern - kTile) + std::abs(y % kPattern - kTile) < kTile ? 0x5a737bu : 0x6b848cu;
    });
    Room room(24, 24);
    room.lay(Map::kFloor, 1, 1, 22, 22, 42, 4);
    const Painted floor = paint(room.read(false, true, sheet));
    const float ring = style_of(Style::kCastle).shape.ring;
    double wide[2] = {};
    int count[2] = {};
    Light rings[2], fields[2];
    for (const Slab& slab : lay_slabs(floor.plan)) {
        if (slab.count == 0 || !lies_inside(slab, 24)) continue;
        wide[slab.is_dark] += slab.wide;
        count[slab.is_dark]++;
        for (float y = slab.top; y < slab.bottom; y += 0.33f) {
            for (float x = slab.left; x < slab.right; x += 0.33f) {
                float in = 100;
                for (int i = 0; i < slab.count; i++) in = std::min(in, slab.sides[i].at(x, y));
                if (std::fabs(in - ring) < 0.25f) rings[slab.is_dark].add(floor, x, y);
                else if (in > ring + 1) fields[slab.is_dark].add(floor, x, y);
            }
        }
    }
    check(count[0] > 50 && count[1] > 50 && wide[1] / count[1] > 1.2 * wide[0] / count[0],
          "dark slates are larger than light ones: " + std::to_string(wide[1] / count[1]) + " and " + std::to_string(wide[0] / count[0]));
    check(rings[1].mean() > 1.12 * fields[1].mean() && rings[0].mean() < 1.06 * fields[0].mean(),
          "and have a light ring: " + std::to_string(rings[1].mean() / fields[1].mean()) + ", but light ones have none: " + std::to_string(rings[0].mean() / fields[0].mean()));
}

// Rose tiles, those of the fortress and the plates of its guards have a frame with small squares in it, and others there have lines across their corners.
void test_frames() {
    for (const auto& [column, row, is_plate] : {std::tuple(46, 4, false), {42, 70, false}, {46, 70, false}, {52, 2, true}}) {
        Room room(24, 24);
        room.lay(Map::kFloor, 1, 1, 22, 22, is_plate ? 42 : column, is_plate ? 4 : row);
        if (is_plate) {
            for (int i = 0; i < 25; i++) room.lay(Map::kWater, 2 + i % 5 * 4, 2 + i / 5 * 4, 2, 2, column, row);
        }
        const Painted floor = paint(room.read());
        const uint8_t kind = floor.plan.ground((is_plate ? 3 : 8) * kTile, (is_plate ? 3 : 8) * kTile);
        const Style::Shape& shape = style_of(kind).shape;
        Light lines, fields;
        for (const Slab& slab : lay_slabs(floor.plan)) {
            if (slab.count == 0 || slab.ground != kind || !lies_inside(slab, 24)) continue;
            for (int i = 0; i < 4; i++) {
                const float right = i % 2 ? 1.0f : -1.0f, down = i / 2 ? 1.0f : -1.0f;
                const auto add = [&](Light& to, float across, float along) { to.add(floor, slab.x + right * across, slab.y + down * along); };
                if (shape.notched) {
                    const float in = shape.frame + (shape.thin > 0 ? 1.15f : 0.6f);  // of a thin line only the outline is there
                    add(lines, 0.2f, slab.tall - in), add(lines, slab.wide - in, 0.2f);
                    add(fields, 3.2f, slab.tall - in), add(fields, slab.wide - in, 3.2f);
                } else {
                    add(lines, 2.5f, 5.6f), add(lines, 4.6f, 3.0f);
                    add(fields, 0.6f, 5.6f), add(fields, 4.6f, 0.6f);
                }
            }
        }
        const double lighter = lines.mean() / fields.mean() - 1;
        check(shape.notched != shape.cornered && lines.count > 150 && lighter > 0.4 * style_of(kind).tint.band,
              "tiles at " + std::to_string(column) + ", " + std::to_string(row) + " have the lines of their drawing: " + std::to_string(lighter));
    }
}

// The red rock of the volcano has lumps of all forms, and only the drawing says where one ends.
void test_lumps() {
    const auto is_line = [](int x, int y) { return (x + y) % kPattern < 3; };
    const TilePictures sheet = draw_sheet([&](int x, int y) { return is_line(x, y) ? 0x301010u : 0x803030u; });
    Room room(20, 20);
    room.lay(Map::kFloor, 1, 1, 18, 18, 46, 64);
    const Painted floor = paint(room.read(false, true, sheet));
    Light lines, lumps;
    for (int at = 0; at < square_of(16 * kTile); at++) {
        const int x = 2 * kTile + at % (16 * kTile), y = 2 * kTile + at / (16 * kTile);
        // What lies beside a line is neither.
        if (is_line(x, y) && is_line(x + 1, y) && is_line(x - 1, y)) lines.add(floor, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
        else if (!is_line(x, y) && !is_line(x + 2, y) && !is_line(x - 2, y)) lumps.add(floor, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
    }
    check(lines.count > 500 && lines.mean() < 0.55 * lumps.mean(), "where the rock is drawn dark there are joints: " + std::to_string(lines.mean() / lumps.mean()));
}

// The caves: red clay without a joint, in which low stones lie as they are drawn
void test_clay() {
    const TilePictures sheet = draw_sheet([](int, int y) { return y % kPattern < kTile ? 0x986860u : 0x583830u; });
    Room room(20, 20);
    room.lay(Map::kFloor, 1, 1, 18, 18, 44, 34);
    const Painted floor = paint(room.read(false, true, sheet));
    Light stones, clay;
    int higher = 0;
    for (int at = 0; at < square_of(16 * kTile); at++) {
        const int x = 2 * kTile + at % (16 * kTile), y = 2 * kTile + at / (16 * kTile);
        // What lies beside an edge of a stone is neither.
        if (y % kPattern < 2 || y % kPattern >= kTile - 2) continue;
        stones.add(floor, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f), clay.add(floor, static_cast<float>(x) + 0.5f, static_cast<float>(y + kTile) + 0.5f);
        const auto high = [&](int row) { return floor.skin.texel(x * 3 + 1, row * 3 + 1) >> 16 & 255; };
        higher += high(y) > high(y + kTile);
    }
    check(floor.plan.ground(80, 80) == Style::kClay && stones.mean() > 1.15 * clay.mean() && higher > stones.count * 9 / 10,
          "stones look out of the clay of a cave: " + std::to_string(stones.mean() / clay.mean()));
}

// Where a roof ends over nothing one sees it from afar, but no wall has such a row of stones beside it.
void test_verge() {
    constexpr int kEnd = 14;
    Room room(24, 24);
    room.lay(Map::kFloor, 1, 1, 22, 22, 135, 88);
    for (int row = 1; row < 23; row++) {
        for (int column = kEnd; column < 23; column++) {
            room.at(Map::kFloor, column, row) = 0;
            room.cells.grid.cell(column + kRim, row + kRim) = column == kEnd ? kCellRagged : uint16_t{0};
        }
    }
    for (int row = 1; row < 23; row++) {
        for (int column = 1; column < 23; column++) room.at(Map::kFloorLower, column, row) = tile(135 + column % 2, 88 + row % 2);
    }
    check(room.read(false, false).drops.empty(), "the floor below does not end where the upper one does");
    const Painted floor = paint(room.read());
    Light ends, walls, all;
    for (int y = 3 * kTile; y < 21 * kTile; y++) {
        for (int x = kTile; x < kEnd * kTile; x++) {
            Light& to = x >= kEnd * kTile - 2 ? ends : x < kTile + 2 ? walls : all;
            to.add(floor, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
        }
    }
    check(ends.mean() > 1.7 * all.mean(), "a row of light stones lies at the end of a roof: " + std::to_string(ends.mean() / all.mean()));
    check(walls.mean() < 1.2 * all.mean(), "but none beside a wall: " + std::to_string(walls.mean() / all.mean()));
}

// Blood is red on every stone, also on red ones, and has dried from its edges.
void test_blood() {
    const TilePictures sheet = draw_sheet([](int x, int y) {
        if (x / kTile >= 104 && x / kTile < 106 && y / kTile < 2) return 0x780000u;
        return x % kPattern == 0 || y % kPattern == 0 ? 0x501c1cu : 0x703434u;
    });
    Room room(18, 12);
    room.lay(Map::kFloor, 1, 1, 16, 10, 42, 4 + 6 * 11);
    room.lay(Map::kWater, 6, 4, 2, 2, 104, 0);
    const Painted floor = paint(room.read(false, true, sheet));
    constexpr int kFine = 3, kX = 7 * kTile, kY = 5 * kTile, kEdge = kX - kTile, kBeside = kX + 3 * kTile + 2;  // the middle of it, its edge, a stone
    const auto colour = [&](int x) { return &floor.picture.rgba[static_cast<size_t>(kY * floor.picture.width + x) * 4]; };
    const auto skin = [&](int x, int part) { return static_cast<int>(floor.skin.texel(x * kFine, kY * kFine) >> (8 * part) & 255); };
    const auto full = [&](int x) { return 1 - static_cast<double>(std::max(colour(x)[1], colour(x)[2])) / std::max<int>(colour(x)[0], 1); };
    check(full(kX) > 0.88 && full(kBeside) < 0.75 && colour(kX)[0] > 100, "blood is fuller than a red floor, and no darker than it is drawn");
    check(skin(kX, 1) < 122 && skin(kEdge, 1) < 122 && skin(kBeside, 1) > 122, "a little light of its own keeps it red");
    const auto gloss = [&](int x) { return (skin(x, 0) / 255.0 - 0.6) / 0.4; };  // as a ground keeps it in its byte
    check(gloss(kX) < 0.2 && gloss(kEdge) < 0.2, "it has dried and does not gleam: " + std::to_string(gloss(kX)) + " and " + std::to_string(gloss(kEdge)));
    // How far apart the heights are around a pixel
    const auto uneven = [&](int middle) {
        int least = 255, most = 0;
        for (int i = 0; i < 8 * 8; i++) {
            const int here = static_cast<int>(floor.skin.texel((middle - 4 + i % 8) * kFine + 1, (kY - 4 + i / 8) * kFine + 1) >> 16 & 255);
            least = std::min(least, here), most = std::max(most, here);
        }
        return most - least;
    };
    check(uneven(kX) < 8 && uneven(kBeside) > 30, "and lies flat over stones and joints: " + std::to_string(uneven(kX)) + " and " + std::to_string(uneven(kBeside)));
}

// Grey tiles stay grey. The sand between them is pale dust, because yellow lines in them look like veins.
void test_dust() {
    const TilePictures sheet = draw_sheet([](int x, int y) { return x % kPattern == 0 || y % kPattern == 0 ? 0x44444au : 0x585860u; });
    Room room(42, 42);
    room.lay(Map::kFloor, 1, 1, 40, 40, 46, 4 + 6 * 6);
    const Painted floor = paint(room.read(false, true, sheet));
    int all = 0, sandy = 0, yellow = 0;
    for (int at = 0; at < floor.picture.width * floor.picture.height; at++) {
        const uint8_t* const pixel = &floor.picture.rgba[static_cast<size_t>(at) * 4];
        const int column = at % floor.picture.width / kTile, row = at / floor.picture.width / kTile;
        if (floor.plan.ground(column, row) != Style::kTiles) continue;
        all++, sandy += pixel[0] > pixel[2] + 8, yellow += pixel[0] - pixel[2] > pixel[0] / 4;
    }
    check(all > 60000 && sandy > all / 400, "there is some sand between the tiles: " + std::to_string(sandy) + " of " + std::to_string(all));
    check(yellow < all / 1000, "and it is pale: " + std::to_string(yellow));
}

}  // namespace

int main() {
    test_styles();
    test_hues();
    test_paving();
    test_one_piece();
    test_borders();
    test_sunken();
    test_painting();
    test_puddles();
    test_plates();
    test_next_room();
    test_next_sand();
    test_sand();
    test_pieces();
    test_slates();
    test_frames();
    test_lumps();
    test_clay();
    test_verge();
    test_blood();
    test_dust();
    return result();
}
