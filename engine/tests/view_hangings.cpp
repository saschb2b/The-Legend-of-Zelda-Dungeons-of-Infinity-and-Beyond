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
#include "view/carving_faces.h"
#include "view/carvings.h"
#include "view/hangings.h"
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

// --- The faces of the walls ------------------------------------------------------------------------------------------

using Place = WallFrame::Place;
Place from_to(const Place& a, const Place& b) { return {b.x - a.x, b.y - a.y, b.z - a.z}; }
double dot(const Place& a, const Place& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Place cross(const Place& a, const Place& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

class Faces {
public:
    explicit Faces(const Relief& relief) {
        for (const Relief::Part& part : relief.parts) {
            if (part.layer != Relief::kSteep || part.pass == Relief::kRoof) continue;
            for (uint32_t i = part.first; i < part.first + part.count; i++) add(&relief.corners[i * 4]);
        }
    }
    // Whether a wall is straight behind a place, near enough, and none before it.
    bool has(const Place& place) const {
        constexpr double kBehind = 2.2, kBefore = 9, kBeside = 3;
        const auto found = near_.find(tile_of(place.x, place.y));
        if (found == near_.end()) return false;
        bool has = false;
        for (const size_t number : found->second) {
            const Face& face = faces_[number];
            const double out = dot(from_to(face.corners[0], place), face.out);
            const double beside = beside_of(face, place);
            has = has || (out > -kBehind && out < kBefore && beside < kBeside);
            if (out < -kBehind && out > -kBefore && beside < -kBeside) return false;
        }
        return has;
    }

private:
    struct Face {
        std::array<Place, 4> corners;  // around it
        Place out;
    };
    static std::pair<int, int> tile_of(double x, double y) { return {static_cast<int>(std::floor(x / kTile)), static_cast<int>(std::floor(y / kTile))}; }

    void add(const Corner* at) {
        Face face;
        for (size_t i = 0; i < 4; i++) face.corners[i] = {static_cast<double>(at[i].x), static_cast<double>(at[i].y), static_cast<double>(at[i].z)};
        face.out = cross(from_to(face.corners[0], face.corners[2]), from_to(face.corners[1], face.corners[3]));
        const double size = std::sqrt(dot(face.out, face.out));
        if (size < 0.01) return;
        // It looks up a little.
        const double turn = (face.out.z < 0 ? -1 : 1) / size;
        face.out = {face.out.x * turn, face.out.y * turn, face.out.z * turn};
        if (face.out.z < 0.05) return;  // where a wall is cut
        constexpr double kNear = 10;
        const auto [west, east] = std::minmax({face.corners[0].x, face.corners[1].x, face.corners[2].x, face.corners[3].x});
        const auto [north, south] = std::minmax({face.corners[0].y, face.corners[1].y, face.corners[2].y, face.corners[3].y});
        const auto first = tile_of(west - kNear, north - kNear), last = tile_of(east + kNear, south + kNear);
        for (int row = first.second; row <= last.second; row++) {
            for (int column = first.first; column <= last.first; column++) near_[{column, row}].push_back(faces_.size());
        }
        faces_.push_back(face);
    }

    // How far a place is outside of the edges of a face, or inside if that is less than 0.
    static double beside_of(const Face& face, const Place& place) {
        double most = -1e6;
        Place middle{};
        for (const Place& corner : face.corners) middle = {middle.x + corner.x / 4, middle.y + corner.y / 4, middle.z + corner.z / 4};
        for (size_t i = 0; i < 4; i++) {
            const Place &corner = face.corners[i], along = from_to(corner, face.corners[(i + 1) % 4]);
            Place away = cross(along, face.out);
            const double size = std::sqrt(dot(away, away));
            if (size < 0.01) continue;
            const double turn = dot(from_to(corner, middle), away) > 0 ? -1 : 1;
            most = std::max(most, dot(from_to(corner, place), away) * turn / size);
        }
        return most;
    }

    std::vector<Face> faces_;
    std::map<std::pair<int, int>, std::vector<size_t>> near_;
};

// --- What hangs there ------------------------------------------------------------------------------------------------

struct Kind {
    const WallPicture* picture;
    const Carving* mural;
    std::string name;
};
const std::array<const char*, 4> kSides{"northern", "southern", "western", "eastern"};

std::vector<Kind> all_kinds() {
    std::vector<Kind> kinds;
    for (const WallPicture& picture : kWallPictureTable) kinds.push_back({&picture, nullptr, picture.sprite});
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
        kind.picture->add_faces(frame, (column + row) & 1, corners);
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
    int hung = 0, missing = 0, wrong = 0;
};

// All kinds everywhere, or at each place another one
Result hang_everywhere(const std::string& room, const CellGrid& grid, bool all) {
    static const std::vector<Kind> kinds = all_kinds();
    const Relief relief = build_relief(grid, {}, false);
    Result result;
    if (!relief.indoors || !relief.walls) return result;
    const Faces faces(relief);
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

}  // namespace

int main() {
    if (const char* const folder = std::getenv("ROOMS")) return test_files(folder);
    test_room("a hall", hall('.'));
    test_room("a hall that has only the lower floor", hall('_'));
    test_room("a room with angles", angles('.'));
    test_room("a tall room with angles", angles('_'));
    test_room("a room with two floors", storeys());
    return result();
}
