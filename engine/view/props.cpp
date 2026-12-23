#include "view/props.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <tuple>
#include <utility>

#include "view/relief.h"

namespace beyond {

namespace {

constexpr PropCell kNothing = {};
constexpr double kRoofRise = 11;     // from a roof's edge to its ridge
constexpr double kInset = 0.13;      // keeps the pixels beside a picture out of it, which the shader blends that far
constexpr int kEdge = 3;             // tiles that are shown once more, mirrored, past both sides of the room
constexpr int kTallest = 16;         // tiles
constexpr int kWidest = 8;           // that something is. More of them side by side are many things

// Faces of one row are drawn in this order.
enum Turn { kSideTurn, kFrontTurn, kTopTurn, kOverheadTurn, kRoofTurn };

struct Face {
    int group = 0, row = 0, foot = 0, turn = 0;
    float x = 0, y = 0;  // of its upper left corner
    Corner corners[4];
    // Faces of one kind do not overlap, except where a copy at the room's edge meets the room. There the place decides.
    auto order() const { return std::make_tuple(group, row, foot == row ? 0 : foot, turn, y, x); }
};

struct Stretch {
    int first = 0, last = 0;
};

// The rows of a top in one column.
Stretch rows_of_top(const Props& props, int plane, int column, int row) {
    const int rows = props.cell(plane, column, row).prop.rows;
    const auto goes_on = [&](int at) {
        const Prop& prop = props.cell(plane, column, at).prop;
        return prop.is_top() && prop.rows == rows;
    };
    Stretch found{row, row};
    while (goes_on(found.first - 1)) found.first--;
    while (goes_on(found.last + 1)) found.last++;
    return found;
}

// The row below everything that carries this tile.
int foot_of(const Props& props, int plane, int column, int row) {
    const Prop* prop = &props.cell(plane, column, row).prop;
    if (prop->is_top()) return row + 1 + prop->rows;
    while (prop->rows == 0 && props.cell(plane, column, row + 1).prop.shape == Prop::kFront) prop = &props.cell(plane, column, ++row).prop;
    return row + (prop->rows ? prop->rows : 1);
}

class Builder {
public:
    explicit Builder(Props& props) : props_(props) {}
    void build();

private:
    // What a tile shows of the flat room.
    struct Piece {
        double left, top, right, bottom;
    };
    struct Point {
        double x, y, z;
        double light;
        bool overhead;
        int height;
        double u, v;
        Ball::Kind ball = Ball::kNone;
        double beside = 0;  // the middle of what stands
    };
    // A tile that is to be shown, and what it stands on.
    struct Tile {
        int plane, column, row;
        int foot;    // row
        int group;
        double base;
        bool above() const { return plane == Props::kOver; }
    };

    const Prop& prop(int plane, int column, int row) const { return props_.cell(plane, column, row).prop; }
    bool on_lower_floor(int plane, int column, int foot) const;
    bool goes_on(const Tile& tile, int across, int down) const;
    Piece piece_of(const Tile& tile) const;
    Stretch columns_of_stand(const Tile& tile) const;
    int tiles_to_edge(int column, int row, int across, int down) const;
    double rise_of_roof(int column, int row) const;

    void add_tile(int plane, int column, int row);
    void add_stand(const Tile& tile);
    void add_front(const Tile& tile);
    void add_top(const Tile& tile);
    void add_sides(const Tile& tile, const Stretch& rows, int order, int foot);
    // `row` is where it comes in the order of drawing, `foot` where it stands.
    void add_face(int group, int row, int foot, Turn turn, const Point (&points)[4]);
    void add_wall(const Face& face, uint32_t quad);
    void finish();

    Props& props_;
    std::vector<Face> faces_;
    bool copies_ = false;   // the present tile is shown a second time, turned around an edge of the room
    double mirror_ = 0;     // that edge
};

void Builder::build() {
    for (int plane = 0; plane < Props::kPlanes; plane++) {
        for (int row = 0; row < props_.height; row++) {
            for (int column = 0; column < props_.width; column++) {
                if (prop(plane, column, row).shape == Prop::kFlat) continue;
                copies_ = false;
                add_tile(plane, column, row);
                // The tilted camera sees a little past both sides of the room.
                if (column >= kEdge && column < props_.width - kEdge) continue;
                copies_ = true;
                mirror_ = column < kEdge ? props_.x : props_.x + props_.width * kTile;
                add_tile(plane, column, row);
            }
        }
    }
    finish();
}

bool Builder::on_lower_floor(int plane, int column, int foot) const {
    if (plane != Props::kOver) return plane == Props::kLower;
    return !props_.cell(Props::kLower, column, std::min(foot, props_.height) - 1).cover;
}

// Whether the tile beside this one shows more of the same picture.
bool Builder::goes_on(const Tile& tile, int across, int down) const {
    const int column = tile.column + across, row = tile.row + down;
    const Prop &here = prop(tile.plane, tile.column, tile.row), &next = prop(tile.plane, column, row);
    if (next.shape != here.shape) return false;
    return here.is_top() ? next.rows == here.rows : foot_of(props_, tile.plane, column, row) == tile.foot;
}

Builder::Piece Builder::piece_of(const Tile& tile) const {
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.row * kTile;
    const auto inset = [&](int across, int down) { return goes_on(tile, across, down) ? 0 : kInset; };
    return {x + inset(-1, 0), y + inset(0, -1), x + kTile - inset(1, 0), y + kTile - inset(0, 1)};
}

// The first and last column of what stands there.
Stretch Builder::columns_of_stand(const Tile& tile) const {
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    if (here.ball) return {tile.column - here.column, tile.column - here.column + kBalls[here.ball].tiles - 1};
    int before = 0, after = 0;
    while (before < kWidest && goes_on(tile, -before - 1, 0)) before++;
    while (after < kWidest && goes_on(tile, after + 1, 0)) after++;
    return {tile.column - before, tile.column + after};
}

// The points are the upper left, upper right, lower left and lower right corner.
void Builder::add_face(int group, int row, int foot, Turn turn, const Point (&points)[4]) {
    // Slopes meet along the diagonal that joins the higher corners. A quad's triangles meet between its first and third corner.
    const auto height = [&](int i) { return static_cast<float>(points[i].z); };
    const bool falling = height(0) + height(3) > height(1) + height(2);
    const int order[2][4] = {{1, 0, 2, 3}, {0, 1, 3, 2}};
    const auto place = [&](double x) { return static_cast<float>(copies_ ? mirror_ * 2 - x : x); };
    Face face{group, row, foot, turn, place(points[0].x), static_cast<float>(points[0].y), {}};
    for (int i = 0; i < 4; i++) {
        const Point& from = points[order[falling][i]];
        const uint32_t light = static_cast<uint32_t>(from.light * 255), beside = static_cast<uint32_t>(128 + std::lround(from.beside));
        const uint32_t kind = (from.overhead ? 1u : 0u) + (copies_ ? 2u : 0u) + 4u * from.ball;
        face.corners[i] = {place(from.x), static_cast<float>(from.y), static_cast<float>(from.z),
                           beside << 24 | static_cast<uint32_t>(from.height) << 16 | kind << 8 | light,
                           static_cast<float>(from.u), static_cast<float>(from.v)};
    }
    faces_.push_back(face);
}

void Builder::add_tile(int plane, int column, int row) {
    Tile tile{plane, column, row, foot_of(props_, plane, column, row), Props::kOnUpper, 0};
    if (on_lower_floor(plane, column, tile.foot)) {
        tile.group = props_.cell(plane, column, row).cover ? Props::kReachingUp : Props::kOnLower;
        tile.base = kLowerFloor;
    }
    switch (prop(plane, column, row).shape) {
        case Prop::kStand:
        case Prop::kBars: add_stand(tile); break;
        case Prop::kFront: add_front(tile); break;
        default: add_top(tile); break;
    }
}

void Builder::add_stand(const Tile& tile) {
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    const int gap = here.gap;
    const Stretch wide = columns_of_stand(tile);
    const double middle = props_.x + (wide.first + wide.last + 1) * kTile / 2.0;
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.foot * kTile - gap;
    const bool known = wide.last - wide.first < kWidest;
    const double left = known ? x - middle : 0, right = known ? left + kTile : 0;
    const Piece piece = piece_of(tile);
    for (int row = tile.row; row <= tile.row + 1 && row < tile.foot; row++) {
        // What the room's edge cuts off goes on a little, mirrored.
        const bool beyond = row > tile.row;
        if (beyond && row < props_.height) break;
        const int high = (tile.foot - row) * kTile - gap, low = std::max(high - kTile, 0);
        const double top = beyond ? piece.bottom : piece.top, end = beyond ? piece.top : piece.bottom;
        const double bottom = top + (end - top) * (high - low) / kTile, light = low > 0 ? 1 : 0.84;
        const bool above = tile.above();
        const auto rise = [&](int pixels) { return here.shape == Prop::kBars ? static_cast<int>(std::lround(pixels * kBarsRise)) : pixels; };
        add_face(tile.group, tile.foot, tile.foot, above ? kOverheadTurn : kFrontTurn,
                 {{x, y, tile.base, 1, above, rise(high), piece.left, top, here.ball, left},
                  {x + kTile, y, tile.base, 1, above, rise(high), piece.right, top, here.ball, right},
                  {x, y, tile.base, light, above, rise(low), piece.left, bottom, here.ball, left},
                  {x + kTile, y, tile.base, light, above, rise(low), piece.right, bottom, here.ball, right}});
    }
}

void Builder::add_front(const Tile& tile) {
    const bool above = tile.above();
    const double x = props_.x + tile.column * kTile, y = props_.y + tile.foot * kTile;
    const Piece piece = piece_of(tile);
    int order = tile.foot, highest = tile.row;
    while (prop(tile.plane, tile.column, highest - 1).shape == Prop::kFront) highest--;
    const bool under = prop(Props::kOver, tile.column, highest - 1).is_top();
    if (under && !above) {
        // Someone in a doorway stands before the wall and under the roof.
        const int first = rows_of_top(props_, Props::kOver, tile.column, highest - 1).first;
        order = first + prop(Props::kOver, tile.column, first).rows;
    }
    const double high = tile.base + (tile.foot - tile.row) * kTile * kPropRise, low = high - kTile * kPropRise;
    const double top = under && highest == tile.row ? 0.75 : 1;  // below the eaves
    const double bottom = tile.foot > tile.row + 1 ? 1 : 0.84;
    add_face(tile.group, order, tile.foot, kFrontTurn, {{x, y, high, top, above, 0, piece.left, piece.top},
                                                        {x + kTile, y, high, top, above, 0, piece.right, piece.top},
                                                        {x, y, low, bottom, above, 0, piece.left, piece.bottom},
                                                        {x + kTile, y, low, bottom, above, 0, piece.right, piece.bottom}});
}

// Tiles from a corner to the edge of its roof, going one way.
int Builder::tiles_to_edge(int column, int row, int across, int down) const {
    for (int steps = 0;; steps++, column += across, row += down) {
        for (int i = 0; i < 4; i++) {
            if (prop(Props::kOver, column - i % 2, row - i / 2).shape != Prop::kRoof) return steps;
        }
    }
}

// Roofs climb from all sides, slowest from the front where their pictures show the slope.
double Builder::rise_of_roof(int column, int row) const {
    const double left = tiles_to_edge(column, row, -1, 0) / 2.0, right = tiles_to_edge(column, row, 1, 0) / 2.0;
    const double back = tiles_to_edge(column, row, 0, -1), front = tiles_to_edge(column, row, 0, 1) / 3.0;
    return std::min({left, right, back, front, 1.0}) * kRoofRise;
}

void Builder::add_top(const Tile& tile) {
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    const Stretch rows = rows_of_top(props_, tile.plane, tile.column, tile.row);
    // Low tops go by their own row. A roof covers whoever is anywhere inside or behind the house.
    const int order = (tile.above() ? rows.last : tile.row) + 1 + here.rows;
    add_sides(tile, rows, tile.above() ? rows.first + here.rows : order, order);

    const Piece piece = piece_of(tile);
    const double x = props_.x + tile.column * kTile, y = props_.y + (tile.row + here.rows) * kTile;
    const double z = tile.base + here.rows * kTile * kPropRise;
    Point points[4];
    for (int i = 0; i < 4; i++) {
        const int right = i % 2, down = i / 2;
        const double rise = here.shape == Prop::kRoof ? rise_of_roof(tile.column + right, tile.row + down) : 0;
        points[i] = {x + right * kTile, y + down * kTile, z + rise, 1, tile.above(), 0, right ? piece.right : piece.left,
                     down ? piece.bottom : piece.top};
    }
    add_face(tile.group, order, order, tile.above() ? kRoofTurn : kTopTurn, points);
}

// The wall below a top continues around both corners.
void Builder::add_sides(const Tile& tile, const Stretch& rows, int order, int foot) {
    const Prop& here = prop(tile.plane, tile.column, tile.row);
    int plane = tile.plane;
    if (prop(plane, tile.column, rows.last + 1).shape != Prop::kFront) plane = tile.group == Props::kOnUpper ? Props::kUpper : Props::kLower;
    const bool walled = prop(plane, tile.column, rows.last + 1).shape == Prop::kFront;
    const bool above = walled ? plane == Props::kOver : tile.above();
    const double x = props_.x + tile.column * kTile, y = props_.y + (tile.row + here.rows) * kTile;
    const double z = tile.base + here.rows * kTile * kPropRise;
    const double wall = walled ? props_.y + (rows.last + 1) * kTile + 0.5 : props_.y + tile.row * kTile + 4;
    const double end = walled ? wall + here.rows * kTile - 1 : wall;
    for (int side = 0; side < 2; side++) {
        const Prop& beside = prop(tile.plane, tile.column + (side ? 1 : -1), tile.row);
        if (beside.is_top() && beside.rows >= here.rows) continue;
        const double edge = x + side * kTile, u = side ? edge - 2 : edge + 2;
        add_face(tile.group, order, foot, kSideTurn, {{edge, y, z, 0.55, above, 0, u, wall},
                                                      {edge, y + kTile, z, 0.55, above, 0, u, wall},
                                                      {edge, y, tile.base, 0.45, above, 0, u, end},
                                                      {edge, y + kTile, tile.base, 0.45, above, 0, u, end}});
    }
}

void Builder::finish() {
    props_.rows = props_.height + kTallest;
    std::sort(faces_.begin(), faces_.end(), [](const Face& a, const Face& b) { return a.order() < b.order(); });
    props_.corners.reserve(faces_.size() * 4);
    for (const Face& face : faces_) {
        const size_t slot = static_cast<size_t>(face.group * props_.rows + std::min(face.row, props_.rows - 1));
        const uint32_t quad = static_cast<uint32_t>(props_.corners.size() / 4);
        while (props_.starts.size() <= slot) props_.starts.push_back(quad);
        if (face.foot != face.row) add_wall(face, quad);
        props_.corners.insert(props_.corners.end(), std::begin(face.corners), std::end(face.corners));
    }
    props_.starts.resize(static_cast<size_t>(Props::kGroups * props_.rows + 1), static_cast<uint32_t>(faces_.size()));
}

// They come one after another in the order of faces.
void Builder::add_wall(const Face& face, uint32_t quad) {
    const double order = props_.y + face.row * kTile, foot = props_.y + face.foot * kTile;
    std::vector<Props::Wall>& walls = props_.walls;
    if (walls.empty() || walls.back().group != face.group || walls.back().order != order || walls.back().foot != foot) {
        walls.push_back({face.group, order, foot, quad, 0});
    }
    walls.back().count++;
}

}  // namespace

const PropCell& Props::cell(int plane, int column, int row) const {
    if (column < 0 || row < 0 || column >= width || row >= height) return kNothing;
    return cells[static_cast<size_t>((plane * height + row) * width + column)];
}

Props::Range Props::between(Group group, double from, double to) const {
    const auto row_of = [&](double at) { return static_cast<int>(std::clamp(std::ceil((at - y) / kTile), 0.0, static_cast<double>(rows))); };
    const int start = row_of(from), stop = std::max(row_of(to), start);
    const uint32_t* first = starts.data() + group * rows;
    return {first[start], first[stop] - first[start]};
}

bool Props::find_spot(double at_x, double at_y, bool lower, Spot& spot) const {
    if (at_x < x || at_y < y) return false;
    const int column = static_cast<int>((at_x - x) / kTile), row = static_cast<int>((at_y - y) / kTile);
    int plane = lower ? kLower : kUpper;
    if (!lower && cell(plane, column, row).prop.shape == Prop::kFlat && !cell(plane, column, row).cover) plane = kLower;
    const Prop& prop = cell(plane, column, row).prop;
    if (prop.shape == Prop::kFlat) return false;
    const double base = plane == kLower ? kLowerFloor : 0;
    if (prop.is_top()) {
        const Stretch top = rows_of_top(*this, plane, column, row);
        spot = {at_y + prop.rows * kTile, base + prop.rows * kTile * kPropRise, at_y, y + (top.last + 1 + prop.rows) * kTile, prop.shape == Prop::kStep, false};
    } else {
        const double end = y + foot_of(*this, plane, column, row) * kTile - prop.gap;
        spot = {end, base, end, end, false, prop.shape == Prop::kFront};
    }
    return true;
}

Props build_props(std::vector<PropCell> cells, int width, int height, double x, double y) {
    Props props;
    props.width = width;
    props.height = height;
    props.x = x;
    props.y = y;
    props.cells = std::move(cells);
    Builder(props).build();
    return props;
}

}  // namespace beyond
