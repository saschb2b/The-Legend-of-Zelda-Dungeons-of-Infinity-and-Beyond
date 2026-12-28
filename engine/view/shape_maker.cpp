#include "view/shape_maker.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "view/all_around.h"

namespace beyond {

namespace {

using Vector = ShapeMaker::Vector;

constexpr Vector kEye = {0, kTowardsY, kTowardsZ}, kEyeBelow = {0, kTowardsY, -kTowardsZ};
constexpr double kQuarter = 1.5707963;
constexpr double kInset = 0.06;  // keeps the pixels beside a part of a picture out of it

Vector operator+(const Vector& a, const Vector& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vector operator-(const Vector& a, const Vector& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vector operator*(const Vector& a, double much) { return {a.x * much, a.y * much, a.z * much}; }
double dot(const Vector& a, const Vector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector cross(const Vector& a, const Vector& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double length(const Vector& a) { return std::sqrt(dot(a, a)); }
Vector unit(const Vector& a) { return length(a) > 1e-6 ? a * (1 / length(a)) : Vector{}; }
double mix(double from, double to, double part) { return from + (to - from) * part; }

// The way of piece `at` of a line at one of its ends. `along(i)` is that of a whole piece, and `parts[i].edge` how the line goes on there.
template <typename Part, typename Along>
Vector way_at_end(const Part* parts, int pieces, int at, bool at_last, const Along& along) {
    const int beside = at_last ? at + 1 : at - 1;
    if (beside < 0 || beside >= pieces) return along(at);
    if (parts[at].edge == ShapeMaker::kRounded) return along(beside);
    if (parts[at_last ? at + 1 : at].edge != ShapeMaker::kSoft || parts[beside].edge == ShapeMaker::kRounded) return along(at);
    return unit(along(at) + along(beside));
}

}  // namespace

void ShapeMaker::add(const Point& a, const Point& b, const Point& c, const Point& d, Matter::Kind matter, int layer) {
    if (length(cross(d.at - a.at, c.at - b.at)) < 0.003) return;
    Face face{{a, b, c, d}, matter, layer, layer_, -1, -1, 0, 0, 0};
    for (const Point& point : face.corners) {
        face.facing = std::max(face.facing, dot(point.normal, kEye));
        face.below = std::max(face.below, dot(point.normal, kEyeBelow));
        face.x += point.at.x / 4;
        face.y += point.at.y / 4;
        face.z += point.at.z / 4;
    }
    faces_.push_back(face);
}

// --- Around an axis --------------------------------------------------------------------------------------------------

Vector ShapeMaker::way(const Ring& ring, double angle) {
    const double wide = std::max(std::min(ring.corner, ring.wide), 0.05), deep = std::max(std::min(ring.corner, ring.deep), 0.05);
    return unit({std::cos(angle) / wide, std::sin(angle) / deep, 0});
}

// The points go around from corner to corner. Each of these has as many as the next.
Vector ShapeMaker::point(const Ring& ring, int number) const {
    const int quarter = number / (detail_ + 1);
    const double angle = kQuarter * (quarter + static_cast<double>(number % (detail_ + 1)) / detail_);
    const double wide = std::min(ring.corner, ring.wide), deep = std::min(ring.corner, ring.deep);
    return {(quarter == 0 || quarter == 3 ? 1 : -1) * (ring.wide - wide) + wide * std::cos(angle),
            (quarter < 2 ? 1 : -1) * (ring.deep - deep) + deep * std::sin(angle), ring.z};
}

ShapeMaker::Point ShapeMaker::point_of(const Ring& ring, int number, const Vector& along) const {
    const Vector aside = way(ring, kQuarter * (number / (detail_ + 1) + static_cast<double>(number % (detail_ + 1)) / detail_));
    Point made;
    made.at = point(ring, number);
    made.normal = unit({aside.x * along.z, aside.y * along.z, -dot(along, aside)});
    made.light = ring.light;
    made.column = mix(ring.shows.left, ring.shows.right, ring.wide > 0 ? 0.5 + 0.5 * made.at.x / ring.wide : 0.5);
    made.row = mix(ring.shows.top, ring.shows.bottom, ring.deep > 0 ? 0.5 + 0.5 * made.at.y / ring.deep : 0.5);
    return made;
}

void ShapeMaker::turn(const Ring* rings, int count, double x, double y) {
    const int around = 4 * (detail_ + 1);
    for (int i = 0; i + 1 < count; i++) {
        for (int number = 0; number < around; number++) {
            Point corners[4];
            for (int k = 0; k < 4; k++) {
                const bool upper = k < 2;
                const int at = (number + (k % 2 ? 0 : 1)) % around;
                const auto along = [&](int from) { return unit(point(rings[from + 1], at) - point(rings[from], at)); };
                const Ring& ring = rings[upper ? i + 1 : i];
                Point& corner = corners[k];
                corner = point_of(ring, at, way_at_end(rings, count - 1, i, upper, along));
                corner.at = corner.at + Vector{x, y, 0};
                if (ring.shows.right > 0) continue;
                const bool is_covered = rings[i].covered && corner.at.y < y;
                corner.column = is_covered ? x + std::copysign(ring.wide, corner.at.x - x) : corner.at.x;
                corner.row = place_.rows + (is_covered ? y : corner.at.y) * kTowardsZ - corner.at.z * kTowardsY;
            }
            add(corners[0], corners[1], corners[2], corners[3], rings[i].matter);
        }
    }
}

void ShapeMaker::fit(const Window& window, const uint8_t* margins) {
    constexpr double kFar = std::numeric_limits<double>::infinity();
    Window now = {kFar, kFar, -kFar, -kFar};
    for (const Face& face : faces_) {
        for (const Point& point : face.corners) {
            now = {std::min(now.left, point.column), std::min(now.top, point.row), std::max(now.right, point.column), std::max(now.bottom, point.row)};
        }
    }
    for (Face& face : faces_) {
        for (Point& point : face.corners) {
            point.column = mix(window.left, window.right, (point.column - now.left) / (now.right - now.left));
            point.row = mix(window.top, window.bottom, (point.row - now.top) / (now.bottom - now.top));
            if (!margins) continue;
            const double margin = margins[static_cast<int>(point.row)] + kInset;
            point.column = std::clamp(point.column, margin, window.left + window.right - margin);
        }
    }
}

// --- From left to right ----------------------------------------------------------------------------------------------

void ShapeMaker::draw_out(const std::vector<Step>& steps, const Span& span, Matter::Kind matter, double raised, int layer) {
    const int pieces = static_cast<int>(steps.size()) - 1;
    const auto along = [&](int i) {
        const Step &from = steps[static_cast<size_t>(i)], &to = steps[static_cast<size_t>(i + 1)];
        return unit({0, to.y - from.y, to.z - from.z});
    };
    for (int i = 0; i < pieces; i++) {
        Point low[4], high[4];
        for (int k = 0; k < 4; k++) {
            const Step& step = steps[static_cast<size_t>(i + k / 2)];
            const Vector way = way_at_end(steps.data(), pieces, i, k > 1, along);
            Point& point = low[k];
            point.at = {k % 2 ? span.right : span.left, step.y, step.z};
            point.normal = {0, -way.z, way.y};
            point.light = step.light;
            point.column = k % 2 ? span.last - kInset : span.first + kInset;
            point.row = step.row;
            high[k] = point;
            high[k].at = point.at + point.normal * raised;
        }
        add(high[0], high[1], high[2], high[3], matter, layer);
        if (raised <= 0) continue;
        for (const int side : {0, 1}) {
            Point edge[4] = {low[side], high[side], low[side + 2], high[side + 2]};
            for (Point& point : edge) point.normal = {side ? 1.0 : -1.0, 0, 0};
            add(edge[0], edge[1], edge[2], edge[3], matter, layer);
        }
        if (AllAround::is_on() && layer == 0) {
            Point under[4] = {low[1], low[0], low[3], low[2]};
            for (Point& point : under) point.normal = point.normal * -1;
            add(under[0], under[1], under[2], under[3], matter, layer);
        }
        if (i > 0) continue;
        Point back[4] = {low[0], low[1], high[0], high[1]};
        for (Point& point : back) point.normal = along(0) * -1;
        add(back[0], back[1], back[2], back[3], matter, layer);
    }
}

void ShapeMaker::close(const std::vector<Step>& steps, double x, bool right, const Spot& frame, Matter::Kind matter, const Spot& inside, Matter::Kind held) {
    constexpr double kFrame = 0.84;
    const Vector normal = {right ? 1.0 : -1.0, 0, 0}, middle = {x, (steps.front().y + steps.back().y) / 2, steps.front().z / 2};
    const auto point = [&](const Step& step, double part, const Spot& shows) {
        return Point{middle + (Vector{x, step.y, step.z} - middle) * part, normal, step.light * mix(0.8, 1, part), shows.column, shows.row};
    };
    for (size_t i = 0; i + 1 < steps.size(); i++) {
        const Step &from = steps[i], &to = steps[i + 1];
        add(point(from, 1, frame), point(to, 1, frame), point(from, kFrame, frame), point(to, kFrame, frame), matter);
        add(point(from, kFrame, inside), point(to, kFrame, inside), point(from, 0, inside), point(to, 0, inside), held);
    }
}

// The rows of a room go to the south, so its three ways are those of a left hand.
Vector ShapeMaker::facing(const Vector& left, const Vector& right, const Vector& below, const Vector& above) { return unit(cross(above - below, right - left)); }

// --- Cloth, wheels and spikes ----------------------------------------------------------------------------------------

void ShapeMaker::panel(const Pin (&pins)[4], const Vector (&normals)[4], Matter::Kind matter, bool inside) {
    const auto at = [&](int i) { return Point{pins[i].at, normals[i], pins[i].light, pins[i].shows.column, pins[i].shows.row}; };
    const size_t before = faces_.size();
    add(at(0), at(1), at(3), at(2), matter);
    if (faces_.size() > before) faces_.back().inside = inside;
}

void ShapeMaker::spread(const Pin (&pins)[4], double sag, Matter::Kind matter) {
    const int pieces = detail_ + 1;
    const Vector out = unit(cross(pins[1].at - pins[2].at, pins[3].at - pins[0].at));
    const auto place = [&](double a, double b) {
        const Vector above = pins[0].at + (pins[1].at - pins[0].at) * a, below = pins[2].at + (pins[3].at - pins[2].at) * a;
        return above + (below - above) * b - out * (sag * 16 * a * (1 - a) * b * (1 - b));
    };
    const auto point = [&](int column, int row) {
        constexpr double kBeside = 0.01;
        const double a = static_cast<double>(column) / pieces, b = static_cast<double>(row) / pieces;
        const auto mixed = [&](double Spot::*part) {
            return mix(mix(pins[0].shows.*part, pins[1].shows.*part, a), mix(pins[2].shows.*part, pins[3].shows.*part, a), b);
        };
        const Vector normal = unit(cross(place(a + kBeside, b) - place(a - kBeside, b), place(a, b + kBeside) - place(a, b - kBeside)));
        return Point{place(a, b), normal, mix(mix(pins[0].light, pins[1].light, a), mix(pins[2].light, pins[3].light, a), b),
                     mixed(&Spot::column), mixed(&Spot::row)};
    };
    for (int row = 0; row < pieces; row++) {
        for (int column = 0; column < pieces; column++) {
            add(point(column, row), point(column + 1, row), point(column, row + 1), point(column + 1, row + 1), matter);
        }
    }
}

void ShapeMaker::add_spike(const Spike& spike, Matter::Kind matter, int layer) {
    // A thin one of steel turns an edge to us, with one of its sides in the light and the other one not, wherever it points.
    const bool is_edge = spike.cut && matter == Matter::kBlade;
    const bool stick = matter == Matter::kWood && spike.end > 0;
    const bool split = stick && detail_ <= 2;  // at a distance a split log has four broad sides
    const int around = is_edge || split ? 4 : 6;
    const Vector way = unit(spike.tip - spike.foot), aside = unit(cross(way, is_edge ? kEye : Vector{0, 0, 1})), up = cross(aside, way);
    const Vector lit = aside * (dot(aside, {-0.60, -0.20, 0.77}) > 0 ? 1 : -1);
    const double slope = (spike.radius - spike.end) / length(spike.tip - spike.foot);
    const double below = matter == Matter::kBlade ? 0.08 : 0.25;  // so much light is missing at its sides. Polished steel is hardly darker there
    const auto out_at = [&](double number) {
        // Keep two opposite corners of the hexagon when the stick has only four sides.
        const double angle = kQuarter * 4 * number / around + (split ? kQuarter * 2 / 3 : 0);
        return aside * std::cos(angle) + up * std::sin(angle);
    };
    const auto light_at = [&](const Vector& faces) {
        if (is_edge) return dot(faces, lit) > 0 ? 1.0 : 0.38;
        return spike.cut ? 0.80 - 0.20 * faces.x : 1 - below + below * faces.z;
    };
    const auto point = [&](int side, int number, bool at_tip) {
        constexpr double kAside = 0.4;
        const Vector out = out_at(number), faces = spike.cut ? out_at(side + 0.5) : out;
        const Spot& shows = spike.cut ? spike.cut[(faces.x > -kAside) + (faces.x > kAside)] : at_tip ? spike.to : spike.from;
        return Point{at_tip ? spike.tip + out * spike.end : spike.foot + out * spike.radius, unit(faces + way * slope), light_at(faces), shows.column, shows.row};
    };
    // A stick cut across the grain has two flat ends. Two quads fill each hexagon.
    if (stick) {
        for (const bool tip : {false, true}) {
            const Vector normal = way * (tip ? 1 : -1);
            const Spot& spot = tip ? spike.from : spike.to;
            const auto cut = [&](int i) {
                const Vector at = point(0, tip ? -i : i, tip).at;
                return Point{at, normal, light_at(normal), spot.column, spot.row};
            };
            add(cut(0), cut(1), cut(3), cut(2), matter, layer);
            if (!split) add(cut(3), cut(4), cut(0), cut(5), matter, layer);
        }
    }
    for (int i = 0; i < around; i++) add(point(i, i, true), point(i, i + 1, true), point(i, i, false), point(i, i + 1, false), matter, layer);
}

// --- All together ----------------------------------------------------------------------------------------------------

void ShapeMaker::lay_down(bool across, const Vector& to) {
    const auto turned = [&](const Vector& one) { return across ? Vector{one.z, one.x, one.y} : Vector{one.y, one.z, one.x}; };
    std::vector<Face> standing;
    standing.swap(faces_);
    for (Face& face : standing) {
        for (Point& point : face.corners) {
            point.at = turned(point.at) + to;
            point.normal = turned(point.normal);
            point.light *= 0.78 + 0.22 * point.normal.z;
        }
        add(face.corners[0], face.corners[1], face.corners[2], face.corners[3], face.matter, face.layer);
    }
}

void ShapeMaker::add_foot(double x, double y, double wide, double deep, bool round) {
    to_.feet.push_back({place_.x + x, place_.y + y, place_.z, wide, deep, round});
}

void ShapeMaker::lie() { place_.flags |= kLies; }

void ShapeMaker::put(const Face& face, std::vector<Corner>& to) const {
    for (const Point& point : face.corners) {
        // A corner cannot say that it faces down, or up if one sees the thing from below. Then nothing is left of the floor's shade around its foot either.
        const bool is_over = place_.eye[2] < 0;
        const Vector normal = point.normal.z * (is_over ? -1 : 1) < 0 ? unit({point.normal.x, point.normal.y, 0}) : point.normal;
        const double light = std::clamp(is_over ? mix(point.light, 1, 0.75) : point.light, 0.0, 1.0);
        to.push_back({static_cast<float>(place_.x + point.at.x), static_cast<float>(place_.y + point.at.y), static_cast<float>(place_.z + point.at.z),
                      body_colour(normal.x, normal.y, 255 * light, face.matter | place_.flags),
                      static_cast<float>(place_.u + point.column), static_cast<float>(place_.v + point.row)});
    }
    find_small_light(&to[to.size() - 4]);
}

void ShapeMaker::finish() {
    constexpr double kAway = -0.05;  // of something round one sees a little of the pieces that already turn away
    if (place_.mirrored > 0) {
        for (Face& face : faces_) {
            face.x = place_.mirrored - face.x;
            for (Point& point : face.corners) {
                point.at.x = place_.mirrored - point.at.x;
                point.normal.x = -point.normal.x;
                point.column = place_.mirrored - point.column;
            }
        }
    }
    // Of something hollow comes first what turns away: the wall before it hides that.
    const bool is_hollow = std::any_of(faces_.begin(), faces_.end(), [](const Face& face) { return face.inside; });
    const auto hide = [&](const Vector& eye) {
        for (Face& face : faces_) {
            const Point(&corners)[4] = face.corners;
            const Vector out = cross(corners[3].at - corners[0].at, corners[2].at - corners[1].at), meant = corners[0].normal + corners[1].normal + corners[2].normal + corners[3].normal;
            face.hidden = is_hollow && dot(out, eye) * dot(out, meant) <= 0;
        }
    };
    if (const Vector eye{place_.eye[0], place_.eye[1], place_.eye[2]}; length(eye) > 0) {
        // What lies on another face is drawn after it, and before it where both are on the far side. What nobody can see comes first of all.
        constexpr double kOver = 1.5, kFirst = -1000;
        hide(eye);
        for (Face& face : faces_) {
            Vector out;
            for (const Point& point : face.corners) out = out + point.normal;
            face.facing = dot({face.x, face.y, face.z}, eye) + (dot(out, eye) < 0 ? -1 : 1) * face.layer * kOver + (face.hidden ? kFirst : 0);
        }
        std::stable_sort(faces_.begin(), faces_.end(), [](const Face& a, const Face& b) { return a.facing < b.facing; });
        for (const Face& face : faces_) put(face, to_.seen);
        return;
    }
    // Who looks up from below sees what stands on something behind it.
    const auto sort = [&](int way, double towards_z) {
        std::stable_sort(faces_.begin(), faces_.end(), [=](const Face& a, const Face& b) {
            if (a.stands != b.stands) return way * a.stands < way * b.stands;
            if (a.hidden != b.hidden) return a.hidden;
            return a.layer != b.layer ? a.layer < b.layer : a.y * kTowardsY + a.z * towards_z < b.y * kTowardsY + b.z * towards_z;
        });
    };
    hide(kEyeBelow);
    sort(-1, -kTowardsZ);
    for (const Face& face : faces_) {
        if (face.below > kAway) put(face, to_.mirrored);
    }
    hide(kEye);
    sort(1, kTowardsZ);
    for (const Face& face : faces_) put(face, face.facing > kAway || AllAround::is_on() ? to_.seen : to_.behind);
}

}  // namespace beyond
