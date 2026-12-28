#include "view/kerb_boards.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/ground_boards.h"
#include "view/ground_reader.h"
#include "view/ground_styles.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/prop_builder.h"
#include "view/room_cells.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Box = PaintBox;
constexpr double kShortest = 10;  // A shorter piece is a part of the one beside it.
constexpr double kGap = 0.22, kWorn = 0.55;  // at each end, and how far its edges are worn off

bool is_kerb(const RoomTiles& tiles, bool lower, int column, int row) {
    if (column < 0 || row < 0 || column >= tiles.columns || row >= tiles.rows) return false;
    if (tiles.at(lower ? RoomTiles::kWallsLower : RoomTiles::kWalls, column, row)) return false;
    const uint32_t tile = tiles.at(lower ? RoomTiles::kFloorLower : RoomTiles::kFloor, column, row);
    return tile && ground_tile(tile).ground == GroundStyle::kWoodenKerb;
}

// A straight stretch, so many pixels long. `line` is its column or its row.
void cut(std::vector<KerbBoard>& boards, double from, double until, int line, bool down, bool lower) {
    constexpr double kLong = BorderBoards::kLong;
    const double shift = BorderBoards::shift(line), beside = (line + 0.5) * kTile;
    for (double at = from; until - at > 0.5;) {
        double end = (std::floor((at + shift) / kLong + 0.001) + 1) * kLong - shift;
        if (end - at < kShortest) end += kLong;
        if (until - end < kShortest) end = until;
        boards.push_back({at, end, beside, down, lower, at == from, end == until});
        at = end;
    }
}

// An old timber with worn edges, no straighter than an axe has made it. It is as dark as the painted one: the wall takes half of the sky from it, and more in the
// lighter qualities, where a body has no shade of that.
void add_board(Modeller& to, const KerbBoard& board, int seed) {
    const auto roll = [&](int which) { return chance(seed, which, 731); };
    const double from = board.from + kGap + 0.15 * roll(0), length = board.until - kGap - 0.15 * roll(1) - from, own = roll(2);
    const int pieces = to.is_fine() ? std::max(static_cast<int>(std::lround(length / 7)), 2) : 2;
    auto paint = painted(own < 0.3 ? Box::kBark : Box::kUmber, Matter::kWood, (to.is_fine() ? 0.64 : 0.44) + 0.12 * (roll(4) - 0.5), 0.6, kLies);
    paint.fibres = Modeller::kAlongSecond;  // With kGrownUp each of its pieces would look like a board.
    // Its edge from the one side over its top to the other: a place across it and how high that is
    const auto edge = [&](int corner, double end) {
        const int piece = static_cast<int>(std::lround(end * pieces)), side = corner < 3 ? -1 : 1;
        const double uneven = 0.36 * (roll(10 + piece * 2 + (side > 0)) - 0.5), high = KerbBoard::kHigh - 0.22 * roll(40 + piece) * roll(3), across = side * (KerbBoard::kHalf + uneven);
        switch (corner) {
            case 0: case 6: return Vector{across, 0, -0.3};
            case 1: case 5: return Vector{across, 0, high - kWorn};
            case 2: case 4: return Vector{across - side * kWorn, 0, high - 0.06};
            default: return Vector{0, 0, high};
        }
    };
    const auto at = [&](int corner, double end) {
        const Vector here = edge(corner, end);
        return board.down ? Vector{board.beside + here.x, from + end * length, here.z} : Vector{from + (1 - end) * length, board.beside + here.x, here.z};
    };
    constexpr int kFine[] = {0, 1, 2, 3, 4, 5, 6}, kPlain[] = {0, 1, 2, 4, 5, 6};
    const int* const corners = to.is_fine() ? kFine : kPlain;
    const int strips = static_cast<int>(to.is_fine() ? std::size(kFine) : std::size(kPlain)) - 1;
    to.surface(strips, pieces, paint, [&](double across, double end) { return at(corners[static_cast<size_t>(std::lround(across * strips))], end); });
    for (const double end : {0.0, 1.0}) {
        constexpr int kLeft[] = {2, 1, 0}, kRight[] = {4, 5, 6};
        // Between two of them it is dark.
        const bool is_free = (end < 0.5) == board.down ? board.is_first : board.is_last;
        Modeller::Paint cut = is_free ? paint : painted(Box::kSootyStone, Matter::kWood, 0.3, 1, kLies);
        cut.fibres = Modeller::kCutEnd;
        to.surface(1, 2, cut, [&](double across, double down) {
            const int row = static_cast<int>(std::lround(down * 2));
            return at((across == end ? kRight : kLeft)[static_cast<size_t>(row)], end);
        });
    }
}

}  // namespace

Rectangle KerbBoard::place(double x, double y) const {
    const double left = down ? beside - kHalf : from, top = down ? from : beside - kHalf, right = down ? beside + kHalf : until, bottom = down ? until : beside + kHalf;
    return {static_cast<float>(x + left), static_cast<float>(y + top), static_cast<float>(x + right), static_cast<float>(y + bottom)};
}

std::vector<KerbBoard> find_kerb_boards(const RoomTiles& tiles) {
    std::vector<KerbBoard> boards;
    for (const bool lower : {true, false}) {
        const auto is_there = [&](int column, int row) { return is_kerb(tiles, lower, column, row); };
        const auto runs_across = [&](int column, int row) { return is_there(column, row) && (is_there(column - 1, row) || is_there(column + 1, row)); };
        const auto runs_down = [&](int column, int row) { return is_there(column, row) && !runs_across(column, row); };
        for (int row = 0; row < tiles.rows; row++) {
            for (int column = 0; column < tiles.columns; column++) {
                // At a corner the one that runs across goes on, and the other ends before it.
                if (runs_across(column, row) && !runs_across(column - 1, row)) {
                    int end = column;
                    while (runs_across(end, row)) end++;
                    cut(boards, column * kTile, end * kTile, row, false, lower);
                } else if (runs_down(column, row) && !runs_down(column, row - 1)) {
                    int end = row;
                    while (runs_down(column, end)) end++;
                    cut(boards, row * kTile, end * kTile, column, true, lower);
                }
            }
        }
    }
    return boards;
}

bool build_kerb_boards(PropBuilder& builder, Props& props, int part, bool fine) {
    constexpr size_t kAtOnce = 6;
    const size_t first = static_cast<size_t>(part) * kAtOnce, last = std::min(first + kAtOnce, props.kerb_boards.size());
    for (size_t i = first; i < last; i++) {
        const KerbBoard& board = props.kerb_boards[i];
        std::vector<Corner> corners;
        ModelSpace space = space_on_floor(props.x, props.y, board.lower ? kLowerFloor : 0, 0, 0);
        space.light = 0.94;
        Modeller to(space, fine, corners);
        add_board(to, board, static_cast<int>(chance(static_cast<int>(props.x + board.from), static_cast<int>(props.y + board.beside), 730) * 4096));
        // It comes before everybody who steps on it.
        const double order = props.y + (board.down ? board.from : board.beside - kTile), x = props.x + (board.down ? board.beside : board.from);
        builder.add_body({board.lower ? Props::kOnLower : Props::kOnUpper, builder.row_of(order), PropBuilder::kBodyTurn, order, x}, corners);
    }
    return last < props.kerb_boards.size();
}

}  // namespace beyond
