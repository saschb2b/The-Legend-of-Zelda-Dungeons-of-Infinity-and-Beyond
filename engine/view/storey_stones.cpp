// What a storey lays with the stones of the walls below it (wall_courses.h). They come out as bodies of one colour each, because no drawing is up there.
#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/solids.h"
#include "view/storey_mason.h"
#include "view/wall_courses.h"

namespace beyond {

// The courses are built as if they were part of a wall below, and then made as large as they shall be.
void StoreyMason::stones(const Stones& row, double from, double to) const {
    using Way = WallCourses::Way;
    using End = WallCourses::End;
    const bool north = is_north(), west = run_.side == WallFrame::kWest;
    const double size = row.size, out = north || west ? 1 : -1;
    const auto end_of = [](double corner) { return End{corner > 0 ? End::kInner : corner < 0 ? End::kOuter : End::kUpright}; };
    WallCourses::Run wall;
    wall.way = north ? Way::kSouth : west ? Way::kEast : Way::kWest;
    wall.line = (run_.at + out * row.out) / size;
    wall.from = (run_.from + run_.begins * row.out) / size;
    wall.to = (run_.to - run_.ends * row.out) / size;
    wall.first = end_of(run_.begins);
    wall.last = end_of(run_.ends);
    wall.base = (crown_ + row.foot) / size;
    wall.high = row.high / size;
    wall.lean = wall.other = row.lean / size;
    wall.own = &row.style;

    CellGrid grid;
    grid.wall_kind = site_.kind;
    std::vector<Corner> made;
    WallCourses(grid).add_all(wall, std::min(from, to) / size, std::max(from, to) / size, made);
    for (size_t i = 0; i < made.size(); i++) {
        Corner corner = made[i ^ (i % 4 > 1 ? 1 : 0)];  // row by row, as all bodies have them
        const auto grown = [&](float at) { return static_cast<float>(static_cast<double>(at) * size); };
        corner.x = grown(corner.x), corner.y = grown(corner.y), corner.z = grown(corner.z);
        const double before = out * (static_cast<double>(north ? corner.y : corner.x) - run_.at), up = static_cast<double>(corner.z) - crown_;
        const double open = (corner.colour >> 16 & 255) / 255.0, own = (corner.colour >> 24) / 255.0, above = std::clamp(0.82 + dusk_.in * before - dusk_.up * up, dusk_.least, 1.0);
        const int tone = std::clamp(static_cast<int>(static_cast<double>(corner.u) - static_cast<double>(WallCourses::kPlain)), 0, kTones - 1);
        // Its light is the number of a stone (WallCourses::lit).
        const double dice = std::fmod((corner.colour >> 24) * 0.6180340, 1);
        const Paint paint = tone == own_tone(site_.kind, 2) ? tinted(site_.kind, own_paint(site_.kind, row.light), dice) : wall_paint(site_.kind, tone, row.light);
        const auto way = [&](int shift) { return ((corner.colour >> shift & 255) - 128.0) / 127; };
        corner.colour = body_colour(way(0), way(8), 255 * open * own * above * paint.light, paint.matter | paint.flags);
        corner.u = static_cast<float>(paint.column);
        corner.v = static_cast<float>(paint.row + Modeller::kPlain);
        to_.push_back(corner);
    }
}

}  // namespace beyond
