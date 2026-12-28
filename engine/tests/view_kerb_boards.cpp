// The timbers along the foot of the walls around the village (kerb_boards.h): they lie where the game draws that kerb and nowhere else, end where the painted boards do, and
// are low and closed bodies
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/ground_boards.h"
#include "view/ground_reader.h"
#include "view/ground_styles.h"
#include "view/kerb_boards.h"
#include "view/prop_builder.h"
#include "view/room_cells.h"

using namespace beyond;

namespace {

constexpr int kColumns = 24, kRows = 12;
constexpr uint32_t kKerbTile = 36 * Sheet::kColumns + 42, kWallTile = 1;

// 'k' is the kerb, '#' the kerb below a wall
const std::vector<std::string> kUpper = {
    "........................",
    ".kkkkkkkkkk##kkkkkkkkkk.",
    ".k....................k.",
    ".k....................k.",
    ".k....................k.",
    ".k....................k.",
    ".k....................k.",
    ".k....................k.",
    ".k....................k.",
    ".kkkkkkkkkkkkkkkkkkkkkk.",
    "........................",
    "........................",
};
const std::vector<std::string> kLower = {
    "........................", "........................", "........................", "........................",
    "....kkk.................", "........................", "........................", "..........k.............",
    "........................", "........................", "........................", "........................",
};

struct Room {
    std::vector<uint32_t> maps[4];
    RoomTiles tiles;
    Room() {
        const std::vector<std::string>* const drawn[] = {&kLower, &kUpper};
        for (int i = 0; i < 4; i++) maps[i].resize(size_t{kColumns} * kRows);
        for (int i = 0; i < kColumns * kRows; i++) {
            for (int floor = 0; floor < 2; floor++) {
                const char sign = (*drawn[floor])[static_cast<size_t>(i / kColumns)][static_cast<size_t>(i % kColumns)];
                maps[floor * 2][static_cast<size_t>(i)] = sign == '.' ? 0 : kKerbTile;
                maps[floor * 2 + 1][static_cast<size_t>(i)] = sign == '#' ? kWallTile : 0;
            }
        }
        constexpr RoomTiles::Map kMaps[] = {RoomTiles::kFloorLower, RoomTiles::kWallsLower, RoomTiles::kFloor, RoomTiles::kWalls};
        for (int i = 0; i < 4; i++) tiles.maps[kMaps[i]] = {maps[i].data(), kColumns, kRows};
        tiles.columns = kColumns, tiles.rows = kRows;
    }
};

template <typename Number>
std::string counted(Number number) { return " (" + std::to_string(number) + ")"; }

bool is_at_joint(double at, int line) { return std::fabs(std::remainder(at + BorderBoards::shift(line), BorderBoards::kLong)) < 0.01; }

// How many of them lie on the middle of a tile
int count_on(const std::vector<KerbBoard>& boards, bool lower, int column, int row) {
    const double x = (column + 0.5) * kTile, y = (row + 0.5) * kTile;
    int count = 0;
    for (const KerbBoard& board : boards) {
        const double along = board.down ? y : x, beside = board.down ? x : y;
        count += board.lower == lower && along >= board.from && along < board.until && std::fabs(beside - board.beside) < 1;
    }
    return count;
}

void check_places(const std::vector<KerbBoard>& boards) {
    int wrong = 0;
    for (int i = 0; i < kColumns * kRows; i++) {
        const int column = i % kColumns, row = i / kColumns;
        const auto sign = [&](const std::vector<std::string>& drawn) { return drawn[static_cast<size_t>(row)][static_cast<size_t>(column)]; };
        wrong += count_on(boards, false, column, row) != (sign(kUpper) == 'k') || count_on(boards, true, column, row) != (sign(kLower) == 'k');
    }
    check(wrong == 0, "one timber lies on every tile of the kerb that no wall covers, and none beside it" + counted(wrong));
    int loose = 0, odd = 0;
    for (const KerbBoard& board : boards) {
        const int line = static_cast<int>(board.beside / kTile);
        const auto goes_on = [&](double KerbBoard::*end, double KerbBoard::*other_end) {
            return std::any_of(boards.begin(), boards.end(), [&](const KerbBoard& other) {
                return other.lower == board.lower && other.down == board.down && other.beside == board.beside && other.*other_end == board.*end;
            });
        };
        loose += (!board.is_first && !is_at_joint(board.from, line)) || goes_on(&KerbBoard::from, &KerbBoard::until) == board.is_first || goes_on(&KerbBoard::until, &KerbBoard::from) == board.is_last;
        const double length = board.until - board.from;
        odd += length > BorderBoards::kLong + 10 || (length < 10 && !(board.is_first && board.is_last));
    }
    check(loose == 0, "they touch where the painted boards do" + counted(loose));
    check(odd == 0, "and none is a short piece between others" + counted(odd));
}

void check_bodies(const std::vector<KerbBoard>& boards, bool fine) {
    Props props;
    props.width = kColumns, props.height = kRows, props.x = 256, props.y = 512;
    props.cells.resize(static_cast<size_t>(Props::kPlanes) * kColumns * kRows);
    props.kerb_boards = boards;
    PropBuilder builder(props, fine);
    while (builder.step()) {}
    builder.finish();
    const std::vector<Corner>& corners = props.corners;
    check(!corners.empty() && corners.size() % 4 == 0, "each is a body of quads");
    const size_t most = boards.size() * (fine ? 8 * 6 + 4 : 5 * 2 + 4) * 4;
    check(corners.size() <= most, "that has few of them" + counted(corners.size() / 4));
    int outside = 0, below = 0, inward = 0;
    double highest = -99;
    for (size_t at = 0; at + 4 <= corners.size(); at += 4) {
        const Corner* const quad = &corners[at];
        double x = 0, y = 0, z = 0;
        for (int i = 0; i < 4; i++) x += quad[i].x / 4, y += quad[i].y / 4, z += quad[i].z / 4;
        const KerbBoard* own = nullptr;
        for (const KerbBoard& board : boards) {
            const double along = (board.down ? y - props.y : x - props.x), beside = (board.down ? x - props.x : y - props.y);
            if (along >= board.from && along <= board.until && std::fabs(beside - board.beside) <= kTile / 2.0 && board.lower == (z < kLowerFloor / 2)) own = &board;
        }
        if (!own) {
            outside++;
            continue;
        }
        const double floor = own->lower ? kLowerFloor : 0;
        for (int i = 0; i < 4; i++) {
            below += quad[i].z < floor - 0.5 || quad[i].z > floor + KerbBoard::kHigh + 0.01;
            highest = std::max(highest, quad[i].z - floor);
        }
        const auto way = [&](int from, int to) { return Vector{quad[to].x - quad[from].x, quad[to].y - quad[from].y, quad[to].z - quad[from].z}; };
        // Its colour says where it looks (BodyFlag in solids.h). A top looks up, and a side away from the middle of the timber.
        const Vector normal = cross(way(0, 2), way(1, 3)), middle{own->down ? own->beside : (own->from + own->until) / 2, own->down ? (own->from + own->until) / 2 : own->beside, 0};
        const double right = (quad[0].colour & 255) / 127.5 - 1, front = (quad[0].colour >> 8 & 255) / 127.5 - 1;
        const bool is_top = std::fabs(normal.z) > 0.5 * std::sqrt(dot(normal, normal));
        inward += is_top ? std::hypot(right, front) > 0.98 : right * (x - props.x - middle.x) + front * (y - props.y - middle.y) <= 0;
    }
    check(outside == 0, "none leaves its place" + counted(outside));
    check(below == 0, "or gets higher than somebody stands on it" + counted(below));
    check(highest > KerbBoard::kHigh - 0.3, "and they are as high as that");
    check(inward == 0, "all their faces look outward" + counted(inward));
}

}  // namespace

int main() {
    check(ground_tile(kKerbTile).ground == GroundStyle::kWoodenKerb, "the tile is one of that kerb");
    const Room room;
    const std::vector<KerbBoard> boards = find_kerb_boards(room.tiles);
    check(boards.size() >= 10 && boards.size() <= 20, "a room has as many as it is long" + counted(boards.size()));
    check_places(boards);
    for (const bool fine : {false, true}) check_bodies(boards, fine);
    return result();
}
