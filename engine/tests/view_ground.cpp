// What one walks on: which tiles are ground (view/ground_reader.h), how stones lie there (view/ground_slabs.h), what they look like
// (view/ground_styles.h, view/ground_painter.h), what lies about on them (view/ground_litter.h), and what rises from it (view/ground_form.h,
// view/relief_builder.h). Without a window.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/ground_cloth.h"
#include "view/ground_painter.h"
#include "view/ground_pieces.h"
#include "view/ground_reader.h"
#include "view/paint_box.h"
#include "view/plants.h"
#include "view/relief_builder.h"
#include "view/room_cells.h"
#include "view/tones.h"

using namespace beyond;

namespace {

using Style = GroundStyle;
using Map = RoomTiles::Map;
constexpr int square_of(int side) { return side * side; }
constexpr int kPattern = 2 * kTile;  // so many pixels wide and tall is that of a floor
constexpr uint32_t tile(int column, int row) { return static_cast<uint32_t>(row * Sheet::kColumns + column); }

// Where the paving of the village begins in the sheet, four tiles wide and tall
constexpr int kMintLeft = 30, kMintTop = 80;

// And the floor of the sewers, which is one piece
constexpr int kClayLeft = 42, kClayTop = 28;

// A sheet on which every floor has brown stones of 16 x 16 pixels with a dark joint on two of their sides, but that of the village mint green ones, and
// that of the sewers no joint at all
const TilePictures& pictures() {
    static const TilePictures all = [] {
        constexpr int kWidth = Sheet::kColumns * kTile, kHeight = Sheet::kRows * kTile;
        Pixels sheet{kWidth, kHeight, std::vector<uint8_t>(static_cast<size_t>(kWidth * kHeight * 4), 255)};
        for (int at = 0; at < kWidth * kHeight; at++) {
            const int x = at % kWidth % 16, y = at / kWidth % 16;
            const int column = at % kWidth / kTile, row = at / kWidth / kTile;
            const bool is_mint = column >= kMintLeft && column < kMintLeft + 4 && row >= kMintTop && row < kMintTop + 4;
            const bool is_joint = (x == 0 || y == 0) && !(column >= kClayLeft && column < kClayLeft + 8 && row >= kClayTop && row < kClayTop + 2);
            constexpr uint8_t kBrown[3] = {120, 90, 60}, kMint[3] = {140, 204, 156};
            for (int part = 0; part < 3; part++) sheet.rgba[static_cast<size_t>(at * 4 + part)] = is_joint ? uint8_t{30} : is_mint ? kMint[part] : kBrown[part];
        }
        TilePictures read;
        read.read(sheet, Sheet::kColumns);
        return read;
    }();
    return all;
}

// A room with a wall of one tile all around, and a door in the west and in the east
struct Room {
    int columns, rows;
    std::vector<uint32_t> maps[RoomTiles::kMaps];
    RoomCells cells;

    Room(int wide, int tall) : columns(wide), rows(tall) {
        for (std::vector<uint32_t>& map : maps) map.assign(static_cast<size_t>(columns * rows), 0);
        cells.grid.width = columns + 2 * kRim;
        cells.grid.height = rows + 2 * kRim;
        cells.grid.cells.assign(static_cast<size_t>(cells.grid.width * cells.grid.height), kCellWall | kCellCover);
        for (int row = 1; row + 1 < rows; row++) {
            for (int column = 1; column + 1 < columns; column++) cells.grid.cell(column + kRim, row + kRim) = kCellCover | kCellInner;
        }
        for (const int column : {0, columns - 1}) {
            for (int i = 0; i < 4; i++) cells.grid.cell(column + kRim, rows / 2 - 2 + i + kRim) = kCellCover | kCellInner;
        }
    }
    uint32_t& at(Map map, int column, int row) { return maps[map][static_cast<size_t>(row * columns + column)]; }
    // Lays a pattern of the sheet all over a rectangle.
    void lay(Map map, int left, int top, int wide, int tall, int column, int row, int across = 2, int down = 2) {
        for (int i = 0; i < wide * tall; i++) at(map, left + i % wide, top + i / wide) = tile(column + (left + i % wide) % across, row + (top + i / wide) % down);
    }
    RoomTiles tiles(bool outdoors = false) const {
        RoomTiles tiles;
        for (int map = 0; map < RoomTiles::kMaps; map++) tiles.maps[map] = {maps[map].data(), columns, rows};
        tiles.columns = columns;
        tiles.rows = rows;
        tiles.is_outdoors = outdoors;
        return tiles;
    }
    GroundPlan read(bool outdoors = false, bool upper = true) const { return read_ground(Sheet(), pictures(), tiles(outdoors), cells, upper, 7); }
};

struct Painted {
    GroundPlan plan;
    Pixels picture;
    GroundSkin skin;
};
Painted paint(const GroundPlan& plan, int fine = 3, bool is_lit = false) {
    static const Grit grit;
    GroundPainter painter(plan, grit, fine, is_lit);
    while (painter.step()) {}
    return {painter.ground(), painter.take_picture(), painter.take_skin()};
}

void test_tiles() {
    const auto is = [](int column, int row, Style::Kind kind) { return ground_tile(tile(column, row)).ground == kind; };
    check(is(42, 4, Style::kCastle) && is(48, 4, Style::kRose), "the first area has slabs above and others below");
    check(is(43, 5, Style::kCastle) && ground_tile(tile(43, 5)).pattern == 3, "with their place in the pattern");
    check(is(42, 4 + 6 * 6, Style::kDunes) && is(48, 4 + 6 * 10, Style::kVeined), "and so has every other one");
    check(is(42, 6, static_cast<Style::Kind>(Style::kKerbs)) && is(111, 6 + 6 * 3, static_cast<Style::Kind>(Style::kCloths + 3)) && is(110, 8 + 6 * 9, static_cast<Style::Kind>(Style::kHems + 9)),
          "inlays, carpets and hems belong to their area");
    check(is(30, 80, Style::kPavement) && is(37, 78, Style::kTrodden) && is(22, 1, Style::kSpikes) && is(135, 88, Style::kScales), "and what lies elsewhere on the sheet is known, too");
    check(ground_tile(tile(42, 4) | kTileMirrored).ground == Style::kNothing && is(3, 78, Style::kNothing), "but no roof, nor anything that is turned around");
    check(is_part_of_ground(tile(32, 80)) && is_part_of_ground(tile(34, 81)) && !is_part_of_ground(tile(35, 81)) && !is_part_of_ground(0), "stones that lie alone are known");
    check(is_part_of_ground(tile(42, 82)) && is_part_of_ground(tile(45, 85)) && !is_part_of_ground(tile(104, 0)), "and the bones in the desert, which are no wall");
}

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
            const Painted painted = paint(room.read());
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
    const auto is_light = [](const GroundTexel& texel, Style::Kind floor) {
        const auto bright = [](const auto& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; };
        return bright(texel) > 0.80f * bright(style_of(floor).tint.colour);
    };
    for (const bool lower : {false, true}) {
        const GroundTexel red = shade_kerb(GroundPlace(), 1, lower, kPiece), green = shade_kerb(GroundPlace(), 2, lower, kPiece);
        check(red.red > 1.6f * red.green && red.green > red.blue && is_light(red, Style::kCellar), "the border of the basement is red brown and about as light as the floor");
        check(green.green > 1.8f * std::max(green.red, green.blue) && is_light(green, Style::kPrison), "that of the prison is green and about as light as the floor");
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

void test_reading() {
    Room room(16, 12);
    room.lay(Map::kFloor, 1, 1, 14, 10, 42, 4);
    room.lay(Map::kWater, 5, 4, 6, 4, 52, 2);
    room.at(Map::kWalls, 12, 3) = tile(110, 80);
    GroundPlan plan = room.read();
    check(plan.ground(20, 20) == Style::kCastle && plan.ground(6 * kTile, 6 * kTile) == Style::kPlates && plan.ground(2, 2) == Style::kNothing, "what lies on top counts, and a wall is no ground");
    const auto is_bare = [&](int column, int row) { return plan.bare[static_cast<size_t>(row * plan.columns + column)] != 0; };
    check(is_bare(3, 3) && !is_bare(12, 3) && !is_bare(0, 0), "a tile with something on it is not bare");
    room.cells.props.resize(static_cast<size_t>(3 * 16 * 12));
    room.cells.props[static_cast<size_t>((RoomTiles::plane_of(Map::kWalls) * 12 + 3) * 16 + 12)].prop.shape = Prop::kStand;
    check(room.read().bare[3 * 16 + 12], "but one with a body on it is");
    const auto count = [&](uint8_t kind) { return std::count_if(plan.stones.begin(), plan.stones.end(), [&](const GroundPlan::Stone& stone) { return stone.ground == kind; }); };
    check(count(Style::kPlates) >= 6 && count(Style::kPlates) <= 12 && count(Style::kCastle) > 20, "every stone of the drawing is found once");
    check(Room(16, 12).read().empty(), "a room without any ground has none");

    Room village(16, 12);
    village.lay(Map::kFloor, 1, 1, 14, 10, 44, 4 + 6 * 5);
    village.lay(Map::kDecor, 6, 4, 2, 2, 33, 80);
    check(village.read(true).ground(40, 40) == Style::kGarden && village.read().ground(40, 40) == Style::kClay, "under the sky a floor of clay is a garden");
    plan = village.read(true);
    check(plan.stones.size() == 1 && plan.stones[0].ground == Style::kSteps && std::fabs(plan.stones[0].x - 56) < 1 && std::fabs(plan.stones[0].y - 40) < 1 && plan.bare[4 * 16 + 6],
          "with one stone that lies alone there, and nothing else on it");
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

// The one through the mines, which lies over rock
void test_path() {
    Room room(24, 12);
    room.lay(Map::kFloor, 0, 0, 24, 12, 44, 58);
    room.lay(Map::kWater, 9, 0, 6, 12, 37, 78, 1, 1);
    room.at(Map::kWater, 12, 6) = tile(35, 76);
    const GroundPlan plan = room.read();
    bool is_there = true;
    for (int y = 0; y < plan.height(); y++) {
        for (int x = 9 * kTile; x < 15 * kTile; x++) is_there = is_there && plan.ground(x, y) == Style::kTrodden;
    }
    check(is_there && plan.ground(8 * kTile, 40) == Style::kRock, "a path goes on below the stones on it");
    const std::vector<Slab> slabs = lay_slabs(plan);
    check(std::count_if(slabs.begin(), slabs.end(), [](const Slab& slab) { return slab.count > 0; }) > 20 &&
              std::all_of(slabs.begin(), slabs.end(), [](const Slab& slab) { return slab.count == 0 || slab.right < 11 * kTile || slab.left > 13 * kTile; }),
          "and nothing of the rock below it shows");
}

void test_painting() {
    // Every kind that has a pattern of its own, all over a room
    const std::pair<int, int> patterns[] = {{42, 4}, {46, 4}, {42, 10}, {42, 16}, {46, 16}, {42, 22}, {42, 28}, {46, 28}, {42, 34}, {44, 34}, {42, 40}, {46, 40}, {42, 46}, {42, 52},
                                            {44, 52}, {42, 58}, {44, 58}, {42, 64}, {46, 64}, {42, 70}, {46, 70}, {52, 2}, {30, 80}, {135, 88}, {20, 0}};
    bool all_there = true, all_same = true, all_low = true, all_even = true;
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
        }
        all_even = all_even && std::fabs(sum - light_sum) < 0.03 * sum && dazzling < count / 50;
        check(light.skin.width == plan.width() * 2 && one.skin.width == plan.width() * 3, "a skin has so many texels for each pixel");
    }
    check(all_there, "every pixel of the ground is painted, and no other one");
    check(all_same, "always in the same way");
    check(all_low, "nothing lies so high or so deep that a foot would hang in the air");
    check(all_even, "and the lighter qualities have the same colours");
}

// Floors go on below walls, and a whole one lies below the upper floor. Nobody sees them there, so they need no paint.
void test_hidden() {
    constexpr int kSide = 34, kHall = 14;  // a hall in one corner, and wall everywhere else
    Room room(kSide, kSide);
    room.lay(Map::kFloor, 0, 0, kSide, kSide, 42, 4);
    room.lay(Map::kFloorLower, 0, 0, kSide, kSide, 46, 4);
    for (uint16_t& cell : room.cells.grid.cells) cell = kCellWall | kCellCover;
    for (int at = 0; at < square_of(kHall); at++) room.cells.grid.cell(at % kHall + 1 + kRim, at / kHall + 1 + kRim) = kCellCover | kCellInner;
    const auto is_painted = [](const Painted& floor, int column, int row) {
        int count = 0;
        for (int at = 0; at < square_of(kTile); at++) count += floor.picture.rgba[static_cast<size_t>(((row * kTile + at / kTile) * floor.picture.width + column * kTile + at % kTile) * 4 + 3)] == 1;
        return count == square_of(kTile);
    };
    const Painted upper = paint(room.read());
    check(is_painted(upper, 1, 1) && is_painted(upper, kHall, kHall) && is_painted(upper, kHall + 3, 5), "a floor is painted as far as one sees it, and a little below the walls");
    check(!is_painted(upper, kHall + 6, 5) && !is_painted(upper, 5, kSide - 1), "but not where nobody ever sees it");
    check(room.read(false, false).empty(), "a lower floor that is covered everywhere is none");
    check(!room.read(true, false).empty() && is_painted(paint(room.read(true)), 5, kSide - 1), "under the sky everything is painted");

    // The upper floor breaks away in one place. Below its edge one sees some tiles of the lower one that lie behind it.
    for (const int column : {5, 6}) room.cells.grid.cell(column + kRim, 6 + kRim) = kCellInner;
    const Painted lower = paint(room.read(false, false));
    check(is_painted(lower, 5, 6) && is_painted(lower, 6, 9) && !is_painted(lower, 5, 14) && !is_painted(lower, 14, 6), "through a hole one sees the lower floor, and it is painted around there");
    // What is painted looks as if everything were.
    const Painted whole = paint(room.read(true, false));
    bool all_same = true;
    for (int at = 0; at < square_of(3 * kTile * 3); at++) {
        const size_t texel = static_cast<size_t>(((5 * kTile * 3 + at / (3 * kTile * 3)) * whole.skin.width + 4 * kTile * 3 + at % (3 * kTile * 3)) * 4 + 2);
        all_same = all_same && lower.skin.rgba[texel] == whole.skin.rgba[texel];
    }
    check(all_same, "with the same stones as if all of it were");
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

// A floor from which a tile is missing, because it broke away or a hole is there, is the same floor everywhere else.
void test_missing_tile() {
    bool all_stay = true;
    for (const auto& [column, row] : {std::pair(42, 4), {42, 10}, {42, 16}, {42, 22}, {42, 28}, {42, 34}, {42, 46}, {42, 64}, {135, 88}}) {
        Room room(20, 16);
        room.lay(Map::kFloor, 1, 1, 18, 14, column, row);
        const std::vector<Slab> whole = lay_slabs(room.read());
        room.at(Map::kFloor, 9, 8) = 0;
        const std::vector<Slab> less = lay_slabs(room.read());
        for (const Slab& slab : whole) {
            if (std::hypot(slab.x - 76, slab.y - 68) < 44) continue;
            const auto same = [&](const Slab& other) { return other.x == slab.x && other.y == slab.y && other.wide == slab.wide && other.lift == slab.lift && other.colour.red == slab.colour.red; };
            all_stay = all_stay && std::any_of(less.begin(), less.end(), same);
        }
    }
    check(all_stay, "stones far from a missing tile stay as they lie");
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

// Blood and bones lie on the floor, and as often as not they are the mirrored picture of others.
void test_remains() {
    Room room(12, 10);
    room.lay(Map::kFloor, 1, 1, 10, 8, 42, 4 + 6 * 11);
    const GroundPlan bare = room.read();
    room.at(Map::kWater, 4, 4) = tile(104, 0);
    room.at(Map::kWater, 7, 4) = tile(104, 0) | kTileMirrored;
    const GroundPlan plan = room.read();
    const auto shade = [&](int column, int x) { return static_cast<int>(plan.lies_at(column * kTile + x, 4 * kTile + 3) & 255); };
    check(shade(4, 0) == 30 && shade(4, 7) == 120 && shade(7, 0) == 120 && shade(7, 7) == 30 && shade(5, 3) == 0, "what lies on a floor lies there as it is drawn, or mirrored");
    check(plan.grounds == bare.grounds && plan.stones.size() == bare.stones.size(), "and the floor goes on below it");
}

// What lies about lies on its own ground, along the walls, and stays flat.
void test_litter() {
    static const Grit grit;
    Room room(30, 24);
    room.lay(Map::kFloor, 1, 1, 28, 22, 42, 4 + 6 * 2);
    for (int i = 0; i < 6 * 6; i++) room.at(Map::kFloor, 12 + i % 6, 9 + i / 6) = tile(111, 6 + 6 * 2);
    const GroundPlan plan = room.read();
    const GroundUse use(plan);
    const std::vector<GroundPiece> pieces = scatter(plan, use);
    bool all_there = true, all_aside = true, all_low = true;
    for (const GroundPiece& piece : pieces) {
        for (const float end : {-1.0f, 0.0f, 1.0f}) {
            const float x = piece.x + end * piece.half * piece.across, y = piece.y + end * piece.half * piece.down;
            all_there = all_there && plan.ground(static_cast<int>(x), static_cast<int>(y)) == Style::kPrison;
        }
        const float beside = std::min({piece.x, piece.y, static_cast<float>(plan.width()) - piece.x, static_cast<float>(plan.height()) - piece.y}) - kTile;
        all_aside = all_aside && beside < 30 && use.walked()[static_cast<size_t>(static_cast<int>(piece.y) / GroundUse::kStep * use.across() + static_cast<int>(piece.x) / GroundUse::kStep)] < 0.95f;
        GroundPlace here;
        GroundTexel texel;
        const GroundTouch middle = touch(piece, piece.x - piece.bend * piece.down, piece.y + piece.bend * piece.across);
        lay_piece(piece, middle, here, texel);
        all_low = all_low && middle.in > 0.9f && texel.high > 0 && texel.high < 0.6f && touch(piece, piece.left - 1, piece.top - 1).in < 0;
    }
    check(pieces.size() > 8 && pieces.size() < 600, "straw has gathered in a cell");
    check(all_there, "no straw lies over a carpet or a wall");
    check(all_aside, "nor in the middle of the room");
    check(all_low, "and all of it is flat");

    Room ruins(40, 30);
    ruins.lay(Map::kFloor, 1, 1, 38, 28, 42, 4 + 6 * 7);
    const GroundPlan old = ruins.read();
    int roots = 0, astray = 0;
    for (const GroundPiece& piece : scatter(old, GroundUse(old))) {
        if (piece.what != Style::kRoot) continue;
        roots++;
        for (const float along : {-0.6f, 0.0f, 0.6f, 1.0f}) {
            astray += old.ground(static_cast<int>(piece.x + along * piece.half * piece.across), static_cast<int>(piece.y + along * piece.half * piece.down)) == Style::kNothing;
        }
    }
    check(roots > 4 && astray == 0, "roots grow over the floor of the ruins, and nowhere else");
}

void test_form() {
    Room room(20, 16);
    room.lay(Map::kFloor, 1, 1, 18, 14, 42, 4 + 6 * 6);
    for (int i = 0; i < 4 * 4; i++) room.at(Map::kFloor, 8 + i % 4, 6 + i / 4) = tile(111, 6 + 6 * 6);
    for (int row = 6; row < 10; row++) room.at(Map::kFloor, 0, row) = room.at(Map::kFloor, 19, row) = tile(42, 4 + 6 * 6);
    room.at(Map::kWater, 9, 7) = tile(104, 0);
    const GroundPlan plan = room.read();
    check(plan.sort(9 * kTile + 4, 7 * kTile + 4) == Style::kCloth && plan.lies_at(9 * kTile + 4, 7 * kTile + 4) && !plan.lies_at(7 * kTile, 7 * kTile + 4), "blood lies on a carpet, which goes on below it");
    const GroundForm form = find_form(plan, GroundUse(plan));
    check(std::fabs(form.height_at(10 * kTile, 8 * kTile) - GroundForm::kCloth) < 0.01f && form.is_cloth(8, 6) && !form.is_cloth(7, 6), "a carpet has its thickness");
    const auto [least, most] = std::minmax_element(form.heights.begin(), form.heights.end());
    check(*least >= 0 && *most > 1.5f && *most < 16, "sand lies in heaps");
    bool all_open = true;
    for (int row = 6; row <= 10; row++) all_open = all_open && form.height(0, row) == 0 && form.height(20, row) == 0;
    check(all_open, "but not in the ways through doors");
}

// The model of a room whose walls are solid
Relief build(Room& room) {
    for (uint16_t& cell : room.cells.grid.cells) {
        if (cell & kCellWall) cell |= kCellRoof | kCellAbove;
    }
    const GroundPlan plan = room.read();
    ReliefBuilder builder(room.cells.grid, {}, false);
    builder.set_ground(true, plan.most, find_form(plan, GroundUse(plan)), true);
    while (builder.step()) {}
    return builder.take();
}

void test_heaps() {
    Room room(20, 16);
    room.lay(Map::kFloor, 1, 1, 18, 14, 42, 4 + 6 * 6);
    const Relief relief = build(room);
    // Of the floor, which lies between the walls
    std::vector<const Corner*> quads;
    for (size_t at = 0; at < relief.corners.size(); at += 4) {
        const Corner* const quad = &relief.corners[at];
        const float across = (quad[0].x + quad[1].x) / 2 - relief.x, down = (quad[1].y + quad[2].y) / 2 - relief.y;
        const bool is_floor = std::min(across, down) > (kRim + 1) * kTile && across < (kRim + 19) * kTile && down < (kRim + 15) * kTile && quad[1].z >= 0;
        if (is_floor && quad[0].x > quad[1].x && quad[2].y > quad[1].y && quad[1].x == quad[2].x) quads.push_back(quad);
    }
    int small = 0, apart = 0;
    for (const Corner* const quad : quads) {
        small += quad[0].x - quad[1].x < kTile / 2;
        for (int side = 0; side < 4; side++) {
            const Corner &from = quad[side], &to = quad[(side + 1) % 4];
            const float long_x = to.x - from.x, long_y = to.y - from.y, all = long_x * long_x + long_y * long_y;
            for (const Corner* const other : quads) {
                for (int i = 0; i < 4; i++) {
                    const float x = other[i].x - from.x, y = other[i].y - from.y, part = (x * long_x + y * long_y) / all;
                    if (x * long_y != y * long_x || part < 0 || part > 1) continue;
                    apart += std::fabs(from.z + (to.z - from.z) * part - other[i].z) > 0.01f;
                }
            }
        }
    }
    check(small > 100, "heaps at walls are laid in small pieces");
    check_same(apart, 0, "places where sand gapes");
}

void test_spikes() {
    Room room(14, 12);
    room.lay(Map::kFloor, 1, 1, 12, 10, 42, 70);
    room.lay(Map::kWater, 5, 4, 4, 2, 20, 0, 1);
    const Relief relief = build(room);
    const GroundForm& form = relief.forms[1];
    const Pixels painted = paint(room.read()).picture;
    int blades = 0;
    bool all_own = true, all_steel = true, all_upright = true, in_order = true;
    float last = 0;
    for (size_t at = 0; at < relief.corners.size(); at += 4) {
        const Corner* const quad = &relief.corners[at];
        if (static_cast<int>(quad[0].v / Relief::kMatter) != Matter::kBlade) continue;
        blades++;
        const float x = quad[0].u, y = std::fmod(quad[0].v, Relief::kMatter), foot = quad[2].y;
        const int column = static_cast<int>(std::floor(x / kTile)) - kRim, row = static_cast<int>(std::floor(y / kTile)) - kRim;
        all_own = all_own && form.has_spikes(column, row) && x == std::floor(x) + 0.5f && y == std::floor(y) + 0.5f;
        all_upright = all_upright && quad[0].y == foot && quad[0].z == GroundForm::kBladeQuad && quad[2].z == 0 && quad[0].x - x == x - quad[1].x && quad[3].x == quad[0].x;
        // The blade is high and wide enough to hide that pixel.
        all_upright = all_upright && foot > y + 0.5f && foot - y < 2.5f;
        in_order = in_order && foot > last - kTile / 2;  // those on one row of tiles stand beside each other
        last = foot;
        const uint8_t* const pixel = &painted.rgba[(static_cast<size_t>(y - kRim * kTile) * static_cast<size_t>(painted.width) + static_cast<size_t>(x - kRim * kTile)) * 4];
        all_steel = all_steel && pixel[0] > 220 && pixel[1] > 220 && pixel[2] > 220;
    }
    check_same(blades, 2 * 8, "blades on eight tiles");
    check(all_own, "each reads one pixel of its own tile");
    check(all_steel, "which is painted as bright steel");
    check(all_upright, "they stand upright and turn their broad side to us, before that pixel");
    check(in_order, "and those further back come first");
}

void test_lava() {
    Room room(24, 14);
    for (uint16_t& cell : room.cells.grid.cells) cell &= static_cast<uint16_t>(~kCellCover);  // there is no upper floor
    room.lay(Map::kFloorLower, 1, 1, 22, 12, 44, 4 + 6 * 9);
    room.lay(Map::kFloorLower, 10, 5, 4, 4, 0, 0, 1, 1);
    const GroundPlan cold = room.read(false, false);
    room.lay(Map::kLava, 10, 5, 4, 4, 9, 60);
    const GroundPlan hot = room.read(false, false);
    const auto glowing = [](const GroundPlan& plan, float reach) {
        const GroundSkin skin = paint(plan).skin;
        int count = 0;
        for (int at = 0; at < skin.width * skin.height; at++) {
            const float x = static_cast<float>(at % skin.width) / 3, y = static_cast<float>(at / skin.width) / 3;
            const float far = std::hypot(std::max({10 * kTile - x, x - 14 * kTile, 0.0f}), std::max({5 * kTile - y, y - 9 * kTile, 0.0f}));
            count += far <= reach && skin.rgba[static_cast<size_t>(at) * 4 + 1] < 118;
        }
        return count;
    };
    check(cold.fire.empty() && glowing(cold, 1000) == 0, "rock does not glow by itself");
    check(glowing(hot, 26) > 100 && glowing(hot, 26) == glowing(hot, 1000), "but beside lava its joints do, and only there");
    Room dunes(12, 10);
    dunes.lay(Map::kFloor, 1, 1, 10, 8, 42, 4 + 6 * 6);
    check(dunes.read().keeps == 1 && hot.keeps == 0, "feet sink into sand and not into rock");
    dunes.lay(Map::kWater, 4, 3, 4, 4, 111, 6, 1, 1);
    const Painted carpet = paint(dunes.read());
    const auto loose = [&](int column, int row) { return (0.6f - static_cast<float>(carpet.skin.rgba[static_cast<size_t>(((row * kTile + 4) * 3 * carpet.skin.width + (column * kTile + 4) * 3) * 4)]) / 255) / 0.14f; };
    check(loose(2, 2) > 0.95f && loose(6, 5) > 0.25f && loose(6, 5) < 0.5f, "and less deep into a carpet that lies on it");
}

void test_rails() {
    Room mine(40, 24);
    mine.lay(Map::kFloor, 1, 1, 38, 22, 42, 4 + 6 * 9);
    const auto walked = [&](float x, float y) {
        const GroundUse use(mine.read());
        return use.walked()[static_cast<size_t>(static_cast<int>(y) / GroundUse::kStep * use.across() + static_cast<int>(x) / GroundUse::kStep)];
    };
    const float before = walked(7 * kTile, 5 * kTile);
    mine.lay(Map::kWater, 6, 3, 2, 18, 122, 76);
    check(before < 0.2f && walked(7 * kTile, 5 * kTile) > 0.8f && walked(20 * kTile, 5 * kTile) < 0.2f, "between rails the ground is trodden");
}

// As short as the way from pixel to pixel is, whatever lies in between, and no further than one wants to know
void test_distances() {
    constexpr int kWide = 34, kTall = 22;
    constexpr float kMost = 7;
    std::vector<uint8_t> inside(static_cast<size_t>(kWide * kTall));
    for (int at = 0; at < kWide * kTall; at++) inside[static_cast<size_t>(at)] = (std::hypot(at % kWide - 9, at / kWide - 8) < 6 || (at % kWide > 24 && at / kWide > 15)) && at % 41 != 0;
    EdgeField field(inside, kWide, kTall, kMost);
    while (field.step(40)) {}
    const std::vector<float> found = field.take();
    bool all_right = true;
    for (int at = 0; at < kWide * kTall; at++) {
        const bool own = inside[static_cast<size_t>(at)];
        float least = kMost;
        for (int other = 0; other < kWide * kTall; other++) {
            const float across = static_cast<float>(std::abs(at % kWide - other % kWide)), down = static_cast<float>(std::abs(at / kWide - other / kWide));
            if (inside[static_cast<size_t>(other)] != own) least = std::min(least, std::max(across, down) + 0.4142f * std::min(across, down));
        }
        all_right = all_right && std::fabs(found[static_cast<size_t>(at)] - (own ? least - 0.5f : 0.5f - least)) < 0.01f;
    }
    check(all_right, "every pixel knows how far it is to an edge");
}

// A room that is only near is read and painted in short steps, and they are few where there is little to paint.
void test_steps() {
    // Between two of them the game goes on, and may lay its maps somewhere else.
    Room large(60, 50);
    large.lay(Map::kFloor, 1, 1, 58, 48, 42, 4);
    large.lay(Map::kWater, 9, 9, 12, 2, 104, 0, 12, 2);
    const Sheet sheet;
    GroundReader reader(sheet, pictures(), large.cells, true, 7);
    int parts = 0;
    for (bool goes_on = true; goes_on; parts++) {
        const Room now = large;
        goes_on = reader.step(now.tiles());
    }
    const GroundPlan read = reader.take(), at_once = large.read();
    check(parts > 12 && !read.empty() && read.grounds == at_once.grounds && read.drawn == at_once.drawn && read.upon == at_once.upon && read.stones.size() == at_once.stones.size() && read.walls == at_once.walls,
          "a floor that is read in " + std::to_string(parts) + " steps is the same as one that is read at once");

    static const Grit grit;
    const auto count = [](const Room& room) {
        GroundPainter painter(room.read(), grit, 3, false);
        int steps = 0;
        while (painter.step()) steps++;
        return steps;
    };
    Room hall(40, 30), bridge(40, 30);
    hall.lay(Map::kFloor, 1, 1, 38, 28, 42, 4);
    bridge.lay(Map::kFloor, 1, 14, 38, 2, 42, 4);
    const int all = count(hall), few = count(bridge);
    check(all > 40 && few < all / 2, "a large floor is painted in many steps, a bridge in few: " + std::to_string(all) + " and " + std::to_string(few));

    // The graphics processor gets every strip as soon as it is done. What somebody sees comes first, whenever he comes and wherever he goes.
    for (const bool is_lit : {false, true}) {
        const int fine = is_lit ? 2 : 3, width = hall.columns * kTile, height = hall.rows * kTile;
        const Painted whole = paint(hall.read(), fine, is_lit);
        using Lines = GroundPainter::Lines;
        for (const int comes : {-1, 0, 30}) {  // so many lines are finished when he does, or never
            constexpr int kPortion = 6000;  // texels
            constexpr Lines kSeen = {90, 141}, kThen = {70, 121};
            GroundPainter painter(hall.read(), grit, fine, is_lit);
            Lines seen = comes == 0 ? kSeen : Lines();
            std::vector<int> times(static_cast<size_t>(height));  // how often each line has come
            bool all_same = true, is_told = true, is_first = true, is_counted = true;
            int longest = 0;
            const auto go_on = [&] {
                painter.begin_with(seen.top, seen.bottom);
                return painter.step(kPortion);
            };
            for (bool paints = false; const int took = go_on(); paints = painter.paints()) {
                is_counted = is_counted && (paints ? took > 1 && took < 2 * kPortion : took == 1);
                const GroundPainter::Lines fresh = painter.fresh();
                longest = std::max(longest, fresh.bottom - fresh.top);
                for (int line = fresh.top; line < fresh.bottom; line++) {
                    // Whatever is in hand is done to its end.
                    if (seen.any() && !painter.finished(seen.top, seen.bottom).any()) is_first = is_first && line >= seen.top && line < kSeen.bottom;
                    times[static_cast<size_t>(line)]++;
                    for (int x = 0; x < width * fine; x++) all_same = all_same && painter.skin().texel(x, line * fine) == whole.skin.texel(x, line * fine);
                    all_same = all_same && std::equal(&painter.picture().rgba[static_cast<size_t>(line * width * 4)], &painter.picture().rgba[static_cast<size_t>(line * width * 4)] + width * 4, &whole.picture.rgba[static_cast<size_t>(line * width * 4)]);
                }
                for (int line = 0; line < height; line += 13) {
                    const Lines around = painter.finished(line, line + 1);
                    const auto is_done = [&](int at) { return at >= 0 && at < height && times[static_cast<size_t>(at)] > 0; };
                    is_told = is_told && around.any() == is_done(line);
                    if (around.any()) is_told = is_told && around.top <= line && around.bottom > line && is_done(around.top) && is_done(around.bottom - 1) && !is_done(around.top - 1) && !is_done(around.bottom);
                }
                if (comes > 0 && !seen.any() && fresh.bottom >= comes) seen = kSeen;
                else if (seen.top == kSeen.top && fresh.bottom > kSeen.top + 8) seen = kThen;
            }
            const Pixels picture = painter.take_picture();
            const GroundSkin skin = painter.take_skin();
            check(std::count(times.begin(), times.end(), 1) == height && longest < height / 4, "every line comes once, and in strips");
            check(all_same && picture.rgba == whole.picture.rgba && skin.rgba == whole.skin.rgba && skin.small == whole.skin.small, "it stays as it is, and is the same whichever part comes first");
            check(is_told && is_first && seen.top == (comes < 0 ? 0 : kThen.top), "one can ask what is finished, and what is seen is finished first");
            check(is_counted && painter.paints(), "a step says how much it was, and whatever comes before the painting counts as one");
        }
    }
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

}  // namespace

int main() {
    test_tiles();
    test_styles();
    test_hues();
    test_paving();
    test_one_piece();
    test_borders();
    test_reading();
    test_path();
    test_sunken();
    test_painting();
    test_hidden();
    test_puddles();
    test_missing_tile();
    test_plates();
    test_sand();
    test_remains();
    test_litter();
    test_form();
    test_heaps();
    test_spikes();
    test_pieces();
    test_lava();
    test_rails();
    test_distances();
    test_steps();
    return result();
}
