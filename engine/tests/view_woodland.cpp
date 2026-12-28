// The ground of the forest (view/woodland.h): the edges of its way, which wander beside the tiles, what the tiles there show, and what is painted below
// them.
#include <algorithm>
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/ground_fields.h"
#include "view/ground_painter.h"
#include "view/matter.h"
#include "view/woodland.h"

using namespace beyond;

namespace {

constexpr int kWide = 30, kHigh = 40;               // tiles of the room
constexpr uint32_t kTurf = 100, kMud = 200, kStone = 201;
constexpr int kStep = GroundForm::Land::kStep;

// A way that comes from the south, 6 tiles wide, and gets twice as broad in the middle of the room
bool is_way(int column, int row) { return row >= 20 ? column >= 12 && column < 18 : row >= 10 && column >= 6 && column < 18; }
// It goes on to the south through the next room.
constexpr int kNext = kHigh;

struct Room {
    std::vector<uint32_t> floor = std::vector<uint32_t>(size_t{kWide} * kHigh, kTurf), way = std::vector<uint32_t>(size_t{kWide} * kHigh);
    CellGrid grid;
    Props props;
    RoomTiles tiles;

    explicit Room(int first = 0, double left = 0) {
        props.x = left;
        props.y = first * kTile;
        grid.width = kWide + 2 * kRim;
        grid.height = kHigh + 2 * kRim;
        grid.cells.assign(static_cast<size_t>(grid.width * grid.height), kCellCover);
        grid.matters.assign(grid.cells.size() * CellGrid::kStoreys, Matter::kGrass);
        props.width = kWide;
        props.height = kHigh;
        props.cells.assign(static_cast<size_t>(kWide * kHigh * Props::kPlanes), {});
        for (int row = 0; row < kHigh; row++) {
            for (int column = 0; column < kWide; column++) {
                floor[static_cast<size_t>(row * kWide + column)] += static_cast<uint32_t>(column % 2 + row % 2 * 2);  // four kinds take turns
                if (!is_way(column, first + row)) continue;
                way[static_cast<size_t>(row * kWide + column)] = (column + 3 * row) % 7 == 0 ? kStone : kMud;
                grid.matters[grid.cells.size() * CellGrid::kUpper + grid.at(column + kRim, row + kRim)] = Matter::kEarth;
            }
        }
        tiles.maps[RoomTiles::kFloor] = {floor.data(), kWide, kHigh};
        tiles.maps[RoomTiles::kWater] = {way.data(), kWide, kHigh};
        tiles.columns = kWide;
        tiles.rows = kHigh;
    }
    GroundForm::Land shape() const {
        Woodland woodland(grid, props, tiles);
        while (woodland.step()) {
        }
        return woodland.take();
    }
};

// How far a place is from the edge of the tiles, below 0 on the way
float from_tiles(float x, float y) {
    float nearest = 1000;
    const bool own = is_way(static_cast<int>(std::floor(x / kTile)), static_cast<int>(std::floor(y / kTile)));
    for (int row = -1; row <= kHigh; row++) {
        for (int column = -1; column <= kWide; column++) {
            if (is_way(column, std::min(row, kHigh - 1)) == own) continue;
            const float left = static_cast<float>(column * kTile), top = static_cast<float>(row * kTile);
            nearest = std::min(nearest, std::hypot(x - std::clamp(x, left, left + kTile), y - std::clamp(y, top, top + kTile)));
        }
    }
    return own ? -nearest : nearest;
}

void test_way(const GroundForm::Land& land) {
    float furthest = 0, least = 1000, most = -1000;
    bool is_low = true;
    for (int row = 0; row < land.rows; row++) {
        for (int column = 0; column < land.columns; column++) {
            const GroundForm::Land::Point& point = land.point(column, row);
            const float x = static_cast<float>(column * kStep), y = static_cast<float>(row * kStep), tiles = from_tiles(x + 0.01f, y + 0.01f);
            if (point.lawn <= 0) is_low = is_low && point.high == 0;
            if (std::fabs(tiles) > 24) continue;
            if ((point.lawn > 0) != (tiles > 0)) furthest = std::max(furthest, std::fabs(tiles));
            if (row > 4 && row < land.rows - 8) least = std::min(least, point.lawn - tiles), most = std::max(most, point.lawn - tiles);
        }
    }
    check(furthest > 3 && furthest < 16, "its edge lies beside that of the tiles, but never far");
    check(least < -4 && most > 3, "in places it is broader than they are, and in others narrower");
    check(is_low, "and it lies lower than all grass");
}

// Whoever stands at the end of a room sees both.
void test_next_room(const GroundForm::Land& land, const GroundForm::Land& next) {
    float apart = 0, straight = 0, longest = 0;
    for (int column = 0; column < land.columns; column++) {
        const float here = land.point(column, land.rows - 1).lawn, there = next.point(column, 0).lawn;
        if (std::fabs(here) < 10) apart = std::max(apart, std::fabs(here - there));
    }
    // Where its western edge is, from row to row
    float last = -1;
    for (int row = 2 * land.rows / 3; row < land.rows + next.rows / 3; row++) {
        const GroundForm::Land& in = row < land.rows ? land : next;
        const int at = row < land.rows ? row : row - land.rows + 1;
        float edge = 0;
        for (int x = 40; x < 130; x++) edge += in.at(x, at * kStep).lawn > 0 ? 1.0f : 0.0f;
        straight = std::fabs(edge - last) < 0.5f ? straight + kStep : 0;
        longest = std::max(longest, straight);
        last = edge;
    }
    check(apart < 0.6f, "where the room ends the next one goes on with the same edge");
    check(longest < 13, "which is nowhere straight for long, there neither");
}

// The corner of a tile is one of the way as well, or of the grass. Its edge wanders everywhere in another way, so this looks at the same room at many places.
void test_corners() {
    constexpr int kRooms = 24;
    float outer = 0, inner = 0;
    for (int i = 0; i < kRooms; i++) {
        const GroundForm::Land land = Room(0, 173 * i).shape();
        const auto lawn = [&](int column, int row) { return land.at(column * kTile, row * kTile).lawn / kRooms; };
        // Around the corner of the broad part: a circle has less of what lies outside of it than of what lies inside.
        outer += (lawn(6, 10) + lawn(6, 20)) / 2;
        inner += lawn(12, 20);
    }
    check(outer - inner > 3, "mud does not get into the corners of its tiles, and grass not into those of its own");
}

// A bit of mud that lies alone in the grass looks like a stone.
void test_islands() {
    bool is_one = true;
    for (int i = 0; i < 24; i++) {
        const GroundForm::Land land = Room(0, 131 * i).shape();
        std::vector<int> reached;
        std::vector<bool> is_mud(land.points.size());
        for (size_t at = 0; at < is_mud.size(); at++) is_mud[at] = land.points[at].lawn < 0;
        const auto take = [&](int column, int row) {
            const int at = row * land.columns + column;
            if (column < 0 || row < 0 || column >= land.columns || row >= land.rows || !is_mud[static_cast<size_t>(at)]) return;
            is_mud[static_cast<size_t>(at)] = false;
            reached.push_back(at);
        };
        take(15 * kTile / kStep, 30 * kTile / kStep);
        for (size_t at = 0; at < reached.size(); at++) {
            const int column = reached[at] % land.columns, row = reached[at] / land.columns;
            take(column - 1, row), take(column + 1, row), take(column, row - 1), take(column, row + 1);
        }
        is_one = is_one && reached.size() > 1000 && std::none_of(is_mud.begin(), is_mud.end(), [](bool left) { return left; });
    }
    check(is_one, "all of the way hangs together");
}

void test_pictures(const GroundForm::Land& land, const Room& room) {
    using Edge = GroundForm::Land::Edge;
    int edges = 0, around = 0, goes_on = 0;
    bool shows_grass = true, is_everywhere = true, is_around = true;
    const auto is_plain_lawn = [&](int column, int row) { return column >= 0 && row >= 0 && column < kWide && row < kHigh && !is_way(column, row) && !land.edge(column, row).is_here(); };
    for (int row = 0; row < kHigh; row++) {
        for (int column = 0; column < kWide; column++) {
            const Edge edge = land.edge(column, row);
            const float lawn = land.at((column + 0.5) * kTile, (row + 0.5) * kTile).lawn;
            if ((lawn > 0) == is_way(column, row)) is_everywhere = is_everywhere && edge.is_here() && edge.has_mud;
            bool is_beside = false;
            for (int i = 0; i < 9; i++) is_beside = is_beside || land.edge(column + i % 3 - 1, row + i / 3 - 1).has_mud;
            is_around = is_around && edge.is_here() == (edge.has_mud || (is_beside && !is_way(column, row)));
            if (!edge.is_here()) continue;
            (edge.has_mud ? edges : around)++;
            shows_grass = shows_grass && is_plain_lawn(column + edge.lawn_x, row + edge.lawn_y) && room.way[static_cast<size_t>((row + edge.lawn_y) * kWide + column + edge.lawn_x)] == 0;
            goes_on += edge.lawn_x % 4 == 0 && edge.lawn_y % 4 == 0;
        }
    }
    check(edges > 40 && edges < 400 && around > 40 && around < 200, "the tiles along its edge show the grass of others,");
    check(is_around, "and so does the lawn around them, but not the way,");
    check(is_everywhere, "and all that lie on its other side now,");
    check(shows_grass, "that are none of them,");
    check(goes_on > (edges + around) * 98 / 100, "and nearly always lie where the pattern of their surface comes again");
    check(!land.edge(-1, 5).is_here() && !land.edge(5, kHigh).is_here(), "beside the room there is none");
}

// The mud goes on below them, and its tracks run along the new edge.
void test_mud(const GroundForm::Land& land) {
    constexpr uint32_t kBrown = 0xff103050, kGreen = 0xff208030;
    GroundPlan ground;
    ground.columns = kWide;
    ground.rows = kHigh;
    ground.drawn.assign(static_cast<size_t>(ground.width() * ground.height()), kGreen);
    ground.grounds.assign(ground.drawn.size(), GroundStyle::kNothing);
    ground.bare.assign(size_t{kWide} * kHigh, 0);
    ground.most = ground.bare;
    ground.kinds[GroundStyle::kTrodden].is_there = true;
    ground.walls.assign(static_cast<size_t>((kWide + 2) * (kHigh + 2)), 0);
    ground.ways = ground.walls;
    const auto at = [&](int x, int y) { return static_cast<size_t>(y * ground.width() + x); };
    for (int y = 0; y < ground.height(); y++) {
        for (int x = 0; x < ground.width(); x++) {
            if (!is_way(x / kTile, y / kTile) || (x % kTile < 2 && !is_way(x / kTile - 1, y / kTile))) continue;
            ground.drawn[at(x, y)] = kBrown;
            ground.grounds[at(x, y)] = GroundStyle::kTrodden;
        }
    }
    for (int i = 0; i < kWide * kHigh; i++) ground.bare[static_cast<size_t>(i)] = ground.most[static_cast<size_t>(i)] = is_way(i % kWide, i / kWide) && is_way(i % kWide - 1, i / kWide);
    GroundPlan nothing;
    Woodland::lay_way(land, nothing);
    check(nothing.empty() && nothing.trodden.empty(), "a floor without any ground stays as it is");
    const GroundPlan before = ground;
    Woodland::lay_way(land, ground);
    bool is_below = true, is_same = true;
    for (int i = 0; i < kWide * kHigh; i++) {
        const int column = i % kWide, row = i / kWide;
        const bool has_mud = land.edge(column, row).has_mud;
        const size_t tile = static_cast<size_t>(i);
        if (has_mud) is_below = is_below && ground.bare[tile] && ground.most[tile];
        else is_same = is_same && ground.bare[tile] == before.bare[tile] && ground.most[tile] == before.most[tile];
        for (int pixel = 0; pixel < kTile * kTile; pixel++) {
            const size_t there = at(column * kTile + pixel % kTile, row * kTile + pixel / kTile);
            if (has_mud) is_below = is_below && ground.drawn[there] == kBrown && ground.grounds[there] == GroundStyle::kTrodden;
            else is_same = is_same && ground.drawn[there] == before.drawn[there] && ground.grounds[there] == before.grounds[there];
        }
    }
    check(is_below, "there is mud below all of these tiles,");
    check(is_same, "and the others stay as they are");
    check(ground.stones.empty(), "nobody has paved it,");
    GroundPlan paved = before;
    Woodland::lay_way(land, paved, true);
    const bool all_there = std::all_of(paved.stones.begin(), paved.stones.end(), [&](const GroundPlan::Stone& stone) {
        const float lawn = land.at(static_cast<double>(stone.x), static_cast<double>(stone.y)).lawn;
        return stone.ground == GroundStyle::kSunken && lawn < 6 && std::fabs(stone.y - 80) < 40;
    });
    check(!paved.stones.empty() && paved.stones.size() < 5 && all_there, "but where it leads to a gate a few slabs lie at its end");
    constexpr int kFine = 2;
    GroundFields fields(ground, kFine);
    while (fields.step()) {
    }
    float most = 0;
    for (int y = 90; y < 250; y += 7) {
        fields.find_row(y * kFine, 0, kWide);
        for (int x = 40; x < 160; x += 3) {
            GroundPlace here;
            here.x = x * kFine;
            fields.put(here);
            const float lawn = land.at(x + 0.25, y + 0.25).lawn;
            if (std::fabs(lawn) < 30) most = std::max(most, std::fabs(here.path + lawn));
        }
    }
    check(most < 0.1f, "its painter knows how far the new edge is");
    // In the lighter qualities the light on it is in the brightness of its skin, and that of the last tiles lies on grass.
    const Grit grit;
    GroundPainter painter(ground, grit, kFine, true);
    while (painter.step()) {
    }
    const GroundSkin skin = painter.take_skin();
    const auto has_mud = [&](int x, int y) { return land.edge(x >= 0 ? x / kTile : -1, y >= 0 ? y / kTile : -1).has_mud || ground.ground(x, y) == GroundStyle::kTrodden; };
    double ends = 0, inside = 0;
    int last = 0, others = 0;
    for (int y = 0; y < ground.height(); y++) {
        for (int x = 0; x < ground.width(); x++) {
            if (!has_mud(x, y)) continue;
            const bool to_left = !has_mud(x - 1, y), to_right = !has_mud(x + 1, y), up = !has_mud(x, y - 1), down = !has_mud(x, y + 1);
            for (int i = 0; i < kFine * kFine; i++) {
                const bool is_last = (to_left && i % kFine == 0) || (to_right && i % kFine == kFine - 1) || (up && i / kFine == 0) || (down && i / kFine == kFine - 1);
                const double away = std::abs(static_cast<int>(skin.small[static_cast<size_t>((y * kFine + i / kFine) * skin.width + x * kFine + i % kFine)] >> 5 & 63) - 32);
                (is_last ? ends : inside) += away;
                (is_last ? last : others)++;
            }
        }
    }
    check(last > 400 && ends / last < inside / others + 0.5, "and nobody sees a line where that tile ends which has it below its grass");
}

}  // namespace

int main() {
    const Room room;
    const GroundForm::Land land = room.shape(), again = room.shape();
    test_way(land);
    test_next_room(land, Room(kNext).shape());
    test_mud(land);
    test_corners();
    test_islands();
    test_pictures(land, room);
    bool same = land.points.size() == again.points.size();
    for (size_t i = 0; same && i < land.points.size(); i++) same = land.points[i].lawn == again.points[i].lawn && land.points[i].high == again.points[i].high;
    check(same, "the same room always has the same ground");
    return result();
}
