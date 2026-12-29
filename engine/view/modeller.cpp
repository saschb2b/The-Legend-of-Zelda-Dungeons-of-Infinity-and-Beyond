#include "view/modeller.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "view/all_around.h"
#include "view/props.h"
#include "view/solids.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr Vector kViewer = Modeller::kViewer;
constexpr double kBeside = 0.38;  // the picture shows things from a little to the left or the right, too
constexpr double kWorn = 1.10;    // an edge is lighter than what lies around it
constexpr double kSmall = 1;       // what is not even two pixels thick gets fewer faces

// How far something is turned to the viewer. Below 0 it is never seen.
double turned_by(const Vector& way) { return dot(way, kViewer) + std::fabs(way.x) * kBeside; }
double depth_of(const Vector& place) { return dot(place, kViewer); }
double mix(double a, double b, double part) { return a + (b - a) * part; }
double ease(double part) {
    part = std::clamp(part, 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

}  // namespace

// Of a surface, whatever happens to its own measures on the way to the room.
Vector ModelSpace::way(const Vector& normal) const {
    return unit(cross(down, out) * normal.x + cross(out, right) * normal.y + cross(right, down) * normal.z);
}

// Its light comes from above the floor as before.
ModelSpace ModelSpace::laid(const Vector& from, const Vector& way_down, const Vector& way_out) const {
    ModelSpace other = *this;
    other.corner = place(from);
    other.down = right * way_down.x + down * way_down.y + out * way_down.z;
    other.out = right * way_out.x + down * way_out.y + out * way_out.z;
    other.light = light + light_down * from.y + light_out * from.z;
    other.light_down = light_down * way_down.y + light_out * way_down.z;
    other.light_out = light_down * way_out.y + light_out * way_out.z;
    return other;
}

ModelSpace ModelSpace::leaning(const Vector& from, double back) const {
    const double far = std::sin(back), high = std::cos(back);
    return laid(from, {0, far, -high}, {0, high, far});
}

ModelSpace ModelSpace::set(const Vector& from, const Vector& way_right, const Vector& way_down, const Vector& way_out) const {
    ModelSpace other = laid(from, way_down, way_out);
    other.right = right * way_right.x + down * way_right.y + out * way_right.z;
    return other;
}

Outline oval(const Dot& middle, double wide, double deep, int dots) {
    Outline outline;
    for (int i = 0; i < dots; i++) {
        const double angle = 2 * kPi * i / dots;
        outline.push_back({middle.x + std::cos(angle) * wide, middle.y + std::sin(angle) * deep});
    }
    return outline;
}

Outline rounded(double left, double top, double right, double bottom, double round) {
    constexpr int kPieces = 3;  // of each corner
    Outline outline;
    for (int i = 0; i < 4 * (kPieces + 1); i++) {
        const int corner = i / (kPieces + 1);
        const double angle = (corner + static_cast<double>(i % (kPieces + 1)) / kPieces) * kPi / 2;
        outline.push_back({(corner == 1 || corner == 2 ? left + round : right - round) + std::cos(angle) * round,
                           (corner >= 2 ? top + round : bottom - round) + std::sin(angle) * round});
    }
    return outline;
}

Outline softened(const Outline& outline, int times) {
    Outline from = outline;
    for (int i = 0; i < times; i++) {
        Outline to;
        for (size_t at = 0; at < from.size(); at++) {
            const Dot &a = from[at], &b = from[(at + 1) % from.size()];
            constexpr double kCut = 0.25;
            to.push_back({mix(a.x, b.x, kCut), mix(a.y, b.y, kCut)});
            to.push_back({mix(b.x, a.x, kCut), mix(b.y, a.y, kCut)});
        }
        from = std::move(to);
    }
    return from;
}

Outline mirrored(const Outline& left, double line) {
    Outline all = left;
    for (auto dot = left.rbegin(); dot != left.rend(); ++dot) {
        if (std::fabs(dot->x - line) > 0.01) all.push_back({2 * line - dot->x, dot->y});
    }
    return all;
}

// --- Faces -----------------------------------------------------------------------------------------------------------

void Modeller::light_from(double foot_z, double top_z, const Paint&) {
    low_ = foot_z;
    high_ = std::max(top_z, foot_z + 0.01);
}

double Modeller::light_of(const Edge& edge, const Paint& paint) const {
    const double own = mix(paint.foot, 1, ease((edge.at.z - low_) / (high_ - low_)));
    const double above = std::clamp(space_.light + space_.light_down * edge.at.y + space_.light_out * edge.at.z, space_.least, 1.0);
    return edge.light * paint.light * own * above * (1 - space_.aside * (0.5 - 0.5 * edge.facing.z));
}

// Whether the bark of a face runs more from west to east than down the picture. A bent root has both.
bool Modeller::runs_across(const Edge (&around)[4]) const {
    const auto [least, most] = std::minmax_element(std::begin(around), std::end(around), [](const Edge& a, const Edge& b) { return a.wood.along < b.wood.along; });
    const Vector way = space_.place(most->at) - space_.place(least->at);
    return std::fabs(way.x) > std::fabs(way.y * kViewer.z - way.z * kViewer.y);
}

void Modeller::put(const Edge (&around)[4], const Paint& paint, bool alone) {
    constexpr double kInset = 0.13;  // keeps the pixels beside a picture out of it
    constexpr int kOrder[] = {0, 1, 3, 2};
    const bool shows = around[0].shows && around[1].shows && around[2].shows && around[3].shows, has_bark = paint.fibres == kBark && !around[0].cut && !shows;
    const int flags = has_bark ? (paint.flags & ~kGrownUp) | (runs_across(around) ? 0 : kGrownUp) : paint.flags;
    Vector facing[4];
    if (space_.relit) {
        // A bevel that turns away from the front keeps its own light. A normal pointing through
        // the other side would also tell the renderer that the face was inside out.
        Vector sum, outward;
        for (const int i : kOrder) {
            const Vector& n = around[i].facing;
            facing[i] = space_.lit_way(n);
            sum = sum + facing[i];
            outward = outward + n;
        }
        if (outward.x * sum.x + outward.y * sum.y <= 0) {
            for (const int i : kOrder) facing[i] = around[i].facing;
        }
    }
    // Low lights each corner instead of each pixel. Ease the slopes on the coarser carving
    // towards the sky so its few dark edge corners do not darken the entire face.
    const double slope = space_.relit && !fine_ ? 0.78 : 1;
    for (const int i : kOrder) {
        Edge edge = around[i];
        if (AllAround::is_on() && edge.facing.z < 0) {
            // A corner cannot say that it faces down.
            edge.light *= 1 + 0.55 * edge.facing.z;
            edge.facing.z = 0;
            edge.facing = unit(edge.facing);
        }
        const Vector& normal = space_.relit ? facing[i] : edge.facing;
        const Vector at = space_.place(edge.at);
        // A colour of the paint box (paint_box.h) lies where it lies, whatever picture the model has.
        const bool boxed = paint.column >= static_cast<double>(Props::kOnCanvas);
        double column = boxed ? paint.column : std::floor(paint.column) + 0.5, row = boxed ? paint.row : std::floor(paint.row) + 0.5;
        if (shows) {
            column = std::clamp(edge.column, picture_.left + kInset, picture_.right - kInset);
            row = std::clamp(edge.row, picture_.top + kInset, picture_.bottom - kInset);
        }
        const double u = boxed ? column : space_.u + space_.right_u * column + space_.down_u * row, v = boxed ? row : space_.v + space_.right_v * column + space_.down_v * row;
        to_.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z),
                       body_colour(normal.x * slope, normal.y * slope, 255 * light_of(edge, paint), paint.matter | flags), static_cast<float>(u),
                       static_cast<float>(v + (shows ? 0 : kPlain) + space_.moves)});
    }
    // The bones of a room are old and dry. Polished is only the skull that one can lift (skull.cpp). Bark that is worn smooth has a wide gleam without a white point in it.
    if (paint.matter != Matter::kBone && paint.fibres != kBark) find_small_light(&to_[to_.size() - 4], alone);
    if (shows || !grows(paint)) return;
    WoodPlace places[4] = {around[0].wood, around[1].wood, around[2].wood, around[3].wood};
    const bool cut = is_timber_ ? timber_.lay({around[0].at, around[1].at, around[2].at, around[3].at}, places) : around[0].cut;
    std::swap(places[2], places[3]);  // as in kOrder
    for (int i = 0; i < 4 && has_bark; i++) places[i] = {places[i].along * paint.young, places[i].across * paint.young};
    WoodGrain::tell(&to_[to_.size() - 4], places, cut, has_bark);
}

void Modeller::keep(const Edge (&around)[4], bool from_all_sides) {
    const Vector a = space_.place(around[0].at), b = space_.place(around[1].at), c = space_.place(around[2].at), d = space_.place(around[3].at);
    const Vector way = cross(c - a, d - b);
    if (length(way) < 1e-6) return;
    const double turned = turned_by(unit(way));
    if (turned < 0.01 && !from_all_sides && !space_.whole && !AllAround::is_on()) return;
    order_.push_back({turned, static_cast<uint32_t>(kept_.size())});
    kept_.push_back({{around[0], around[1], around[2], around[3]}});
}

void Modeller::put_kept(const Paint& paint, bool sorted, bool alone) {
    if (sorted) std::sort(order_.begin(), order_.end());
    for (const Turned& next : order_) put(kept_[next.face].edges, paint, alone);
    kept_.clear();
    order_.clear();
}

Modeller Modeller::lit_as(const Modeller& pose) const {
    ModelSpace space = space_;
    if (!AllAround::is_on()) {
        // Undo the normal transform of the standing piece, then apply that of the drawn one.
        // Leave places, face order and the decision about what the eye sees alone.
        const auto axis = [&](const Vector& way) {
            return pose.ways_[0] * dot(space.right, way) + pose.ways_[1] * dot(space.down, way) + pose.ways_[2] * dot(space.out, way);
        };
        space.for_light[0] = axis({1, 0, 0});
        space.for_light[1] = axis({0, 1, 0});
        space.for_light[2] = axis({0, 0, 1});
        space.relit = true;
    }
    return {space, fine_, to_};
}

Modeller Modeller::grounded() const {
    ModelSpace space = space_;
    space.grounded = true;
    space.whole = AllAround::is_on();
    return {space, fine_, to_};
}

Modeller Modeller::inlaid() const {
    // The main view already omits the back. Keep its original front triangles:
    // depending on the slope, pairing them can change the diagonal that gets drawn.
    return AllAround::is_on() ? mounted() : Modeller(space_, fine_, to_);
}

Modeller Modeller::mounted() const {
    ModelSpace space = space_;
    space.mounted = true;
    return {space, fine_, to_};
}

void Modeller::put_back(const std::vector<Vector>& around, const Vector& middle, const Paint& paint) {
    constexpr double kUp = 0.9;  // what faces up more than that lies on something
    if (space_.mounted || !AllAround::is_on()) return;
    if (unit(space_.out).z > kUp && !(space_.grounded && middle.z == 0)) return;
    const auto edge_of = [&](const Vector& at) {
        Edge edge;
        edge.at = at;
        edge.facing = facing_of({0, 0, -1});
        return edge;
    };
    const size_t count = around.size();
    for (size_t i = 0; i < count; i += 2) {
        const size_t next = (i + 1) % count, last = i + 1 < count ? (i + 2) % count : next;
        put({edge_of(around[last]), edge_of(around[next]), edge_of(around[i]), edge_of(middle)}, paint);
    }
}

// --- Surfaces --------------------------------------------------------------------------------------------------------

void Modeller::begin_grid(int columns, int rows) {
    columns_ = columns;
    rows_ = rows;
    grid_.assign(static_cast<size_t>((columns + 1) * (rows + 1)), {});
}

void Modeller::bend_grid() {
    double low = 1e9, high = -1e9;
    for (int row = 0; row <= rows_; row++) {
        for (int column = 0; column <= columns_; column++) {
            const auto place = [&](int across, int below) {
                return space_.place(grid(std::clamp(column + across, 0, columns_), std::clamp(row + below, 0, rows_)).at);
            };
            Edge& edge = grid(column, row);
            edge.facing = unit(cross(place(1, 0) - place(-1, 0), place(0, 1) - place(0, -1)));
            edge.shows = has_picture_;
            edge.column = mix(picture_.left, picture_.right, static_cast<double>(column) / columns_);
            edge.row = mix(picture_.top, picture_.bottom, static_cast<double>(row) / rows_);
            low = std::min(low, edge.at.z);
            high = std::max(high, edge.at.z);
        }
    }
    low_ = low;
    high_ = std::max(high, low + 0.01);
}

// What is further away first
void Modeller::put_grid(const Paint& paint, bool closed) {
    const auto depth = [&](int column, int row) { return depth_of(space_.place(grid(column, row).at)); };
    const bool down = depth(0, 0) + depth(columns_, 0) < depth(0, rows_) + depth(columns_, rows_);
    const bool right = depth(0, 0) + depth(0, rows_) < depth(columns_, 0) + depth(columns_, rows_);
    for (int i = 0; i < rows_; i++) {
        for (int k = 0; k < columns_; k++) {
            const int row = down ? i : rows_ - 1 - i, column = right ? k : columns_ - 1 - k;
            const Edge around[] = {grid(column, row), grid(column + 1, row), grid(column + 1, row + 1), grid(column, row + 1)};
            if (closed) keep(around);
            else put(around, paint, false);
        }
    }
    if (closed) put_kept(paint, false, false);
    has_picture_ = false;
}

bool Modeller::shows(const Vector (&around)[4], double least) {
    constexpr double kEdgeOn = 0.15, kSteep = 0.35;
    if (AllAround::is_on()) return true;
    const Vector way = cross(around[2] - around[0], around[3] - around[1]);
    const double size = length(way);
    if (size < 1e-6 || turned_by(way * (1 / size)) < kEdgeOn) return false;
    double longest = 0;
    for (int i = 0; i < 4; i++) {
        const Vector side = around[(i + 1) % 4] - around[i];
        longest = std::max(longest, std::hypot(side.x, side.y * kViewer.z - side.z * kViewer.y));
    }
    return dot(way, kViewer) > kSteep * size || std::fabs(dot(way, kViewer)) > 2 * least * longest;
}

void Modeller::keep(const Skin (&around)[4], const Paint& paint, double least) {
    if (!shows({space_.place(around[0].at), space_.place(around[1].at), space_.place(around[2].at), space_.place(around[3].at)}, least)) return;
    Edge edges[4];
    for (int i = 0; i < 4; i++) {
        edges[i].at = around[i].at;
        edges[i].facing = facing_of(around[i].facing);
        edges[i].light = around[i].light;
        edges[i].wood = around[i].wood;
        edges[i].cut = paint.fibres == kCutEnd;
    }
    is_timber_ = false;
    low_ = 0, high_ = 1;
    keep(edges, AllAround::is_on());
}

void Modeller::face(const Skin (&around)[4], const Paint& paint, double least) {
    keep(around, paint, least);
    put_kept(paint);
}

void Modeller::row(const std::vector<Skin>& above, const std::vector<Skin>& below, const Paint& paint, double least) {
    for (size_t i = 0; i + 1 < above.size(); i++) {
        const Skin around[] = {above[i], above[i + 1], below[i + 1], below[i]};
        // It is made of two triangles, and those are wider along the shorter way from corner to corner.
        const size_t first = length(around[1].at - around[3].at) > length(around[0].at - around[2].at) ? 1 : 0;
        keep({around[first], around[first + 1], around[first + 2], around[(first + 3) % 4]}, paint, least);
    }
    put_kept(paint);
}

// Every row over the one below it
void Modeller::put_mantle(const Paint& paint) {
    grow_grid(paint);
    constexpr double kEdge = 0.8;  // faces that are turned further from each other than that meet in an edge
    std::vector<Vector> ways;
    low_ = 1e9;
    double high = -1e9;
    for (const Edge& edge : grid_) {
        low_ = std::min(low_, edge.at.z);
        high = std::max(high, edge.at.z);
    }
    high_ = std::max(high, low_ + 0.01);
    for (int row = 0; row < rows_; row++) {
        for (int column = 0; column < columns_; column++) {
            const Vector way = cross(space_.place(grid(column + 1, row).at) - space_.place(grid(column, row + 1).at),
                                     space_.place(grid(column, row).at) - space_.place(grid(column + 1, row + 1).at));
            ways.push_back(length(way) < 1e-6 ? Vector{0, 0, 0} : unit(way));
        }
    }
    const auto way_of = [&](int column, int row) { return ways[static_cast<size_t>(row * columns_ + column)]; };
    const auto edge_of = [&](int column, int row, int right, int above) {
        const Vector own = way_of(column, row);
        Edge edge = grid(column + right, row + above);
        for (int i = 0; i < 4; i++) {
            const int x = column + (i % 2 ? right * 2 - 1 : 0), y = row + (i / 2 ? above * 2 - 1 : 0);
            if (x < 0 || y < 0 || x >= columns_ || y >= rows_) continue;
            const Vector other = way_of(x, y);
            if (dot(own, other) > kEdge) edge.facing = edge.facing + other;
        }
        edge.facing = unit(edge.facing);
        return edge;
    };
    for (int row = 0; row < rows_; row++) {
        for (int column = 0; column < columns_; column++) {
            if (length(way_of(column, row)) > 0.5) keep({edge_of(column, row, 0, 1), edge_of(column, row, 1, 1), edge_of(column, row, 1, 0), edge_of(column, row, 0, 0)});
        }
        put_kept(paint);
    }
}

void Modeller::pillar(double x, double y, const Outline& plan, const std::vector<Slice>& slices, const Paint& paint) {
    begin_grid(static_cast<int>(plan.size()) - 1, static_cast<int>(slices.size()) - 1);
    int row = 0;
    for (const Slice& slice : slices) {
        for (int column = 0; column <= columns_; column++) {
            const Dot& dot = plan[static_cast<size_t>(column)];
            grid(column, row).at = {x + dot.x * slice.wide, y + dot.y * slice.deep, slice.z};
        }
        row++;
    }
    put_mantle(paint);
}

// --- Blocks ----------------------------------------------------------------------------------------------------------

void Modeller::block(const Vector& from, const Vector& to, double round, const Paint& paint, double bulge) {
    tapered({from.x, from.y, to.x, to.y, from.z}, {from.x, from.y, to.x, to.y, to.z}, round, paint, bulge);
}

void Modeller::capped_block(const Vector& from, const Vector& to, double round, const Paint& paint) {
    tapered({from.x, from.y, to.x, to.y, from.z}, {from.x, from.y, to.x, to.y, to.z}, round, paint, 0, true);
}

void Modeller::tapered(const Level& foot, const Level& top, double round, const Paint& paint, double bulge, bool capped) {
    const double high = top.z - foot.z, half = std::min(top.right - top.left, top.bottom - top.top) / 2;
    round = std::min({round, half, high});
    light_from(foot.z, top.z, paint);
    cut_timber({std::min(foot.left, top.left), std::min(foot.top, top.top), foot.z}, {std::max(foot.right, top.right), std::max(foot.bottom, top.bottom), top.z}, paint);
    const int rounds = rounds_of(round), around = 4 * (rounds + 1);
    // How far its sides lean out at the foot, on each of the four
    const double leans[] = {(foot.right - top.right) / high, (foot.bottom - top.bottom) / high, (top.left - foot.left) / high, (top.top - foot.top) / high};
    struct Way {
        double x, y, inner_x, inner_y, foot_x, foot_y, lean;
    };
    // The ways out, from the east over the south
    const auto way_of = [&](int i) {
        const int corner = i % around / (rounds + 1);
        const double angle = (corner + static_cast<double>(i % (rounds + 1)) / rounds) * kPi / 2, x = std::cos(angle), y = std::sin(angle);
        const bool west = corner == 1 || corner == 2, north = corner >= 2;
        const double lean = leans[corner] * std::fabs(corner % 2 ? y : x) + leans[(corner + 1) % 4] * std::fabs(corner % 2 ? x : y);
        return Way{x, y, west ? top.left + round : top.right - round, north ? top.top + round : top.bottom - round,
                   west ? foot.left + round : foot.right - round, north ? foot.top + round : foot.bottom - round, lean};
    };
    const auto edge_of = [&](const Way& way, int row) {
        Edge edge;
        if (row <= rounds) {
            const double up = kPi / 2 * (1 - static_cast<double>(row) / rounds), out = std::cos(up), rise = std::sin(up);
            edge.at = {way.inner_x + way.x * out * round, way.inner_y + way.y * out * round, top.z - round + rise * round};
            edge.facing = facing_of({way.x * out, way.y * out, rise + way.lean * out});
            edge.light = row == 0 ? 1 : kWorn;
            edge.shows = has_picture_;
        } else {
            edge.at = {way.foot_x + way.x * round, way.foot_y + way.y * round, foot.z};
            edge.facing = facing_of({way.x, way.y, way.lean});
        }
        edge.column = mix(picture_.left, picture_.right, (edge.at.x - top.left) / (top.right - top.left));
        edge.row = mix(picture_.top, picture_.bottom, (edge.at.y - top.top) / (top.bottom - top.top));
        return edge;
    };
    for (int i = 0; i < around; i++) {
        const Way here = way_of(i), next = way_of(i + 1);
        for (int row = 0; row <= rounds; row++) keep({edge_of(next, row), edge_of(here, row), edge_of(here, row + 1), edge_of(next, row + 1)});
    }
    put_kept(paint);
    if (AllAround::is_on()) {
        std::vector<Vector> back;
        for (int i = 0; i < around; i++) back.push_back(edge_of(way_of(i), rounds + 1).at);
        put_back(back, {(foot.left + foot.right) / 2, (foot.top + foot.bottom) / 2, foot.z}, paint);
    }
    // Its top
    // The main view draws the top before the cap. A few of its pixels can show
    // through the worn edge there. The closed model has depth and needs no such fill.
    if (capped && AllAround::is_on()) {
        has_picture_ = false;
        return;
    }
    const int pieces = bulge > 0 ? (fine_ ? 4 : 2) : 1;
    begin_grid(pieces, pieces);
    for (int row = 0; row <= pieces; row++) {
        for (int column = 0; column <= pieces; column++) {
            const double across = static_cast<double>(column) / pieces, below = static_cast<double>(row) / pieces, a = across * 2 - 1, b = below * 2 - 1;
            const double wide = top.right - top.left - 2 * round, deep = top.bottom - top.top - 2 * round;
            Edge& edge = grid(column, row);
            edge.at = {top.left + round + across * wide, top.top + round + below * deep, top.z + bulge * (1 - a * a) * (1 - b * b)};
            edge.facing = facing_of({bulge * 4 * a * (1 - b * b) / std::max(wide, 0.1), bulge * 4 * b * (1 - a * a) / std::max(deep, 0.1), 1});
            edge.shows = has_picture_;
            edge.column = mix(picture_.left, picture_.right, (edge.at.x - top.left) / (top.right - top.left));
            edge.row = mix(picture_.top, picture_.bottom, (edge.at.y - top.top) / (top.bottom - top.top));
        }
    }
    put_grid(paint);
}

void Modeller::gleam(const Vector& middle, const Vector& right, const Vector& down, const Paint& paint, double soft) {
    const auto corner = [&](double across, double below) {
        Edge edge;
        edge.at = middle + right * across + down * below;
        edge.facing = {across * soft, below * soft, 0};
        return edge;
    };
    Paint light = paint;
    light.matter = Matter::kShade;
    light.flags = kGleams;
    light.foot = 1;
    put({corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1)}, light);
}

// --- Turned bodies ---------------------------------------------------------------------------------------------------

void Modeller::turned(double x, double y, std::initializer_list<Ring> rings, const Paint& paint, double flat) {
    const std::vector<Ring> all(rings);
    const int count = static_cast<int>(all.size());
    int top = 0;
    double widest = 0, low = all[0].z;
    for (int i = 0; i < count; i++) {
        if (all[static_cast<size_t>(i)].z >= all[static_cast<size_t>(top)].z) top = i;
        widest = std::max(widest, all[static_cast<size_t>(i)].radius);
        low = std::min(low, all[static_cast<size_t>(i)].z);
    }
    light_from(low, all[static_cast<size_t>(top)].z, paint);
    const int half = fine_ ? (space_.grounded || space_.mounted ? 10 : widest > 8 ? 14 : widest > 3 ? 10 : 7) : (widest > 8 ? 8 : 5);
    is_timber_ = false;
    const bool is_log = all[static_cast<size_t>(top)].z - low > 0.8 * widest;  // or else a slab
    const WoodPlace begins = begins_there(space_.place({x, y, low}), is_log ? space_.out : space_.right);
    // The way out of a piece between two rings, and of a ring between two pieces that do not meet in an edge
    const auto way_of = [&](int piece) {
        const Ring &from = all[static_cast<size_t>(piece)], &to = all[static_cast<size_t>(piece + 1)];
        const double size = std::max(std::hypot(to.z - from.z, to.radius - from.radius), 1e-6);
        return Dot{(to.z - from.z) / size, (from.radius - to.radius) / size};
    };
    const auto way_at = [&](int piece, bool end) {
        const Dot own = way_of(piece);
        const int beside = end ? piece + 1 : piece - 1;
        if (beside < 0 || beside >= count - 1) return own;
        const Dot other = way_of(beside);
        constexpr double kEdge = 0.55;
        return own.x * other.x + own.y * other.y < kEdge ? own : Dot{own.x + other.x, own.y + other.y};
    };
    const auto edge_of = [&](int piece, bool end, double angle) {
        const Ring& ring = all[static_cast<size_t>(piece + end)];
        const Dot way = way_at(piece, end);
        Edge edge;
        edge.at = {x + std::cos(angle) * ring.radius, y + std::sin(angle) * ring.radius * flat, ring.z};
        edge.facing = facing_of({std::cos(angle) * way.x * flat, std::sin(angle) * way.x, way.y * flat});
        return edge;
    };
    // Along a log and around it, where its front is the middle. On what is level one sees the rings of its years, but those of a slab lie in its rim.
    const auto grow = [&](Edge& edge, const Ring& ring, double around, bool is_level) {
        constexpr double kWidest = 8;
        const double aside = std::sin(around) * ring.radius, before = std::cos(around) * ring.radius * flat;
        edge.cut = paint.fibres == Fibres::kCutEnd || (is_level && is_log && widest < kWidest);
        if (edge.cut) edge.wood = {aside, before};
        else if (is_level) edge.wood = {aside + begins.along, before + begins.across};
        else if (is_log) edge.wood = {ring.z + begins.along, around * ring.radius + begins.across};
        else edge.wood = {around * ring.radius + begins.along, ring.z + begins.across};
    };
    const auto add_piece = [&](int piece) {
        const bool is_level = std::fabs(way_of(piece).y) > 0.75;
        // From the far side around both sides to the near one
        for (int i = 0; i < half; i++) {
            for (const double side : {-1.0, 1.0}) {
                const double from = -kPi / 2 + side * kPi * i / half, to = -kPi / 2 + side * kPi * (i + 1) / half;
                const double first = side > 0 ? to : from, second = side > 0 ? from : to;
                Edge edges[] = {edge_of(piece, true, first), edge_of(piece, true, second), edge_of(piece, false, second), edge_of(piece, false, first)};
                const double turns[] = {first, second, second, first};
                for (int k = 0; k < 4 && grows(paint); k++) grow(edges[k], all[static_cast<size_t>(piece + (k < 2))], side * kPi - (turns[k] + kPi / 2), is_level);
                keep(edges);
                put_kept(paint, false);
            }
        }
    };
    for (int piece = count - 2; piece >= top; piece--) add_piece(piece);
    for (int piece = 0; piece < top; piece++) add_piece(piece);
}

void Modeller::ball(const Vector& middle, const Vector& size, const Paint& paint, Ball part) {
    light_from(middle.z - size.z, middle.z + size.z, paint);
    cut_timber(middle - size, middle + size, paint);
    const bool small = std::max({size.x, size.y, size.z}) < kSmall;
    const int half = (fine_ ? 7 : 5) - 2 * small, rows = (fine_ ? 6 : 4) - (fine_ ? 2 : 1) * small;
    const auto edge_of = [&](int column, int row) {
        const double angle = kPi * column / half, up = kPi * row / rows - kPi / 2, out = std::cos(up);
        const Vector way{std::cos(angle) * out, std::sin(angle) * out, -std::sin(up)};
        Edge edge;
        edge.at = {middle.x + way.x * size.x, middle.y + way.y * size.y, middle.z + way.z * size.z};
        edge.facing = facing_of({way.x / size.x, way.y / size.y, way.z / size.z});
        return edge;
    };
    // Keep the original latitudes and normals, including the strip across the equator for odd row counts.
    const int shown = part == kStud && AllAround::is_on() ? (rows + 1) / 2 : rows;
    for (int row = 0; row < shown; row++) {
        for (int column = 0; column < 2 * half; column++) keep({edge_of(column + 1, row), edge_of(column, row), edge_of(column, row + 1), edge_of(column + 1, row + 1)});
    }
    put_kept(paint);
}

// --- Rods ------------------------------------------------------------------------------------------------------------

void Modeller::rod(std::initializer_list<Knot> knots, const Paint& paint) { rod(std::vector<Knot>(knots), paint); }

void Modeller::rod(const std::vector<Knot>& knots, const Paint& paint) {
    if (knots.size() < 2) return;
    // More of them on the curve through the given ones, and a round end on both sides
    std::vector<Knot> all;
    const auto of = [&](int i) { return knots[static_cast<size_t>(std::clamp(i, 0, static_cast<int>(knots.size()) - 1))]; };
    const int steps = fine_ && knots.size() > 2 ? (space_.mounted ? 2 : 3) : 1, last = static_cast<int>(knots.size()) - 1;
    for (int i = 0; i < last; i++) {
        const Knot before = of(i - 1), from = of(i), to = of(i + 1), after = of(i + 2);
        for (int step = 0; step < steps; step++) {
            const double t = static_cast<double>(step) / steps;
            const Vector at = (from.at * 2 + (to.at - before.at) * t + (before.at * 2 - from.at * 5 + to.at * 4 - after.at) * (t * t) +
                               (from.at * 3 - before.at - to.at * 3 + after.at) * (t * t * t)) * 0.5;
            all.push_back({at, mix(from.thick, to.thick, t)});
        }
    }
    all.push_back(knots.back());
    const auto add_end = [&](const Knot& end, const Vector& way) {
        std::vector<Knot> round;
        for (const auto& [out, wide] : {Dot{0.6, 0.8}, {0.95, 0.35}}) round.push_back({end.at + way * (end.thick * out), end.thick * wide});
        return round;
    };
    // The ribs of the free-standing bowl end inside the two bands.
    if (fine_ && !(space_.grounded && space_.mounted)) {
        const std::vector<Knot> first = add_end(all.front(), unit(all[0].at - all[1].at)), final = add_end(all.back(), unit(all.back().at - all[all.size() - 2].at));
        all.insert(all.begin(), first.rbegin(), first.rend());
        all.insert(all.end(), final.begin(), final.end());
    }
    bend_rod(all, paint);
}

void Modeller::cord(const Outline& outline, double z, double thick, const Paint& paint, bool joined) {
    std::vector<Knot> all;
    for (const Dot& dot : outline) all.push_back({{dot.x, dot.y, z}, thick});
    if (all.empty()) return;
    all.push_back(all.front());
    bend_rod(all, paint, joined, space_.mounted);
}

void Modeller::bend_rod(const std::vector<Knot>& all, const Paint& paint, bool joined, bool in_surface) {
    double low = 1e9, high = -1e9;
    for (const Knot& knot : all) {
        low = std::min(low, knot.at.z - knot.thick);
        high = std::max(high, knot.at.z + knot.thick);
    }
    light_from(low, high, paint);
    is_timber_ = false;
    const WoodPlace begins = begins_there(space_.place(all.front().at), space_.place(all.back().at) - space_.place(all.front().at));
    const double thickest = std::max_element(all.begin(), all.end(), [](const Knot& a, const Knot& b) { return a.thick < b.thick; })->thick;
    double far = begins.along;
    const bool small = std::all_of(all.begin(), all.end(), [](const Knot& knot) { return knot.thick < kSmall; });
    const int sides = fine_ ? (small ? 6 : 8) : (small ? 4 : 5);
    Vector aside{0, 0, 0};
    std::vector<Edge> rings;
    for (size_t i = 0; i < all.size(); i++) {
        // On a closed rim the first and last rings must bisect the same corner or there is a gap between them.
        const size_t last = all.size() - 1;
        const size_t next = i < last ? i + 1 : joined ? 1 : last, previous = i ? i - 1 : joined ? last - 1 : 0;
        const Vector way = unit(all[next].at - all[previous].at);
        if (i == 0) aside = std::fabs(way.z) < 0.8 ? cross(way, {0, 0, 1}) : cross(way, {0, 1, 0});
        aside = unit(aside - way * dot(aside, way));
        const Vector other = cross(way, aside);
        if (i > 0) far += std::hypot(length(space_.place(all[i].at) - space_.place(all[i - 1].at)), all[i].thick - all[i - 1].thick);
        for (int side = 0; side < sides; side++) {
            const double angle = 2 * kPi * side / sides;
            const Vector out = aside * std::cos(angle) + other * std::sin(angle);
            Edge edge;
            edge.at = all[i].at + out * all[i].thick;
            edge.facing = facing_of(out);
            edge.wood.along = far;
            rings.push_back(edge);
        }
    }
    const auto ring = [&](size_t i, int side) {
        Edge edge = rings[i * static_cast<size_t>(sides) + static_cast<size_t>(side % sides)];
        edge.wood.across = begins.across + 2 * kPi * side / sides * thickest;
        return edge;
    };
    // A level cord starts at its outer edge and runs under the surface for the first half turn.
    const int first = in_surface ? sides / 2 : 0;
    for (size_t i = 0; i + 1 < all.size(); i++) {
        for (int side = first; side < sides; side++) keep({ring(i, side), ring(i, side + 1), ring(i + 1, side + 1), ring(i + 1, side)});
        put_kept(paint);
    }
}

// --- Plates ----------------------------------------------------------------------------------------------------------

void Modeller::plate(const Outline& outline, const Dot& middle, double from, double to, double round, const Paint& paint, double bulge) {
    const int count = static_cast<int>(outline.size());
    round = std::min(round, to - from);
    light_from(from, to, paint);
    Vector least{1e9, 1e9, from}, most{-1e9, -1e9, to};
    for (const Dot& dot : outline) least = {std::min(least.x, dot.x), std::min(least.y, dot.y), from}, most = {std::max(most.x, dot.x), std::max(most.y, dot.y), to};
    cut_timber(least, most, paint);
    const int rounds = rounds_of(round);
    const auto dot_at = [&](int i) { return outline[static_cast<size_t>((i % count + count) % count)]; };
    // The way out between two of its sides
    const auto way_of = [&](int i) {
        const Dot before = dot_at(i - 1), here = dot_at(i), after = dot_at(i + 1);
        const auto out = [](const Dot& a, const Dot& b) {
            const double size = std::max(std::hypot(b.x - a.x, b.y - a.y), 1e-6);
            return Dot{(b.y - a.y) / size, (a.x - b.x) / size};
        };
        const Dot one = out(before, here), other = out(here, after);
        const double x = one.x + other.x, y = one.y + other.y, size = std::max(std::hypot(x, y), 0.3);
        return Dot{x / size, y / size};
    };
    const auto shown = [&](Edge& edge) {
        edge.shows = has_picture_;
        edge.column = is_moved_ ? mix(picture_.left, picture_.right, (edge.at.x - where_.left) / (where_.right - where_.left)) : edge.at.x;
        edge.row = is_moved_ ? mix(picture_.top, picture_.bottom, (edge.at.y - where_.top) / (where_.bottom - where_.top)) : edge.at.y;
    };
    const auto edge_of = [&](int i, int row) {
        const Dot here = dot_at(i), way = way_of(i);
        Edge edge;
        const double up = kPi / 2 * (1 - static_cast<double>(std::min(row, rounds)) / rounds), out = std::cos(up), rise = std::sin(up);
        edge.at = {here.x - way.x * round * (1 - out), here.y - way.y * round * (1 - out), row > rounds ? from : to - round + rise * round};
        edge.facing = facing_of({way.x * out, way.y * out, rise});
        edge.light = row == 0 || row > rounds ? 1 : kWorn;
        if (row <= rounds) shown(edge);
        return edge;
    };
    for (int i = 0; i < count; i++) {
        for (int row = 0; row <= rounds; row++) keep({edge_of(i + 1, row), edge_of(i, row), edge_of(i, row + 1), edge_of(i + 1, row + 1)});
    }
    put_kept(paint);
    if (AllAround::is_on()) {
        std::vector<Vector> back;
        for (const Dot& dot : outline) back.push_back({dot.x, dot.y, from});
        put_back(back, {middle.x, middle.y, from}, paint);
    }
    // Its front: a ring of faces around the middle for each step of the bulge
    const int rings = bulge > 0 && fine_ ? 3 : 1;
    const auto inner = [&](int i, int ring) {
        const Edge outer = edge_of(i, 0);
        const double part = static_cast<double>(ring) / rings, x = mix(outer.at.x, middle.x, part), y = mix(outer.at.y, middle.y, part);
        Edge edge;
        edge.at = {x, y, to + bulge * (1 - (1 - part) * (1 - part))};
        const double wide = std::max(std::hypot(outer.at.x - middle.x, outer.at.y - middle.y), 0.1), steep = 2 * bulge * (1 - part) / wide;
        edge.facing = facing_of({(outer.at.x - middle.x) / wide * steep, (outer.at.y - middle.y) / wide * steep, 1});
        shown(edge);
        return edge;
    };
    for (int ring = 0; ring < rings; ring++) {
        // The last ring comes to a single point. Two neighbouring triangles share one quad.
        if (ring + 1 == rings && (space_.mounted || space_.grounded)) {
            for (int i = 0; i < count; i += 2) {
                put({inner(i, ring), inner(i + 1, ring), inner(std::min(i + 2, count), ring), inner(i, ring + 1)}, paint);
            }
        } else {
            for (int i = 0; i < count; i++) put({inner(i, ring), inner(i + 1, ring), inner(i + 1, ring + 1), inner(i, ring + 1)}, paint);
        }
    }
    has_picture_ = false;
}

void Modeller::rock(const Outline& outline, const Vector& peak, double from, double to, const Paint& paint) {
    constexpr double kIn = 0.22;  // so much narrower where its sides end
    const int count = static_cast<int>(outline.size());
    light_from(from, peak.z, paint);
    cut_timber({peak.x - 4, peak.y - 4, from}, {peak.x + 4, peak.y + 4, peak.z}, paint);
    const auto place = [&](int i, bool upper) {
        const Dot& dot = outline[static_cast<size_t>(i % count)];
        return upper ? Vector{mix(dot.x, peak.x, kIn), mix(dot.y, peak.y, kIn), to} : Vector{dot.x, dot.y, from};
    };
    const auto add = [&](const Vector (&at)[4]) {
        const Vector way = cross(space_.place(at[2]) - space_.place(at[0]), space_.place(at[3]) - space_.place(at[1]));
        if (length(way) < 1e-6) return;
        Edge edges[4];
        for (int i = 0; i < 4; i++) {
            edges[i].at = at[i];
            edges[i].facing = unit(way);
        }
        keep(edges);
    };
    for (int i = 0; i < count; i++) {
        add({place(i + 1, true), place(i, true), place(i, false), place(i + 1, false)});
        add({place(i, true), place(i + 1, true), peak, peak});
    }
    put_kept(paint);
    std::vector<Vector> back;
    for (int i = 0; i < count; i++) back.push_back(place(i, false));
    put_back(back, {peak.x, peak.y, from}, paint);
}

}  // namespace beyond
