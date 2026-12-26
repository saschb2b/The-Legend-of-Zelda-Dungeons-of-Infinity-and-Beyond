#include "view/wall_beams.h"

#include <algorithm>
#include <iterator>

#include "view/wall_stones.h"

namespace beyond {

namespace {

// One half of a beam, from its edge to the middle: how far from the edge a line is, in pixels and in rows of the picture, and how much higher than that.
struct Line { double in, rise; };
constexpr Line kLines[] = {{0, 0}, {2, 0}, {4, 0.7}, {6, 1.4}, {8, 1.4}};
constexpr double kDeep = 2 * kTile, kEdge = 2.2, kOnRidge = 7;  // how deep both halves are, how wide the edge of another wall is over its end, and the row for that
static_assert(2 * kTile - Walls::kAside == kLines[2].in, "a mitre goes from one tile to the next on a line, so every face lies on one tile");

}  // namespace

// A wall between two floors is low in the north, and in the south it has a face. Between them lies its top.
void WallBeams::find(const Walls& walls) {
    beams_.clear();
    const auto is_top = [&](int column, int row) {
        return walls.kind(column, row) == Walls::kHigh && !walls.lies(column, row + 1) && !walls.lies(column - 1, row) && !walls.lies(column + 1, row) &&
               !walls.lies(column - 1, row + 1) && !walls.lies(column + 1, row + 1);
    };
    const auto rows_of = [&](int column, int row) {
        int rows = 0;
        while (is_top(column, row + rows)) rows++;
        return walls.kind(column, row - 1) == Walls::kLow && walls.kind(column, row + rows) == Walls::kHigh && rows * kTile <= kDeep ? rows : 0;
    };
    for (int row = 1; row < walls.height(); row++) {
        for (int column = 0; column < walls.width(); column++) {
            const int rows = rows_of(column, row), first = column;
            if (rows == 0) continue;
            while (rows_of(column + 1, row) == rows) column++;
            beams_.push_back({row, rows, find_end(walls, first, row, -1), find_end(walls, column, row, 1)});
        }
    }
}

// The faces there lean back further than a tile. A free end has one below it, and so has the wall that the beam meets.
WallBeams::Beam::End WallBeams::find_end(const Walls& walls, int column, int row, int side) {
    const int next = column + side, edge = side > 0 ? column + 1 : column;
    if (walls.kind(next, row) != Walls::kHigh) return {static_cast<double>(edge * kTile)};
    if (walls.lies(next + side, row)) return {(edge + side) * kTile - side * Walls::kAside, true, false};
    if (walls.kind(next, row - 1) == Walls::kHigh && walls.lies(column, row - 1)) return {edge * kTile + side * Walls::kAside, false, true};
    return {static_cast<double>(edge * kTile)};
}

const WallBeams::Beam* WallBeams::beam_at(int column, int row) const {
    const auto beam = std::find_if(beams_.begin(), beams_.end(), [&](const Beam& one) {
        return row >= one.row && row < one.row + one.rows && (column + 1) * kTile > one.west.at && column * kTile < one.east.at;
    });
    return beam == beams_.end() ? nullptr : &*beam;
}

// Beside a free end lies nothing but the face below that.
bool WallBeams::covers(int column, int row) const {
    const Beam* const beam = beam_at(column, row);
    return beam && (beam->west.is_free || column * kTile >= beam->west.at) && (beam->east.is_free || (column + 1) * kTile <= beam->east.at);
}

std::vector<WallBeams::Face> WallBeams::faces(int column, int row) const {
    std::vector<Face> faces;
    const Beam* const beam = beam_at(column, row);
    if (!beam) return faces;
    const double left = column * kTile, right = left + kTile, top = row * kTile, low = top + kTile;
    const double size = beam->rows * kTile / kDeep, north = beam->row * kTile, south = north + beam->rows * kTile;
    const auto add = [&](const Spot (&at)[4], double across, double down) {
        Face face{{}, across, down};
        for (int i = 0; i < 4; i++) face.at[i] = {at[i].x - left, at[i].y - top, at[i].rise, at[i].along, at[i].row};
        faces.push_back(face);
    };
    const auto west_at = [&](double in) { return std::clamp(beam->west.at + (beam->west.is_free ? in * size : 0), left, right); };
    const auto east_at = [&](double in) { return std::clamp(beam->east.at - (beam->east.is_free ? in * size : 0), left, right); };
    for (size_t i = 1; i < std::size(kLines); i++) {
        const Line &outer = kLines[i - 1], &inner = kLines[i];
        const double leans = (inner.rise - outer.rise) / (inner.in - outer.in);
        for (const bool front : {false, true}) {
            const auto line_at = [&](double in) { return front ? south - in * size : north + in * size; };
            const Line &upper = front ? inner : outer, &lower = front ? outer : inner;
            const double from = line_at(upper.in), to = line_at(lower.in);
            if (to <= top || from >= low || (west_at(upper.in) >= east_at(upper.in) && west_at(lower.in) >= east_at(lower.in))) continue;
            const auto spot = [&](double x, double y, const Line& line) { return Spot{x, y, line.rise, x - left, line.in}; };
            add({spot(west_at(upper.in), from, upper), spot(east_at(upper.in), from, upper), spot(west_at(lower.in), to, lower), spot(east_at(lower.in), to, lower)}, 0, front ? leans : -leans);
        }
        for (const int side : {-1, 1}) {
            const Beam::End& end = side < 0 ? beam->west : beam->east;
            const double outside = end.at - side * outer.in * size, inside = end.at - side * inner.in * size;
            if (!end.is_free || std::min(outside, inside) >= right || std::max(outside, inside) <= left) continue;
            // As the ones along the wall, but turned. The picture is the same again after two tiles.
            const auto spot = [&](const Line& line, bool below) {
                const double y = below ? std::min(south - line.in * size, low) : std::max(north + line.in * size, top);
                return Spot{end.at - side * line.in * size, y, line.rise, y - north - column % 2 * kTile, line.in};
            };
            const Line &west = side < 0 ? outer : inner, &east = side < 0 ? inner : outer;
            add({spot(west, false), spot(east, false), spot(west, true), spot(east, true)}, side * leans, 0);
        }
    }
    for (const int side : {-1, 1}) {
        const Beam::End& end = side < 0 ? beam->west : beam->east;
        if (!end.meets || end.at <= left || end.at > right) continue;
        const double inside = std::clamp(end.at - side * kEdge, left, right), west = std::min(inside, end.at), east = std::max(inside, end.at);
        add({{west, top, 0, 0, kOnRidge}, {east, top, 0, 1, kOnRidge}, {west, low, 0, 0, kOnRidge}, {east, low, 0, 1, kOnRidge}}, 0, 0);
    }
    return faces;
}

void paint_beam(const TilePictures& pictures, uint32_t tile, Pixels& stones) {
    constexpr int kPair = 2 * kTile, kMargin = WallStones::kMargin;
    uint32_t drawn[kPair * kTile] = {};
    uint8_t hands[kPair * kTile], maps[kPair * kTile];
    for (uint32_t i = 0; i < 2; i++) pictures.lay(tile + i, 0, 0, drawn + i * kTile, hands + i * kTile, maps + i * kTile, kPair);
    // The last row of the margin has single colours.
    for (int y = -kMargin; y < kTile + kMargin - 1; y++) {
        for (int x = -kMargin; x < WallStones::kSide + kMargin; x++) {
            const uint32_t colour = drawn[std::clamp(y, 0, kTile - 1) * kPair + (x + kPair) % kPair];
            uint8_t* const to = &stones.rgba[static_cast<size_t>(((WallStones::kLedge + y + kMargin) * stones.width + x + kMargin) * 4)];
            for (int i = 0; i < 4; i++) to[i] = static_cast<uint8_t>(colour >> 8 * i);
        }
    }
}

}  // namespace beyond
