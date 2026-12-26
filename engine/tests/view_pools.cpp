// Liquid that lies free on a floor (view/free_pools.h): which does, that it is where the game has it, and that its edge is that of the floor.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "ground_room.h"
#include "system_checks.h"
#include "view/free_pools.h"

using namespace beyond;

namespace {

// Of the sheet: the first tiles of water and blood, all of the colour, and one of the film around that
constexpr int kBlue = 86, kRed = 98, kFull = 0, kFilm = 2;

// --- Which it is -----------------------------------------------------------------------------------------------------

int count(const std::vector<uint8_t>& kinds, FreePools::Kind kind) { return static_cast<int>(std::count(kinds.begin(), kinds.end(), kind)); }

// A pool of so many tiles in the middle, with a film around it or without one
void lay_pool(Room& room, Map map, int left, int top, int wide, int tall, bool has_film, int liquid = kBlue) {
    if (has_film) room.lay(map, left - 1, top - 1, wide + 2, tall + 2, liquid, kFilm, 1, 1);
    room.lay(map, left, top, wide, tall, liquid, kFull, 1, 1);
}

void test_kinds() {
    Room room(30, 20);
    lay_pool(room, Map::kWater, 4, 4, 4, 3, true);
    lay_pool(room, Map::kWater, 14, 4, 5, 4, false);
    lay_pool(room, Map::kWaterLower, 4, 12, 3, 3, true, kRed);
    std::vector<uint8_t> kinds = FreePools::kinds(room.tiles(), true);
    check(kinds[5 * 30 + 5] == FreePools::kFree && kinds[3 * 30 + 3] == FreePools::kFree, "what has a film around it lies free, and the film, too");
    check(kinds[5 * 30 + 15] == FreePools::kBuilt && count(kinds, FreePools::kBuilt) == 20, "without a film somebody has built it");
    check_same(count(kinds, FreePools::kFree), 6 * 5, "on the upper floor there is only that one");
    check_same(count(FreePools::kinds(room.tiles(), false), FreePools::kFree), 5 * 5, "and one of blood on the lower floor");

    room.at(Map::kWater, 13, 8) = tile(kBlue, kFilm);  // It touches a corner of the other one.
    kinds = FreePools::kinds(room.tiles(), true);
    check(count(kinds, FreePools::kBuilt) == 0, "a single film makes all of it free");

    RoomTiles tiles = room.tiles();
    tiles.has_bed = true;
    check(count(FreePools::kinds(tiles, true), FreePools::kNone) == 30 * 20, "a river has the same banks, but it lies on no floor");
    check(count(FreePools::kinds(tiles, false), FreePools::kFree) == 5 * 5, "blood has no bed");
}

void test_reading() {
    Room room(30, 20);
    room.lay(Map::kFloor, 0, 0, 30, 20, 52, 2);
    check(FreePools::read(Sheet(), pictures(), room.tiles(), true).width == 0, "a dry floor has none");
    lay_pool(room, Map::kWater, 14, 4, 5, 4, false);
    check(FreePools::read(Sheet(), pictures(), room.tiles(), true).width == 0, "nor has one with a basin");
    lay_pool(room, Map::kWater, 4, 2, 4, 3, true);
    const FreePools::Part part = FreePools::read(Sheet(), pictures(), room.tiles(), true);
    check(part.left == kTile && part.top == 0 && part.width == 10 * kTile && part.height == 8 * kTile, "it takes the free one with two tiles around it, but nothing beyond the room");
    bool is_known = true;
    int drawn = 0;
    for (size_t i = 0; i < part.floor.size(); i++) is_known = is_known && part.floor[i] != 0, drawn += part.drawn[i] != 0;
    check(is_known && part.floor[4 * 80 + 40] != part.drawn[4 * 80 + 40], "the floor goes on below it");
    check_same(drawn, 6 * 5 * square_of(kTile), "and the drawing of it is there");
    check(FreePools::read(Sheet(), pictures(), room.tiles(), false).width == 0, "on the lower floor there is none");
}

// --- How deep it is --------------------------------------------------------------------------------------------------

// A floor with stones of 16 x 16 pixels, some of them lighter than others, and dark joints between them, moved so far to the side. Around a pool of 9 x 6 tiles
// lies a film, five pixels wide.
constexpr int kColumns = 17, kRows = 14, kWidth = kColumns * kTile, kHeight = kRows * kTile, kLeft = 4 * kTile, kTop = 4 * kTile, kRight = 13 * kTile, kBottom = 10 * kTile, kBand = 5;

FreePools::Part lay(int moved, bool has_stones = true) {
    FreePools::Part part;
    part.width = kWidth;
    part.height = kHeight;
    part.seed = 7;
    for (int at = 0; at < kWidth * kHeight; at++) {
        const int x = at % kWidth, y = at / kWidth;
        const int beyond = std::max({kLeft - x, x - kRight + 1, kTop - y, y - kBottom + 1, 0});
        part.drawn.push_back(beyond == 0 ? 0xffd05030 : beyond <= kBand ? 0xccd05030 : 0);
        const int column = (x + moved) / kPattern, row = (y + moved) / kPattern;
        const bool is_joint = (x + moved) % kPattern == 0 || (y + moved) % kPattern == 0;
        const uint32_t light = !has_stones ? 120 : is_joint ? 30 : (column + row) % 3 == 0 ? 140 : 110;
        part.floor.push_back(0xff000000 | light << 16 | light << 8 | light);
    }
    for (int at = 0; at < kColumns * kRows; at++) {
        const int column = at % kColumns, row = at / kColumns;
        part.tiles.push_back(column >= 3 && column <= 13 && row >= 3 && row <= 10 ? FreePools::kFree : FreePools::kNone);
    }
    return part;
}

struct Found {
    Pixels map;
    int steps = 0;
    float deep(int x, int y) const { return FreePools::deep(map.rgba[static_cast<size_t>(y * map.width + x) * 4]); }
    bool is_free(int x, int y) const { return map.rgba[static_cast<size_t>(y * map.width + x) * 4 + 1] != 0; }
    bool is_wet(int x, int y) const { return x >= 0 && y >= 0 && x < map.width && y < map.height && is_free(x, y) && deep(x, y) > 0; }
};

Found paint(FreePools::Part part) {
    FreePools pools(std::move(part));
    Found found;
    while (pools.step()) found.steps++;
    found.map = pools.take();
    return found;
}

int differ(const Found& one, const Found& other) {
    int count = 0;
    for (int at = 0; at < kWidth * kHeight; at++) count += one.is_wet(at % kWidth, at / kWidth) != other.is_wet(at % kWidth, at / kWidth);
    return count;
}

// Who wades has some around his feet, and who does not has no more than a film below them.
void test_wading(const Found& found, const FreePools::Part& part, const std::string& where) {
    float least = 9, most = -9, beyond = -9, deepest = -9;
    int far = 0;
    for (int at = 0; at < kWidth * kHeight; at++) {
        const int x = at % kWidth, y = at / kWidth;
        const uint32_t drawn = part.drawn[static_cast<size_t>(at)];
        const float deep = found.is_free(x, y) ? found.deep(x, y) : -FreePools::kHighest;
        if (drawn >> 24 == 255) least = std::min(least, deep), deepest = std::max(deepest, deep);
        else if (drawn) most = std::max(most, deep);
        else beyond = std::max(beyond, deep);
        if (!drawn && deep > 0) far = std::max(far, std::max({kLeft - x, x - kRight + 1, kTop - y, y - kBottom + 1}) - kBand);
    }
    check(least > 0.3f, where + ": there is some wherever the game has all of the colour: " + std::to_string(least));
    check(most < 1, where + ": and a film at most in the band around that: " + std::to_string(most));
    check(beyond < 0.6f && far <= 4, where + ": it hardly goes any further: " + std::to_string(beyond) + ", " + std::to_string(far));
    check(deepest > 3.5f, where + ": in its middle it is deep: " + std::to_string(deepest));
}

// No tongue and no bay is narrower than some pixels: beside whatever a round piece of that size reaches there is no more than a step of one.
void test_round(const Found& found) {
    constexpr int kPiece = 3, kNear = 3;  // pixels wide
    const auto reaches = [&](int x, int y, bool wet) {
        for (int at = 0; at < square_of(kPiece); at++) {
            const int left = x - at % kPiece, top = y - at / kPiece;
            bool fits = true;
            for (int i = 0; i < square_of(kPiece); i++) fits = fits && found.is_wet(left + i % kPiece, top + i / kPiece) == wet;
            if (fits) return true;
        }
        return false;
    };
    int tongues = 0, bays = 0;
    for (int at = 0; at < kWidth * kHeight; at++) {
        const int x = at % kWidth, y = at / kWidth;
        const bool is_wet = found.is_wet(x, y);
        bool is_near = false;
        for (int i = 0; i < square_of(kNear); i++) is_near = is_near || reaches(x + i % kNear - 1, y + i / kNear - 1, is_wet);
        if (!is_near) (is_wet ? tongues : bays)++;
    }
    check(tongues + bays == 0, "its edge is round: " + std::to_string(tongues) + " pixels of tongues and " + std::to_string(bays) + " of bays are too thin");
}

// How far it goes beyond all of the colour on both long sides, where the floor has a joint across the edge and where it has none
void test_joints(const FreePools::Part& part, const Found& found) {
    double wet[2] = {}, all[2] = {};
    for (int x = kLeft + kTile; x < kRight - kTile; x++) {
        const bool is_joint = (part.floor[static_cast<size_t>((kTop - 3) * kWidth + x)] & 255) == 30;
        const int middle = static_cast<int>(part.floor[static_cast<size_t>((kTop - 3) * kWidth + (x + kPattern / 2))] & 255);
        if (!is_joint && middle != 30) continue;  // Only the joints and the middle between two of them count.
        for (int far = 1; far <= kBand + 3; far++) wet[is_joint] += found.is_wet(x, kTop - far) + found.is_wet(x, kBottom - 1 + far);
        all[is_joint] += 2;
    }
    const double in_joints = wet[1] / all[1], on_stones = wet[0] / all[0];
    check(in_joints > on_stones + 0.5, "it goes further out along joints: " + std::to_string(in_joints) + " pixels, and " + std::to_string(on_stones) + " on stones");
}

void test_depth() {
    const FreePools::Part part = lay(0);
    const Found found = paint(part);
    check(found.steps > 25, "no step is long: " + std::to_string(found.steps));
    test_wading(found, part, "on stones");
    test_wading(paint(lay(0, false)), part, "on an even floor");
    test_round(found);
    test_round(paint(lay(5)));
    test_joints(part, found);
    test_joints(lay(5), paint(lay(5)));
    check(paint(part).map.rgba == found.map.rgba, "the same floor always has the same pool");
    check(differ(paint(lay(8)), found) > 100, "another floor gives it another edge");
    FreePools::Part another = part;
    another.seed = 8;
    check(differ(paint(another), found) > 30, "and in another room it is another one");
}

void test_thick() {
    FreePools::Part one = lay(0), other = lay(8);
    for (FreePools::Part* const part : {&one, &other}) part->is_thick = true, part->stones = 0.1f;
    const Found found = paint(one);
    test_wading(found, one, "blood");
    test_round(found);
    const int blood = differ(paint(other), found), water = differ(paint(lay(8)), paint(lay(0)));
    check(blood < water / 3, "blood goes over joints, so its edge is nearly the same on every floor: " + std::to_string(blood) + " pixels are others, and " + std::to_string(water) + " of water");
}

// A basin beside it keeps its own edge, and what lies right beside its colour covers it.
void test_beside() {
    FreePools::Part part = lay(0);
    for (int at = 0; at < kWidth * kHeight; at++) {
        const int x = at % kWidth, y = at / kWidth;
        if (x < 2 * kTile && y < 2 * kTile) part.drawn[static_cast<size_t>(at)] = 0xffd05030;
        if (y < kTop && y >= kTop - kTile) part.drawn[static_cast<size_t>(at)] = 0;  // A rug lies there, right beside all of the colour.
    }
    for (const int at : {0, 1, kColumns, kColumns + 1}) part.tiles[static_cast<size_t>(at)] = FreePools::kBuilt;
    for (int column = 0; column < kColumns; column++) part.tiles[static_cast<size_t>(3 * kColumns + column)] = FreePools::kNone;
    const Found found = paint(part);
    check(!found.is_free(4, 4) && found.is_free(kLeft + 20, kTop + 20), "a basin beside it is none of it");
    bool is_covered = true, is_deep = true;
    for (int x = kLeft + kTile; x < kRight - kTile; x++) {
        is_covered = is_covered && !found.is_wet(x, kTop - 1);
        is_deep = is_deep && found.deep(x, kTop + 2) > 0.5f;
    }
    check(is_covered, "nothing runs onto the rug");
    check(is_deep, "and right beside that it is as deep as it would be below it");
}

}  // namespace

int main() {
    test_kinds();
    test_reading();
    test_depth();
    test_thick();
    test_beside();
    return result();
}
