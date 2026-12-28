// What hangs on the walls of a dungeon stays on them: no part of it lies beside its wall, behind another one or over a top. In small rooms
// that are drawn as text everything hangs everywhere. With a folder in ROOMS it takes the shapes of rooms from there and hangs a part of it:
// a file has the number of columns and rows, and for every tile the lower eight bits of its cell (view/cells.h) as two digits.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view_bodies.h"
#include "view_wall_faces.h"
#include "view/answers.h"
#include "view/arcade_neon.h"
#include "view/carving_faces.h"
#include "view/carvings.h"
#include "view/hangings.h"
#include "view/matter.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/wall_pictures.h"

using namespace beyond;

namespace {

using Rows = std::vector<std::string>;

void add_rim(CellGrid& grid, int columns, int rows, const std::vector<unsigned>& cells) {
    grid.width = columns + 2 * kRim;
    grid.height = rows + 2 * kRim;
    for (int row = -kRim; row < rows + kRim; row++) {
        for (int column = -kRim; column < columns + kRim; column++) {
            const int across = std::clamp(column, 0, columns - 1), down = std::clamp(row, 0, rows - 1);
            const unsigned cell = cells[static_cast<size_t>(down * columns + across)] & ~static_cast<unsigned>(kCellInner);
            grid.cells.push_back(static_cast<uint16_t>(cell | (across == column && down == row ? kCellInner : 0)));
        }
    }
}

// '#' is a wall with a ceiling behind its picture, which is three tiles high, '.' the upper floor, '_' the lower one and '%' a wall around it.
CellGrid read(const Rows& given) {
    const int columns = static_cast<int>(given[0].size()), rows = static_cast<int>(given.size());
    const auto kind = [&](int column, int row) {
        return given[static_cast<size_t>(std::clamp(row, 0, rows - 1))][static_cast<size_t>(std::clamp(column, 0, columns - 1))];
    };
    std::vector<unsigned> cells;
    for (int at = 0; at < columns * rows; at++) {
        const int column = at % columns, row = at / columns;
        bool is_picture = false;
        for (int i = 0; i < 49; i++) is_picture = is_picture || kind(column + i % 7 - 3, row + i / 7 - 3) != '#';
        switch (kind(column, row)) {
            case '#': cells.push_back(kCellWall | kCellCover | kCellUnder | (is_picture ? 0U : kCellRoof | kCellAbove)); break;
            case '.': cells.push_back(kCellCover); break;
            case '%': cells.push_back(kCellBed | kCellUnder); break;
            default: cells.push_back(kCellBed); break;
        }
    }
    CellGrid grid;
    add_rim(grid, columns, rows, cells);
    return grid;
}

bool read_file(const std::string& name, CellGrid& grid) {
    std::ifstream file(name);
    int columns = 0, rows = 0;
    if (!(file >> columns >> rows) || columns <= 0 || rows <= 0) return false;
    std::vector<unsigned> cells;
    std::string line;
    for (int row = 0; row < rows && file >> line; row++) {
        for (size_t at = 0; at + 1 < line.size(); at += 2) cells.push_back(static_cast<unsigned>(std::stoul(line.substr(at, 2), nullptr, 16)));
    }
    if (cells.size() != static_cast<size_t>(columns) * static_cast<size_t>(rows)) return false;
    add_rim(grid, columns, rows, cells);
    return true;
}

// --- What hangs there ------------------------------------------------------------------------------------------------

struct Kind {
    const WallPicture* picture;
    const Carving* mural;
    std::string name;
};
const std::array<const char*, 4> kSides{"northern", "southern", "western", "eastern"};

std::vector<Kind> all_kinds() {
    std::vector<Kind> kinds;
    for (const WallPicture& picture : kWallPictureTable) {
        if (picture.kind != WallPicture::kNeon) kinds.push_back({&picture, nullptr, picture.sprite});  // those hang in one hall only
    }
    for (int i = 0; i < kFloorKinds * kMuralStyles; i++) {
        const Carving* const mural = find_mural(i / kMuralStyles, i % kMuralStyles);
        if (mural) kinds.push_back({nullptr, mural, "decoration " + std::to_string(i / kMuralStyles) + "." + std::to_string(i % kMuralStyles)});
    }
    return kinds;
}

constexpr int kLong = 4;  // tiles along the wall. They all are that long.

// Puts one on a piece of wall that begins at a tile. False if there is no place for it.
bool hang(const Kind& kind, WallFrame::Side side, const Relief& relief, int column, int row, std::vector<Corner>& corners) {
    const Walls& walls = *relief.walls_of(false);
    const double left = static_cast<double>(relief.x) + column * kTile, top = static_cast<double>(relief.y) + row * kTile;
    WallFrame frame;
    if (kind.picture) {
        // The picture of a light begins one tile below the upper edge of the wall, and that of a curtain ends one before it.
        const bool light = kind.picture->is_light();
        const double x = left + (light ? side == WallFrame::kWest : side == WallFrame::kEast ? -1 : 0) * kTile;
        const double y = top + (light ? side == WallFrame::kNorth : side == WallFrame::kSouth ? -1 : 0) * kTile;
        if (!kind.picture->find_frame(walls, x, y, frame)) return false;
        kind.picture->add_faces(frame, (column + row) & 1, false, corners);
        return true;
    }
    frame = WallFrame(side, left, top, kLong * kTile, Walls::kDeep * kTile);
    if (!frame.hang(walls)) return false;
    add_carving(*kind.mural, frame, {}, 0, corners);
    return true;
}

struct Wall {
    WallFrame::Side side;
    int column, row;  // where the picture of a piece begins
    bool whole;       // the floor is straight before all of it
};

// Every piece of wall that is long enough and has a floor before it. In the corners a part of it may belong to the next wall.
std::vector<Wall> find_walls(const CellGrid& grid) {
    std::vector<Wall> found;
    const auto has = [&](int column, int row, int bits) { return (grid.cell(column, row) & bits) == bits; };
    for (int at = 0; at < grid.width * grid.height * 4; at++) {
        const auto side = static_cast<WallFrame::Side>(at % 4);
        const int column = at / 4 % grid.width, row = at / 4 / grid.width;
        const bool turned = side == WallFrame::kWest || side == WallFrame::kEast;
        const int across = turned ? Walls::kDeep : kLong, down = turned ? kLong : Walls::kDeep;
        if (column < 1 || row < 1 || column + across >= grid.width || row + down >= grid.height) continue;
        bool good = true;
        for (int i = 0; i < across * down && good; i++) good = has(column + i % across, row + i / across, kCellWall | kCellInner);
        if (!good) continue;
        int open = 0;
        for (int i = 0; i < kLong; i++) {
            const int x = turned ? (side == WallFrame::kWest ? column + across : column - 1) : column + i;
            const int y = turned ? row + i : (side == WallFrame::kNorth ? row + down : row - 1);
            open += has(x, y, kCellInner) && !has(x, y, kCellWall);
        }
        if (open * 2 >= kLong) found.push_back({side, column, row, open == kLong});
    }
    return found;
}

struct Result {
    int hung = 0, missing = 0, wrong = 0, striped = 0;
};

// A strand of roots is a few narrow strips. If their colours lay far from each other in the game's picture, one would see a dotted line of all
// that is between them.
bool has_colours_side_by_side(const std::vector<Corner>& corners) {
    constexpr float kNear = 5;  // pixels of the picture
    for (size_t at = 0; at < corners.size(); at++) {
        const Corner one = WoodGrain::without(corners[at]), first = WoodGrain::without(corners[at / 4 * 4]);
        if (std::hypot(one.u - first.u, one.v - first.v) > kNear) return false;
    }
    return true;
}

// All kinds everywhere, or at each place another one
Result hang_everywhere(const std::string& room, const CellGrid& grid, bool all) {
    static const std::vector<Kind> kinds = all_kinds();
    const Relief relief = build_relief(grid, {}, false);
    Result result;
    if (!relief.indoors || !relief.walls) return result;
    const WallFaceMap faces(relief);
    size_t next = 0;
    for (const Wall& wall : find_walls(grid)) {
        for (size_t i = 0; i < kinds.size(); i++) {
            const Kind& kind = kinds[all ? i : next++ % kinds.size()];
            if (kind.picture && kind.picture->side != wall.side) continue;
            std::vector<Corner> corners;
            if (!hang(kind, wall.side, relief, wall.column, wall.row, corners)) {
                // South of a floor the model has only the lower half of a tall wall.
                result.missing += wall.whole && !(relief.tall && wall.side == WallFrame::kSouth);
                if (all) continue;
                break;
            }
            result.hung++;
            result.striped += kind.picture && !kind.picture->is_light() && !has_colours_side_by_side(corners);
            for (const Corner& corner : corners) {
                if (faces.has({static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)})) continue;
                if (result.wrong++ < 5) {
                    printf("%s: %s on the %s wall at %d,%d has a corner at %.1f,%.1f,%.1f\n", room.c_str(), kind.name.c_str(), kSides[wall.side], wall.column, wall.row,
                           static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z));
                }
                break;
            }
            if (!all) break;
        }
    }
    return result;
}

// --- Rooms -----------------------------------------------------------------------------------------------------------

void add(Rows& rows, int count, const std::string& row) { rows.insert(rows.end(), static_cast<size_t>(count), row); }

Rows hall(char floor) {
    Rows rows;
    const std::string solid(32, '#');
    add(rows, 6, solid);
    add(rows, 16, "######" + std::string(20, floor) + "######");
    add(rows, 6, solid);
    return rows;
}

// With corners that point into the room and out of it
Rows angles(char floor) {
    Rows rows;
    const std::string solid(40, '#'), wide(28, floor), narrow(12, floor), side(6, '#');
    add(rows, 6, solid);
    add(rows, 10, side + narrow + std::string(16, '#') + side);
    add(rows, 10, side + wide + side);
    add(rows, 10, side + std::string(16, '#') + narrow + side);
    add(rows, 6, solid);
    return rows;
}

// An upper floor around a lower one
Rows storeys() {
    Rows rows;
    const std::string solid(40, '#'), side(6, '#'), upper(28, '.'), wall(20, '%');
    add(rows, 6, solid);
    add(rows, 6, side + upper + side);
    add(rows, 3, side + "...." + wall + "...." + side);
    add(rows, 6, side + "....%%%" + std::string(14, '_') + "%%%...." + side);
    add(rows, 3, side + "...." + wall + "...." + side);
    add(rows, 6, side + upper + side);
    add(rows, 6, solid);
    return rows;
}

void test_room(const std::string& name, const Rows& rows) {
    const Result result = hang_everywhere(name, read(rows), true);
    check(result.hung > 500 && result.missing == 0, name + " has a place for everything along its walls");
    check(result.wrong == 0, "and in " + name + " all of it stays on its wall");
    check(result.striped == 0, "and no root in " + name + " has a dotted line");
}

int test_files(const char* folder) {
    Result all;
    int rooms = 0;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        CellGrid grid;
        if (!read_file(entry.path().string(), grid)) {
            check(false, entry.path().string() + " is no room");
            continue;
        }
        const Result result = hang_everywhere(entry.path().filename().string(), grid, false);
        rooms += result.hung > 0;
        all = {all.hung + result.hung, all.missing + result.missing, all.wrong + result.wrong};
    }
    printf("%d rooms, %d hangings, %d without a place, %d outside of their wall\n", rooms, all.hung, all.missing, all.wrong);
    check(all.wrong == 0, "nothing lies outside of its wall");
    return result();
}

// The signs of glass tubes hang in one large hall. A tube has the colour of a pixel of its picture, and only a part of that is drawn for the view:
// without that pixel one would see its ends and no glass.
void test_signs() {
    constexpr int kWall = 6, kInside = 56;  // tiles
    Rows rows;
    const std::string solid(kInside + 2 * kWall, '#'), side(kWall, '#');
    add(rows, kWall, solid);
    add(rows, kInside, side + std::string(kInside, '.') + side);
    add(rows, kWall, solid);
    const Relief relief = build_relief(read(rows), {}, false);
    constexpr double kFirst = (kRim + kWall) * kTile, kLast = kFirst + kInside * kTile, kDrawn = Walls::kDeep * kTile;
    int hung = 0, signs = 0, without = 0;
    for (const WallPicture& picture : kWallPictureTable) {
        if (picture.kind != WallPicture::kNeon) continue;
        signs++;
        const double before = size_of_neon(picture.sprite).on_floor;
        const double left = picture.side == WallFrame::kWest ? kFirst - kDrawn : picture.side == WallFrame::kEast ? kLast - before : kFirst;
        const double top = picture.side == WallFrame::kNorth ? kFirst - kDrawn : picture.side == WallFrame::kSouth ? kLast - before : kFirst;
        WallFrame frame;
        if (!picture.find_frame(*relief.walls_of(false), static_cast<double>(relief.x) + left, static_cast<double>(relief.y) + top, frame)) continue;
        hung++;
        const Rectangle drawn = picture.coloured(frame);
        std::vector<Corner> corners;
        picture.add_faces(frame, 0, true, corners);
        int seen = 0, lost = 0;
        for (const Corner& corner : corners) {
            if (corner.u >= Props::kOnCanvas * 0.75f) continue;  // its ends have a colour of the view's own
            seen++;
            const float down = corner.v - static_cast<float>(Modeller::kPlain);
            lost += corner.u < drawn.left || corner.u > drawn.right || down < drawn.top || down > drawn.bottom;
        }
        without += seen == 0 || lost > 0;
    }
    check(signs > 0 && hung == signs, "every sign of glass tubes hangs on its wall");
    check(without == 0, "and all of its tubes have a colour");
}

// The stones of a light that burns have that light: the field behind its flames all of it, and the outer fronts hardly any. Where it is out they are as the wall.
void test_firelight() {
    constexpr int kWall = 6, kInside = 14, kCastle = 1;  // tiles, and WallPicture::shape_of
    Rows rows;
    const std::string solid(kInside + 2 * kWall, '#'), side(kWall, '#');
    add(rows, kWall, solid);
    add(rows, kInside, side + std::string(kInside, '.') + side);
    add(rows, kWall, solid);
    const CellGrid grid = read(rows);
    const Relief relief = build_relief(grid, {}, false);
    int lit = 0, unlit = 0;
    for (const Wall& wall : find_walls(grid)) {
        for (const WallPicture& picture : kWallPictureTable) {
            if (!picture.is_light() || picture.side != wall.side || !wall.whole) continue;
            const double left = static_cast<double>(relief.x) + (wall.column + (wall.side == WallFrame::kWest ? 1 : 0)) * kTile;
            const double top = static_cast<double>(relief.y) + (wall.row + (wall.side == WallFrame::kNorth ? 1 : 0)) * kTile;
            WallFrame frame;
            if (!picture.find_frame(*relief.walls_of(false), left, top, frame)) continue;
            std::vector<Corner> corners;
            picture.add_faces(frame, kCastle, true, corners);
            const Vector flames[] = {WallPicture::flame(frame, 0), WallPicture::flame(frame, 1)}, middle = (flames[0] + flames[1]) * 0.5;
            int marked = 0, stones = 0;
            double behind = 0, least = 1;
            for (const Corner& corner : corners) {
                if (corner.u < Props::kOnCanvas || (corner.colour >> 24) % 32 != Matter::kStone) continue;
                const double column = std::fmod(static_cast<double>(corner.u), PaintBox::kField), much = (column - 2.6) / 0.8;
                stones++;
                if (column > 1.4 && column < 2.55) continue;  // as in the wall (own_stone in stone_shaders.h)
                marked++;
                const double along = wall.side == WallFrame::kWest || wall.side == WallFrame::kEast ? corner.y - middle.y : corner.x - middle.x;
                if (much < -0.03 || much > 1.03) least = -1;
                if (std::fabs(along) < 3) behind = std::max(behind, much);
                least = std::min(least, much);
            }
            const std::string who = std::string(picture.kind == WallPicture::kLit ? "a light that burns" : "one that is out") + " on side " + std::to_string(wall.side) + ": ";
            if (picture.kind == WallPicture::kLit) {
                lit++;
                check(stones > 0 && marked == stones, who + "all of its stones know the flames");
                check(behind > 0.8, who + "what is behind them is light (" + std::to_string(behind) + ")");
                check(least > -0.03 && least < 0.25, who + "and what looks away hardly (" + std::to_string(least) + ")");
            } else {
                unlit++;
                check(stones > 0 && marked == 0, who + "its stones are as the wall");
            }
        }
    }
    check(lit >= 4 && unlit >= 4, "lights hang on all four sides (" + std::to_string(lit) + ", " + std::to_string(unlit) + ")");
}

Corners without_shade(const Corners& all) {
    Corners some;
    for (size_t first = 0; first + 4 <= all.size(); first += 4) {
        if ((all[first].colour >> 24 & 31) != Matter::kShade) some.insert(some.end(), all.begin() + static_cast<std::ptrdiff_t>(first), all.begin() + static_cast<std::ptrdiff_t>(first) + 4);
    }
    return some;
}
// How much of what one sees of two bodies is only there in one of them
double moved_in(const Corners& one, const Corners& other) {
    constexpr double kStep = 0.6;
    double left = 1e9, right = -1e9, top = 1e9, low = -1e9;
    for (const Corner& corner : one) {
        const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y) * TiltedCamera::kCosine - static_cast<double>(corner.z) * TiltedCamera::kSine;
        left = std::min(left, x), right = std::max(right, x), top = std::min(top, y), low = std::max(low, y);
    }
    int both = 0, single = 0;
    for (int row = 0; row * kStep < low - top; row++) {
        for (int column = 0; column * kStep < right - left; column++) {
            const Dot at{left + column * kStep, top + row * kStep};
            const bool here = is_covered(one, at), there = is_covered(other, at);
            both += here && there, single += here != there;
        }
    }
    return static_cast<double>(single) / std::max(both + single, 1);
}

// A curtain of roots that is cut opens from the side of the blade to the other. Its roots stay before the wall all the way down, and at the end they lie as
// they do from then on.
void test_falling_roots() {
    constexpr int kWall = 8, kInside = 14;  // tiles
    Rows rows;
    const std::string solid(kInside + 2 * kWall, '#'), side(kWall, '#');
    add(rows, kWall, solid);
    add(rows, kInside, side + std::string(kInside, '.') + side);
    add(rows, kWall, solid);
    const CellGrid grid = read(rows);
    const Relief relief = build_relief(grid, {}, false);
    const WallFaceMap faces(relief);
    int hung = 0, beside = 0, north = 0, wrong_side = 0, shut = 0;
    double most = 0;
    for (const Wall& wall : find_walls(grid)) {
        for (const WallPicture& picture : kWallPictureTable) {
            if (picture.kind != WallPicture::kCutOverDoor || picture.side != wall.side || !wall.whole) continue;
            const double left = static_cast<double>(relief.x) + (wall.column - (wall.side == WallFrame::kEast ? 1 : 0)) * kTile;
            const double top = static_cast<double>(relief.y) + (wall.row - (wall.side == WallFrame::kSouth ? 1 : 0)) * kTile;
            WallFrame frame;
            if (!picture.find_frame(*relief.walls_of(false), left, top, frame)) continue;
            hung++;
            const auto roots = [&](int step, bool to_right) {
                std::vector<Corner> corners;
                picture.add_faces(frame, 0, true, corners, {step, to_right});
                return corners;
            };
            for (int step = 0; step <= RootFall::kSteps; step++) {
                for (const Corner& corner : roots(step, false)) beside += !faces.has({static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)});
            }
            if (wall.side != WallFrame::kNorth) continue;
            // They look the same on every piece of this wall, so a few of them say it.
            if (north++ < 4) most = std::max(most, moved_in(without_shade(roots(RootFall::kSteps - 1, false)), without_shade(roots(RootFall::kSteps, false))));
            // How much there is in the middle of the wall, on its left half or on the right one
            const auto closed = [&](int step, bool to_right, bool right) {
                int found = 0;
                for (const Corner& corner : roots(step, to_right)) {
                    const double z = static_cast<double>(corner.z);
                    found += (static_cast<double>(corner.x) > frame.left() + frame.wide() / 2) == right && z < frame.at(0, 11, 0).z && z > frame.at(0, 19, 0).z;
                }
                return found;
            };
            wrong_side += closed(3, false, true) >= closed(3, false, false) || closed(3, true, false) >= closed(3, true, true);
            shut += closed(8, false, true) + closed(8, false, false);
        }
    }
    check(hung > 20 && north > 5, "curtains of roots hang on every side of a room");
    check(beside == 0, "they stay before the wall while they fall");
    check(wrong_side == 0 && shut == 0, "one that is cut opens from the side of the blade, and a moment later all of it is open");
    check(most < 0.15, "and its roots lie at the end as they do from then on: only " + std::to_string(most) + " of the picture of them is another one");
}

// What hangs somewhere asks for its wall once and not in every picture (view/answers.h).
void test_answers() {
    struct Question {
        double x, y;
        uint32_t number() const { return number_of_place(x, y); }
        bool operator==(const Question& other) const { return x == other.x && y == other.y; }
    };
    Answers<Question, double, 8> answers;
    int asked = 0;
    const auto ask = [&](uint32_t version, double x, double y) {
        return answers.get(version, {x, y}, [&]() { asked++; return x * 1000 + y + version * 0.25; });
    };
    bool right = true;
    for (int picture = 0; picture < 10; picture++) right = right && ask(1, 40, 12.5) == 40012.75 && ask(1, 41, 12.5) == 41012.75;
    check(right && asked == 2, "who hangs still asks once");
    check(ask(2, 40, 12.5) == 40013 && asked == 3, "and again when the walls are others");
    // Most things stand on whole tiles. A hall full of them still asks once for each.
    Answers<Question, double, 256> hall;
    asked = 0;
    for (int picture = 0; picture < 3; picture++) {
        for (int i = 0; i < 80; i++) hall.get(1, {i % 10 * 48.0, i / 10 * 16.0}, [&]() { return static_cast<double>(++asked); });
    }
    check(asked == 80, "nor do those that stand in rows");
    // More places than it keeps, from both sides of the corner of a floor.
    right = true;
    for (int x = -300; x < 300; x += 7) right = right && ask(2, x, -x) == x * 1000 - x + 0.5;
    check(right, "nobody gets the answer of another one");
}

}  // namespace

int main() {
    if (const char* const folder = std::getenv("ROOMS")) return test_files(folder);
    test_falling_roots();
    test_firelight();
    test_answers();
    test_signs();
    test_room("a hall", hall('.'));
    test_room("a hall that has only the lower floor", hall('_'));
    test_room("a room with angles", angles('.'));
    test_room("a tall room with angles", angles('_'));
    test_room("a room with two floors", storeys());
    return result();
}
