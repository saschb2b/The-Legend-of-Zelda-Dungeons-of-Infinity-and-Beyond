#include "view/shown_tiles.h"

#include <algorithm>
#include <cmath>

#include "view/modeller.h"
#include "view/wall_faces.h"

namespace beyond {

namespace {

// At the edge of its picture a face reads this much of what lies beside it, to know how steep it is there. The ground has a skin of its own for that.
constexpr double kBeside = 0.5;

}  // namespace

ShownTiles::ShownTiles(int columns, int rows, double left, double top)
    : columns_(columns), rows_(rows), left_(left), top_(top), places_(static_cast<size_t>(columns * rows)) {}

void ShownTiles::add(const Relief& relief) {
    // Between two of these numbers in u lies the picture itself, that of the stones on the tops of walls, and the same two down in a pit. What
    // comes after them has the colour of one pixel.
    constexpr float kStep = WallFaces::kRoof, kHalf = kStep / 2, kGround = static_cast<float>(Matter::kGround);
    static_assert(WallFaces::kPit == 2 * kStep && WallCourses::kPlain == 4 * kStep);
    for (const Relief::Part& part : relief.parts) {
        const Atlas::Place place = place_of(part.pass);
        for (size_t quad = part.first; quad < part.first + part.count; quad++) {
            const Corner* const corners = &relief.corners[quad * 4];
            const float kind = std::floor((corners->u + kHalf) / kStep), matter = std::floor((corners->v + Relief::kMatter / 8) / Relief::kMatter);
            if (corners->u > Relief::kTrodden - Relief::kBeside / 2) add_edge(place, corners);
            if (kind == 0 || kind == 2) add(place, corners, kind * kStep, matter * Relief::kMatter, matter == kGround ? 0 : kBeside);
        }
    }
}

void ShownTiles::add(const Props& props) {
    for (size_t at = 0; at + 3 < props.corners.size(); at += 4) {
        const Corner& corner = props.corners[at];
        if (corner.v > Modeller::kPlain / 2 || corner.u > (Props::kOverhead + Props::kOnCanvas) / 2) continue;
        const bool over = corner.u > Props::kOverhead / 2;
        add(over ? Atlas::kOverhead : Atlas::kScenery, &corner, over ? Props::kOverhead : 0, 0, kBeside);
    }
}

bool ShownTiles::has(Atlas::Place place, int column, int row) const {
    if (column < 0 || row < 0 || column >= columns_ || row >= rows_) return false;
    return (places_[static_cast<size_t>(row * columns_ + column)] >> place & 1) != 0;
}

// The edge of a way through a forest shows the mud on its own tile and the grass of another one (GroundForm::Land).
void ShownTiles::add_edge(Atlas::Place place, const Corner* quad) {
    using Edge = GroundForm::Land::Edge;
    const Edge edge = Edge::with_lawn(static_cast<int>(std::floor((quad->u - Relief::kTrodden) / Relief::kBeside + 0.5f)));
    Corner own[4];
    std::copy_n(quad, 4, own);
    for (Corner& corner : own) corner.u = corner.x, corner.v = corner.y;
    add(place, own, 0, 0, kBeside);
    add(place, own, static_cast<float>(-edge.lawn_x * kTile), static_cast<float>(-edge.lawn_y * kTile), kBeside);
}

// The tiles that a face shows any of, and those that lie no further beside it.
void ShownTiles::add(Atlas::Place place, const Corner* quad, float from_u, float from_v, double beside) {
    const double more = beside - 0.01;  // what only touches a tile does not show it
    const auto [left, right] = std::minmax({quad[0].u, quad[1].u, quad[2].u, quad[3].u});
    const auto [top, bottom] = std::minmax({quad[0].v, quad[1].v, quad[2].v, quad[3].v});
    const auto tile_of = [](double at, int most) { return std::clamp(static_cast<int>(std::floor(at / kTile)), 0, most - 1); };
    const double x = left_ + from_u, y = top_ + from_v;
    if (right - x < 0 || bottom - y < 0 || left - x > columns_ * kTile || top - y > rows_ * kTile) return;
    const int first = tile_of(left - x - more, columns_), last = tile_of(right - x + more, columns_), end = tile_of(bottom - y + more, rows_);
    for (int row = tile_of(top - y - more, rows_); row <= end; row++) {
        for (int column = first; column <= last; column++) places_[static_cast<size_t>(row * columns_ + column)] |= static_cast<uint8_t>(1u << place);
    }
}

}  // namespace beyond
