#include "view/modeller.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/solids.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr Vector kViewer{0, 0.559, 0.829};
constexpr double kBeside = 0.38;  // the picture shows things from a little to the left or the right, too
constexpr double kWorn = 1.10;    // an edge is lighter than what lies around it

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
ModelSpace ModelSpace::upright(const Vector& from) const {
    ModelSpace other = *this;
    other.corner = place(from);
    other.down = out * -1;
    other.out = down;
    other.light = light + light_down * from.y + light_out * from.z;
    other.light_down = -light_out;
    other.light_out = light_down;
    return other;
}

ModelSpace ModelSpace::leaning(const Vector& from, double back) const {
    const double far = std::sin(back), high = std::cos(back);
    ModelSpace other = *this;
    other.corner = place(from);
    other.down = down * far - out * high;
    other.out = down * high + out * far;
    other.light = light + light_down * from.y + light_out * from.z;
    other.light_down = light_down * far - light_out * high;
    other.light_out = light_down * high + light_out * far;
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
    return edge.light * paint.light * own * above;
}

void Modeller::put(const Edge (&around)[4], const Paint& paint) {
    constexpr double kInset = 0.13;  // keeps the pixels beside a picture out of it
    constexpr int kOrder[] = {0, 1, 3, 2};
    const bool shows = around[0].shows && around[1].shows && around[2].shows && around[3].shows;
    for (const int i : kOrder) {
        const Edge& edge = around[i];
        const Vector at = space_.place(edge.at);
        double column = std::floor(paint.column) + 0.5, row = std::floor(paint.row) + 0.5;
        if (shows) {
            column = std::clamp(edge.column, picture_.left + kInset, picture_.right - kInset);
            row = std::clamp(edge.row, picture_.top + kInset, picture_.bottom - kInset);
        }
        const double u = space_.u + space_.right_u * column + space_.down_u * row, v = space_.v + space_.right_v * column + space_.down_v * row;
        to_.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z),
                       body_colour(edge.facing.x, edge.facing.y, 255 * light_of(edge, paint), paint.matter | paint.flags), static_cast<float>(u),
                       static_cast<float>(v + (shows ? 0 : kPlain))});
    }
}

void Modeller::keep(const Edge (&around)[4]) {
    const Vector a = space_.place(around[0].at), b = space_.place(around[1].at), c = space_.place(around[2].at), d = space_.place(around[3].at);
    const Vector way = cross(c - a, d - b);
    if (length(way) < 1e-6) return;
    const double turned = turned_by(unit(way));
    if (turned < 0.01) return;
    kept_.push_back({{around[0], around[1], around[2], around[3]}, turned});
}

void Modeller::put_kept(const Paint& paint) {
    std::stable_sort(kept_.begin(), kept_.end(), [](const Face& a, const Face& b) { return a.turned < b.turned; });
    for (const Face& face : kept_) put(face.edges, paint);
    kept_.clear();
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
void Modeller::put_grid(const Paint& paint) {
    const auto depth = [&](int column, int row) { return depth_of(space_.place(grid(column, row).at)); };
    const bool down = depth(0, 0) + depth(columns_, 0) < depth(0, rows_) + depth(columns_, rows_);
    const bool right = depth(0, 0) + depth(0, rows_) < depth(columns_, 0) + depth(columns_, rows_);
    for (int i = 0; i < rows_; i++) {
        for (int k = 0; k < columns_; k++) {
            const int row = down ? i : rows_ - 1 - i, column = right ? k : columns_ - 1 - k;
            put({grid(column, row), grid(column + 1, row), grid(column + 1, row + 1), grid(column, row + 1)}, paint);
        }
    }
    has_picture_ = false;
}

// --- Blocks ----------------------------------------------------------------------------------------------------------

void Modeller::block(const Vector& from, const Vector& to, double round, const Paint& paint, double bulge) {
    tapered({from.x, from.y, to.x, to.y, from.z}, {from.x, from.y, to.x, to.y, to.z}, round, paint, bulge);
}

void Modeller::tapered(const Level& foot, const Level& top, double round, const Paint& paint, double bulge) {
    const double high = top.z - foot.z, half = std::min(top.right - top.left, top.bottom - top.top) / 2;
    round = std::min({round, half, high});
    light_from(foot.z, top.z, paint);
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
            edge.facing = space_.way({way.x * out, way.y * out, rise + way.lean * out});
            edge.light = row == 0 ? 1 : kWorn;
            edge.shows = has_picture_;
        } else {
            edge.at = {way.foot_x + way.x * round, way.foot_y + way.y * round, foot.z};
            edge.facing = space_.way({way.x, way.y, way.lean});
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
    // Its top
    const int pieces = bulge > 0 ? (fine_ ? 4 : 2) : 1;
    begin_grid(pieces, pieces);
    for (int row = 0; row <= pieces; row++) {
        for (int column = 0; column <= pieces; column++) {
            const double across = static_cast<double>(column) / pieces, below = static_cast<double>(row) / pieces, a = across * 2 - 1, b = below * 2 - 1;
            const double wide = top.right - top.left - 2 * round, deep = top.bottom - top.top - 2 * round;
            Edge& edge = grid(column, row);
            edge.at = {top.left + round + across * wide, top.top + round + below * deep, top.z + bulge * (1 - a * a) * (1 - b * b)};
            edge.facing = space_.way({bulge * 4 * a * (1 - b * b) / std::max(wide, 0.1), bulge * 4 * b * (1 - a * a) / std::max(deep, 0.1), 1});
            edge.shows = has_picture_;
            edge.column = mix(picture_.left, picture_.right, (edge.at.x - top.left) / (top.right - top.left));
            edge.row = mix(picture_.top, picture_.bottom, (edge.at.y - top.top) / (top.bottom - top.top));
        }
    }
    put_grid(paint);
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
    const int half = fine_ ? (widest > 8 ? 14 : widest > 3 ? 10 : 7) : (widest > 8 ? 8 : 5);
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
        edge.facing = space_.way({std::cos(angle) * way.x * flat, std::sin(angle) * way.x, way.y * flat});
        return edge;
    };
    const auto add_piece = [&](int piece) {
        // From the far side around both sides to the near one
        for (int i = 0; i < half; i++) {
            for (const double side : {-1.0, 1.0}) {
                const double from = -kPi / 2 + side * kPi * i / half, to = -kPi / 2 + side * kPi * (i + 1) / half;
                const double first = side > 0 ? to : from, second = side > 0 ? from : to;
                keep({edge_of(piece, true, first), edge_of(piece, true, second), edge_of(piece, false, second), edge_of(piece, false, first)});
                for (const Face& face : kept_) put(face.edges, paint);
                kept_.clear();
            }
        }
    };
    for (int piece = count - 2; piece >= top; piece--) add_piece(piece);
    for (int piece = 0; piece < top; piece++) add_piece(piece);
}

void Modeller::ball(const Vector& middle, const Vector& size, const Paint& paint) {
    light_from(middle.z - size.z, middle.z + size.z, paint);
    const int half = fine_ ? 7 : 5, rows = fine_ ? 6 : 4;
    const auto edge_of = [&](int column, int row) {
        const double angle = kPi * column / half, up = kPi * row / rows - kPi / 2, out = std::cos(up);
        const Vector way{std::cos(angle) * out, std::sin(angle) * out, -std::sin(up)};
        Edge edge;
        edge.at = {middle.x + way.x * size.x, middle.y + way.y * size.y, middle.z + way.z * size.z};
        edge.facing = space_.way({way.x / size.x, way.y / size.y, way.z / size.z});
        return edge;
    };
    for (int row = 0; row < rows; row++) {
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
    const int steps = fine_ && knots.size() > 2 ? 3 : 1, last = static_cast<int>(knots.size()) - 1;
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
    if (fine_) {
        const std::vector<Knot> first = add_end(all.front(), unit(all[0].at - all[1].at)), final = add_end(all.back(), unit(all.back().at - all[all.size() - 2].at));
        all.insert(all.begin(), first.rbegin(), first.rend());
        all.insert(all.end(), final.begin(), final.end());
    }
    bend_rod(all, paint);
}

void Modeller::cord(const Outline& outline, double z, double thick, const Paint& paint) {
    std::vector<Knot> all;
    for (const Dot& dot : outline) all.push_back({{dot.x, dot.y, z}, thick});
    if (all.empty()) return;
    all.push_back(all.front());
    bend_rod(all, paint);
}

void Modeller::bend_rod(const std::vector<Knot>& all, const Paint& paint) {
    double low = 1e9, high = -1e9;
    for (const Knot& knot : all) {
        low = std::min(low, knot.at.z - knot.thick);
        high = std::max(high, knot.at.z + knot.thick);
    }
    light_from(low, high, paint);
    const int sides = fine_ ? 8 : 5;
    Vector aside{0, 0, 0};
    std::vector<Edge> rings;
    for (size_t i = 0; i < all.size(); i++) {
        const Vector way = unit(all[std::min(i + 1, all.size() - 1)].at - all[i > 0 ? i - 1 : 0].at);
        if (i == 0) aside = std::fabs(way.z) < 0.8 ? cross(way, {0, 0, 1}) : cross(way, {0, 1, 0});
        aside = unit(aside - way * dot(aside, way));
        const Vector other = cross(way, aside);
        for (int side = 0; side < sides; side++) {
            const double angle = 2 * kPi * side / sides;
            const Vector out = aside * std::cos(angle) + other * std::sin(angle);
            Edge edge;
            edge.at = all[i].at + out * all[i].thick;
            edge.facing = space_.way(out);
            rings.push_back(edge);
        }
    }
    const auto ring = [&](size_t i, int side) { return rings[i * static_cast<size_t>(sides) + static_cast<size_t>(side % sides)]; };
    for (size_t i = 0; i + 1 < all.size(); i++) {
        for (int side = 0; side < sides; side++) keep({ring(i, side), ring(i, side + 1), ring(i + 1, side + 1), ring(i + 1, side)});
        put_kept(paint);
    }
}

// --- Plates ----------------------------------------------------------------------------------------------------------

void Modeller::plate(const Outline& outline, const Dot& middle, double from, double to, double round, const Paint& paint, double bulge) {
    const int count = static_cast<int>(outline.size());
    round = std::min(round, to - from);
    light_from(from, to, paint);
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
        edge.column = edge.at.x;
        edge.row = edge.at.y;
    };
    const auto edge_of = [&](int i, int row) {
        const Dot here = dot_at(i), way = way_of(i);
        Edge edge;
        const double up = kPi / 2 * (1 - static_cast<double>(std::min(row, rounds)) / rounds), out = std::cos(up), rise = std::sin(up);
        edge.at = {here.x - way.x * round * (1 - out), here.y - way.y * round * (1 - out), row > rounds ? from : to - round + rise * round};
        edge.facing = space_.way({way.x * out, way.y * out, rise});
        edge.light = row == 0 || row > rounds ? 1 : kWorn;
        if (row <= rounds) shown(edge);
        return edge;
    };
    for (int i = 0; i < count; i++) {
        for (int row = 0; row <= rounds; row++) keep({edge_of(i + 1, row), edge_of(i, row), edge_of(i, row + 1), edge_of(i + 1, row + 1)});
    }
    put_kept(paint);
    // Its front: a ring of faces around the middle for each step of the bulge
    const int rings = bulge > 0 && fine_ ? 3 : 1;
    const auto inner = [&](int i, int ring) {
        const Edge outer = edge_of(i, 0);
        const double part = static_cast<double>(ring) / rings, x = mix(outer.at.x, middle.x, part), y = mix(outer.at.y, middle.y, part);
        Edge edge;
        edge.at = {x, y, to + bulge * (1 - (1 - part) * (1 - part))};
        const double wide = std::max(std::hypot(outer.at.x - middle.x, outer.at.y - middle.y), 0.1), steep = 2 * bulge * (1 - part) / wide;
        edge.facing = space_.way({(outer.at.x - middle.x) / wide * steep, (outer.at.y - middle.y) / wide * steep, 1});
        shown(edge);
        return edge;
    };
    for (int ring = 0; ring < rings; ring++) {
        for (int i = 0; i < count; i++) put({inner(i, ring), inner(i + 1, ring), inner(i + 1, ring + 1), inner(i, ring + 1)}, paint);
    }
    has_picture_ = false;
}

}  // namespace beyond
