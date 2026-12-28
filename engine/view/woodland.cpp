#include "view/woodland.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/growth.h"
#include "view/matter.h"
#include "view/pieces.h"
#include "view/plants.h"

namespace beyond {

namespace {

constexpr float kFar = GroundForm::Land::kFar;  // from everything

float smooth(float from, float to, float x) {
    const float part = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// From -1 to 1. Places in the engine's room, so that one room goes on where the other ends.
float wave(const NoiseField& noise, double x, double y, double size) { return static_cast<float>(noise.at(x / size + 64, y / size + 64)) * 2 - 1; }

}  // namespace

Woodland::Woodland(const CellGrid& grid, const Props& props, const RoomTiles& tiles)
    : grid_(grid), props_(props), broad_(64, 64, 940), uneven_(64, 64, 941), long_(64, 64, 942), short_(64, 64, 943) {
    find_lawn(tiles);
}

bool Woodland::step() {
    constexpr int kAtOnce = 24;
    const int stage = stage_++;
    if (stage == 0) {
        read_ground();
        find_trunks();
        return true;
    }
    if (stage == 1 || stage == 2) {
        measure(stage == 1 ? to_other_ : to_shut_);
        return true;
    }
    if (stage == 3) {
        round_off();
        return true;
    }
    const int parts = (land_.rows + kAtOnce - 1) / kAtOnce, part = stage - 4;
    if (part == parts) {
        fill_islands();
        return true;
    }
    if (part > 2 * parts) {
        if (!land_.edges.empty()) return false;
        find_edges();
        return true;
    }
    const int first = (part < parts ? part : part - parts - 1) * kAtOnce;
    for (int row = first; row < std::min(first + kAtOnce, land_.rows); row++) part < parts ? tread(row) : shape(row);
    return true;
}

// Most of a lawn are a few kinds of tiles, which take turns. The others show stones or edges.
void Woodland::find_lawn(const RoomTiles& tiles) {
    const int count = props_.width * props_.height;
    lawns_.assign(static_cast<size_t>(count), kNoLawn);
    const auto tile_at = [&](int at) -> uint32_t {
        const int column = at % props_.width, row = at / props_.width;
        const bool is_grass = !grid_.matters.empty() && grid_.matters[grid_.cells.size() * CellGrid::kUpper + grid_.at(column + kRim, row + kRim)] == Matter::kGrass;
        return is_grass ? tiles.at(RoomTiles::kFloor, column, row) : 0;
    };
    const auto lawn_at = [&](int at) {
        const int column = at % props_.width, row = at / props_.width;
        const bool stands = props_.cell(Props::kUpper, column, row).prop.shape != Prop::kFlat;
        const uint32_t grows = tiles.at(RoomTiles::kWater, column, row), other = tiles.at(RoomTiles::kWalls, column, row) | tiles.at(RoomTiles::kDecor, column, row);
        return ground_below(grows) || (other && !stands) ? kNoLawn : grows || other || stands ? kBelow : kBare;
    };
    std::vector<uint32_t> all;
    for (int at = 0; at < count; at++) {
        if (const uint32_t tile = tile_at(at); tile && lawn_at(at) == kBare) all.push_back(tile);
    }
    std::sort(all.begin(), all.end());
    const auto many = [&](uint32_t tile) {
        const auto [from, to] = std::equal_range(all.begin(), all.end(), tile);
        return to - from;
    };
    ptrdiff_t most = 0;
    for (size_t at = 0; at < all.size(); at += static_cast<size_t>(many(all[at]))) most = std::max(most, many(all[at]));
    for (int at = 0; at < count; at++) {
        if (const uint32_t tile = tile_at(at); tile && many(tile) * 2 > most) lawns_[static_cast<size_t>(at)] = lawn_at(at);
    }
}

void Woodland::read_ground() {
    constexpr int kStep = GroundForm::Land::kStep;
    land_.columns = props_.width * kTile / kStep + 1;
    land_.rows = props_.height * kTile / kStep + 1;
    const size_t count = static_cast<size_t>(land_.columns * land_.rows);
    land_.points.assign(count, {});
    grounds_.assign(count, kShut);
    to_other_.assign(count, kFar);
    to_shut_.assign(count, kFar);
    for (int row = 0; row < land_.rows; row++) {
        for (int column = 0; column < land_.columns; column++) {
            const int across = std::min(column * kStep / kTile, props_.width - 1), down = std::min(row * kStep / kTile, props_.height - 1);
            const size_t cell = grid_.at(across + kRim, down + kRim);
            const uint8_t matter = grid_.matters.empty() ? uint8_t{Matter::kNone} : grid_.matters[grid_.cells.size() * CellGrid::kUpper + cell];
            if (!(grid_.cells[cell] & kCellCover) || (grid_.cells[cell] & (kCellWall | kCellWay | kCellWater)) || (matter != Matter::kGrass && matter != Matter::kEarth)) {
                to_shut_[at(column, row)] = 0;
                continue;
            }
            const GrowthLine* const line = line_of(props_.cell(Props::kUpper, across, down).grows);
            const bool is_lawn = line ? line->has_grass(column * kStep - across * kTile, row * kStep - down * kTile) : matter == Matter::kGrass;
            grounds_[at(column, row)] = is_lawn ? kLawn : kWay;
        }
    }
    for (int row = 0; row < land_.rows; row++) {
        for (int column = 0; column < land_.columns; column++) {
            const Ground own = grounds_[at(column, row)];
            const auto differs = [&](int x, int y) {
                const Ground other = x >= 0 && y >= 0 && x < land_.columns && y < land_.rows ? grounds_[at(x, y)] : kShut;
                return own != kShut && other != kShut && own != other;
            };
            if (differs(column - 1, row) || differs(column + 1, row) || differs(column, row - 1) || differs(column, row + 1)) to_other_[at(column, row)] = kStep / 2.0f;
        }
    }
}

// As PropBuilder finds them, but only where they stand
void Woodland::find_trunks() {
    for (int plane = 0; plane < Props::kPlanes; plane++) {
        for (int row = 0; row < props_.height; row++) {
            for (int column = 0; column < props_.width; column++) {
                const Prop& prop = props_.cell(plane, column, row).prop;
                if (prop.shape != Prop::kStand || !prop.piece) continue;
                const Piece& piece = kPieceTable[prop.piece - 1];
                const Tree* const tree = find_tree(piece.left, piece.top);
                if (!tree || tree->trunk <= 0) continue;
                const Trunk trunk{static_cast<float>((column - prop.at % piece.width) * kTile + tree->middle), static_cast<float>((row - prop.at / piece.width + piece.height) * kTile - tree->stands)};
                if (std::none_of(trunks_.begin(), trunks_.end(), [&](const Trunk& other) { return other.x == trunk.x && other.y == trunk.y; })) trunks_.push_back(trunk);
            }
        }
    }
}

// The way from point to point, there and back again over all of them
void Woodland::measure(std::vector<float>& far) const {
    constexpr float kStraight = GroundForm::Land::kStep, kAcross = kStraight * 1.4142f;
    const int columns = land_.columns, rows = land_.rows;
    const auto pass = [&](int column, int row, int way) {
        float& here = far[at(column, row)];
        const auto from = [&](int across, int down, float length) {
            const int x = column + across * way, y = row + down * way;
            if (x >= 0 && y >= 0 && x < columns && y < rows) here = std::min(here, far[at(x, y)] + length);
        };
        from(-1, 0, kStraight);
        from(0, -1, kStraight);
        from(-1, -1, kAcross);
        from(1, -1, kAcross);
    };
    for (int one = 0; one < columns * rows; one++) pass(one % columns, one / columns, 1);
    for (int one = columns * rows; one-- > 0;) pass(one % columns, one / columns, -1);
}

// How far a point is from the edge of the way as the game has it. On the way below 0
float Woodland::from_tiles(int column, int row) const {
    const size_t there = at(std::clamp(column, 0, land_.columns - 1), std::clamp(row, 0, land_.rows - 1));
    return grounds_[there] == kWay ? -to_other_[there] : to_other_[there];
}

// Its corners are those of tiles, and nobody walks around corners. Its straight edges stay where they are.
void Woodland::round_off() {
    constexpr float kReach = 14;
    constexpr int kTimes = 5;
    const int columns = land_.columns, rows = land_.rows;
    round_.resize(land_.points.size());
    for (int one = 0; one < columns * rows; one++) round_[static_cast<size_t>(one)] = std::clamp(from_tiles(one % columns, one / columns), -kReach, kReach);
    std::vector<float> line(static_cast<size_t>(std::max(columns, rows)));
    const auto soften = [&](size_t first, size_t next, int count) {
        for (int i = 0; i < count; i++) line[static_cast<size_t>(i)] = round_[first + static_cast<size_t>(i) * next];
        for (int i = 0; i < count; i++) {
            const float before = line[static_cast<size_t>(std::max(i - 1, 0))], after = line[static_cast<size_t>(std::min(i + 1, count - 1))];
            round_[first + static_cast<size_t>(i) * next] = 0.25f * (before + 2 * line[static_cast<size_t>(i)] + after);
        }
    };
    for (int time = 0; time < kTimes; time++) {
        for (int row = 0; row < rows; row++) soften(at(0, row), 1, columns);
        for (int column = 0; column < columns; column++) soften(at(column, 0), static_cast<size_t>(columns), rows);
    }
    for (int one = 0; one < columns * rows; one++) round_[static_cast<size_t>(one)] -= std::clamp(from_tiles(one % columns, one / columns), -kReach, kReach);
}

// The way gets broader here and narrower there. People, and the water that runs down on it, have made most of its bends. At its end a room does not know
// what stands in the next one, so there only those are left in which both agree.
void Woodland::tread(int row) {
    constexpr float kStep = GroundForm::Land::kStep;
    constexpr float kLong = 0.62f, kBroader = 30, kNarrower = 20;  // The first: which part of it is in long bends
    constexpr float kMostBroad = 14, kMostNarrow = 10;             // than its tiles
    constexpr float kRipple = 5, kFrays = 1.5f, kSways = 4.5f, kSwaysFor = 8.5f, kWanders = 9, kWandersFor = 13;  // Nowhere is it straight for long.
    constexpr float kAside = 4;                                    // They make it broader rather than narrower, or it would seem to end where it is narrow.
    constexpr float kAllBroader = 14, kAllNarrower = 7;            // With all of these together
    const float wide = static_cast<float>(props_.width * kTile), tall = static_cast<float>(props_.height * kTile), y = static_cast<float>(row) * kStep;
    const auto softly = [](float by, float most) { return by / (1 + std::fabs(by) / most); };
    for (int column = 0; column < land_.columns; column++) {
        const size_t here = at(column, row);
        GroundForm::Land::Point& point = land_.points[here];
        const float far = from_tiles(column, row), x = static_cast<float>(column) * kStep;
        point.lawn = far;
        if (grounds_[here] == kShut || std::fabs(far) >= kFar) continue;
        const double room_x = props_.x + x, room_y = props_.y + y;
        const float inside = smooth(0, 26, std::min({x, wide - x, y, tall - y})), free = smooth(2, 16, to_shut_[here]);
        const float bend = kLong * wave(long_, room_x, room_y, 37) + (1 - kLong) * wave(short_, room_x, room_y, 14);
        const float turn = static_cast<float>(0.8 * room_x + room_y) / kSwaysFor + 2.4f * wave(long_, room_x + 500, room_y + 200, 61);
        const float slow = static_cast<float>(room_y - 0.6 * room_x) / kWandersFor + 2.0f * wave(long_, room_x + 900, room_y + 700, 90);
        const float ripples = kRipple * wave(uneven_, room_x + 300, room_y + 300, 20) + kFrays * wave(uneven_, room_x + 700, room_y + 100, 8);
        const float sways = ripples + kSways * std::sin(turn) + kWanders * std::sin(slow) - kAside;
        const float by = (round_[here] + (bend > 0 ? softly(bend * kNarrower, kMostNarrow) : softly(bend * kBroader, kMostBroad)) * free) * inside + sways * (1 - (1 - free) * inside);
        const float most = by > 0 ? kAllNarrower : kAllBroader;
        point.lawn += most * std::tanh(by / most);
    }
}

// Where an edge has wandered so far that a bit of mud is left alone in the grass, it would be taken for a stone. What the game has there stays, and what
// goes on in the next room.
void Woodland::fill_islands() {
    constexpr float kGrown = 2;
    const int columns = land_.columns, rows = land_.rows;
    std::vector<uint8_t> is_known(land_.points.size());
    std::vector<int> island;
    for (int from = 0; from < columns * rows; from++) {
        bool stays = false;
        island.clear();
        const auto add = [&](int column, int row) {
            const size_t here = at(column, row);
            if (is_known[here] || land_.points[here].lawn >= 0) return;
            is_known[here] = 1;
            stays = stays || grounds_[here] == kWay || column == 0 || row == 0 || column == columns - 1 || row == rows - 1;
            island.push_back(static_cast<int>(here));
        };
        add(from % columns, from / columns);
        for (size_t i = 0; i < island.size(); i++) {
            const int column = island[i] % columns, row = island[i] / columns;
            if (column > 0) add(column - 1, row);
            if (row > 0) add(column, row - 1);
            if (column + 1 < columns) add(column + 1, row);
            if (row + 1 < rows) add(column, row + 1);
        }
        if (stays) continue;
        for (const int one : island) land_.points[static_cast<size_t>(one)].lawn = kGrown;
    }
}

void Woodland::shape(int row) {
    constexpr float kStep = GroundForm::Land::kStep;
    constexpr float kEdge = 1.3f, kHump = 3.4f, kRise = 1.7f;  // how high the meadow lies over the way, its humps over that, and trunks
    constexpr float kHollow = 0.24f, kBelowTree = 0.26f;       // how much of the light does not get there
    const float wide = static_cast<float>(props_.width * kTile), tall = static_cast<float>(props_.height * kTile), y = static_cast<float>(row) * kStep;
    for (int column = 0; column < land_.columns; column++) {
        const size_t here = at(column, row);
        const float x = static_cast<float>(column) * kStep, ends = smooth(0, 26, std::min({x, wide - x, y, tall - y})), free = smooth(3, 24, to_shut_[here]) * ends;
        const double room_x = props_.x + x, room_y = props_.y + y;
        const float hump = 0.5f + 0.5f * wave(broad_, room_x, room_y, 58) + 0.22f * wave(uneven_, room_x, room_y, 23);
        float near = kFar;
        for (const Trunk& trunk : trunks_) near = std::min(near, std::hypot(x - trunk.x, (y - trunk.y) * 1.15f));
        GroundForm::Land::Point& point = land_.points[here];
        const float below = 1 - smooth(14, 58, near), over_way = smooth(0, 22, point.lawn);
        point.high = std::max((over_way * (kEdge + kHump * std::max(hump, 0.0f)) + kRise * (1 - smooth(10, 34, near)) * smooth(0, 8, point.lawn)) * free, 0.0f);
        point.open = 1 - (kHollow * over_way * (1 - smooth(0.12f, 0.62f, hump)) + kBelowTree * below) * ends;
    }
}

// Where that way ends now, and wherever the picture of a tile shows its edge or the other ground. The mud goes on below all of them, so their grass and
// that of all tiles around them is that of one with nothing but grass on all sides, if there is any.
void Woodland::find_edges() {
    using Edge = GroundForm::Land::Edge;
    constexpr int kPieces = kTile / GroundForm::Land::kStep;
    constexpr float kFrayed = 6;    // so far from its edge there still is some of both
    constexpr int kPattern = 4;     // The surface of grass comes again after so many tiles (skin_store.h). It goes on from tile to tile if all come from there.
    constexpr int kWorse = 1000;
    const int count = props_.width * props_.height;
    land_.edges.assign(static_cast<size_t>(count), {});
    for (int tile = 0; tile < count; tile++) {
        const int column = tile % props_.width, row = tile / props_.width;
        bool is_here = line_of(props_.cell(Props::kUpper, column, row).grows) != nullptr, is_shut = false;
        for (int i = 0; i < (kPieces + 1) * (kPieces + 1); i++) {
            const size_t there = at(column * kPieces + i % (kPieces + 1), row * kPieces + i / (kPieces + 1));
            const float lawn = land_.points[there].lawn;
            is_here = is_here || std::fabs(lawn) < kFrayed || (grounds_[there] == kWay && lawn > 0) || (grounds_[there] == kLawn && lawn < 0);
            is_shut = is_shut || std::fabs(lawn) >= kFar;
        }
        land_.edges[static_cast<size_t>(tile)].has_mud = is_here && !is_shut;
    }
    std::vector<uint8_t> is_near(static_cast<size_t>(count));  // that is one of them, or lies beside one
    for (int tile = 0; tile < count; tile++) {
        uint8_t& near = is_near[static_cast<size_t>(tile)];
        for (int i = 0; i < 9 && !near; i++) near = land_.edge(tile % props_.width + i % 3 - 1, tile / props_.width + i / 3 - 1).has_mud;
    }
    for (int tile = 0; tile < count; tile++) {
        Edge& edge = land_.edges[static_cast<size_t>(tile)];
        if (!edge.has_mud && !(is_near[static_cast<size_t>(tile)] && lawns_[static_cast<size_t>(tile)] != kNoLawn)) continue;
        const int column = tile % props_.width, row = tile / props_.width;
        int nearest = 3 * kWorse;
        for (const int each : {kPattern, 1}) {  // Nearly always one of the first few will do.
            for (int y = -Edge::kMost; y <= Edge::kMost; y += each) {
                for (int x = -Edge::kMost; x <= Edge::kMost; x += each) {
                    if (column + x < 0 || row + y < 0 || column + x >= props_.width || row + y >= props_.height || (x == 0 && y == 0)) continue;
                    const size_t there = static_cast<size_t>((row + y) * props_.width + column + x);
                    const int far = x * x + y * y + (x % kPattern || y % kPattern ? kWorse : 0) + (is_near[there] ? kWorse + kWorse / 2 : 0);
                    if (lawns_[there] != kBare || land_.edges[there].has_mud || far >= nearest) continue;
                    nearest = far;
                    edge.lawn_x = static_cast<int8_t>(x);
                    edge.lawn_y = static_cast<int8_t>(y);
                }
            }
            if (nearest < kWorse) break;
        }
        if (!edge.is_here()) edge = {};  // There is no grass anywhere around.
    }
}

void Woodland::lay_way(const GroundForm::Land& land, GroundPlan& ground, bool to_gate) {
    if (land.empty() || ground.empty()) return;
    const size_t stride = static_cast<size_t>(ground.width()), tiles = static_cast<size_t>(ground.columns * ground.rows);
    const auto column_of = [&](size_t tile) { return static_cast<int>(tile) % ground.columns; };
    const auto row_of = [&](size_t tile) { return static_cast<int>(tile) / ground.columns; };
    const auto corner = [&](size_t tile) { return static_cast<size_t>(row_of(tile) * kTile) * stride + static_cast<size_t>(column_of(tile) * kTile); };
    // One that shows nothing else
    size_t from = 0;
    while (from < tiles && !(ground.bare[from] && ground.grounds[corner(from)] == GroundStyle::kTrodden)) from++;
    if (from == tiles) return;
    for (size_t to = 0; to < tiles; to++) {
        if (!land.edge(column_of(to), row_of(to)).has_mud) continue;
        for (size_t line = 0; line < kTile * stride; line += stride) {
            std::copy_n(&ground.drawn[corner(from) + line], kTile, &ground.drawn[corner(to) + line]);
            std::copy_n(&ground.grounds[corner(from) + line], kTile, &ground.grounds[corner(to) + line]);
        }
        ground.bare[to] = ground.most[to] = 1;
    }
    constexpr float kNear = 40;  // nothing on the ground wants to know more
    ground.trodden.resize(land.points.size());
    std::transform(land.points.begin(), land.points.end(), ground.trodden.begin(), [&](const GroundForm::Land::Point& point) { return std::clamp(-point.lawn, -kNear, kNear); });
    if (to_gate) lay_slabs(ground);
}

// The last few of a way that somebody has paved once: at its northern end, where grass has grown over the next ones.
void Woodland::lay_slabs(GroundPlan& ground) {
    constexpr int kStep = GroundForm::Land::kStep, kCorners = 8;
    constexpr float kIn = 5;  // so far from its edge the way is one
    constexpr struct {
        float aside, down, wide, high;  // from that end of the way, and half as large as it is
    } kSlabs[] = {{-1, -3, 8.6f, 5.2f}, {5, 9.5f, 7.4f, 4.6f}, {-6, 20, 8.0f, 5.4f}};
    const int columns = ground.columns * kTile / kStep + 1, rows = ground.rows * kTile / kStep + 1;
    for (int row = 0; row < rows; row++) {
        float sum = 0, count = 0;
        for (int column = 0; column < columns; column++) {
            if (ground.trodden[static_cast<size_t>(row * columns + column)] < kIn) continue;
            sum += static_cast<float>(column * kStep);
            count++;
        }
        if (count == 0) continue;
        for (const auto& slab : kSlabs) {
            GroundPlan::Stone stone;
            stone.x = sum / count + slab.aside;
            stone.y = static_cast<float>(row * kStep) + slab.down;
            stone.ground = GroundStyle::kSunken;
            stone.corners = kCorners;
            for (int i = 0; i < kCorners; i++) {
                const double uneven = chance(static_cast<int>(stone.x), static_cast<int>(stone.y), i), turn = (i + 0.7 * uneven) * 2 * 3.14159265 / kCorners;
                const float far = 0.88f + 0.24f * static_cast<float>(chance(static_cast<int>(stone.x), static_cast<int>(stone.y), i + kCorners));
                stone.corner_x[i] = stone.x + slab.wide * far * static_cast<float>(std::cos(turn));
                stone.corner_y[i] = stone.y + slab.high * far * static_cast<float>(std::sin(turn));
            }
            ground.stones.push_back(stone);
        }
        return;
    }
}

}  // namespace beyond
