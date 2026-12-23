// Points, directions and simple shapes in numbers alone. Angles are in degrees against the clock, while y grows downwards.
// The collisions of instances are elsewhere (world/shapes.h).
#include <algorithm>
#include <cmath>

#include "core/single.h"
#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

Value lengthdir_x(Call& call) { return single::lengthdir_x(call.single(0), call.single(1)); }
Value lengthdir_y(Call& call) { return single::lengthdir_y(call.single(0), call.single(1)); }
Value point_direction(Call& call) { return single::direction(call.single(0), call.single(1), call.single(2), call.single(3)); }
Value point_distance(Call& call) { return single::length(call.single(2) - call.single(0), call.single(3) - call.single(1)); }
Value angle_difference(Call& call) { return single::angle_difference(call.single(0), call.single(1)); }
Value dot_product(Call& call) { return call.real(0) * call.real(2) + call.real(1) * call.real(3); }

struct Point {
    double x, y;
};
Point point(Call& call, int i) { return {call.real(i), call.real(i + 1)}; }

// A rectangle with its sides. It holds what lies on them.
struct Box {
    Point first, last;
    bool has(Point p) const { return p.x >= first.x && p.x <= last.x && p.y >= first.y && p.y <= last.y; }
    Point nearest(Point p) const { return {std::clamp(p.x, first.x, last.x), std::clamp(p.y, first.y, last.y)}; }
};
Box box(Call& call, int i) {
    const Point a = point(call, i), b = point(call, i + 2);
    return {{std::min(a.x, b.x), std::min(a.y, b.y)}, {std::max(a.x, b.x), std::max(a.y, b.y)}};
}

bool is_near(Point a, Point b, double distance) { return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) <= distance * distance; }

struct Triangle {
    Point corners[3];

    // On which side of each edge a point lies: all on the same one, or on an edge, is inside.
    bool has(Point p) const {
        bool left = false, right = false;
        for (int i = 0; i < 3; i++) {
            const Point a = corners[i], b = corners[(i + 1) % 3];
            const double side = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
            left |= side < 0, right |= side > 0;
        }
        return !(left && right);
    }
};
Triangle triangle(Call& call, int i) { return {{point(call, i), point(call, i + 2), point(call, i + 4)}}; }

// Whether the line between two points has a part in the box: cuts off what lies outside of each side.
bool crosses(const Box& box, Point a, Point b) {
    double from = 0, to = 1;
    const auto cut = [&](double start, double length, double low, double high) {
        if (length == 0) return start >= low && start <= high;
        const double one = (low - start) / length, other = (high - start) / length;
        from = std::max(from, std::min(one, other)), to = std::min(to, std::max(one, other));
        return from <= to;
    };
    return cut(a.x, b.x - a.x, box.first.x, box.last.x) && cut(a.y, b.y - a.y, box.first.y, box.last.y);
}

Value point_in_rectangle(Call& call) {
    const Point p = point(call, 0);
    return p.x >= call.real(2) && p.x <= call.real(4) && p.y >= call.real(3) && p.y <= call.real(5) ? 1 : 0;
}
Value point_in_circle(Call& call) { return is_near(point(call, 0), point(call, 2), call.real(4)) ? 1 : 0; }
Value point_in_triangle(Call& call) { return triangle(call, 2).has(point(call, 0)) ? 1 : 0; }

// The first rectangle against a second shape: 0 they do not touch, 1 it lies in the shape, 2 only a part of it does.
Value rectangle_in_rectangle(Call& call) {
    const Box source = box(call, 0), shape = box(call, 4);
    if (shape.has(source.first) && shape.has(source.last)) return 1;
    const bool touches = source.first.x <= shape.last.x && source.last.x >= shape.first.x && source.first.y <= shape.last.y && source.last.y >= shape.first.y;
    return touches ? 2 : 0;
}

// The same with a shape that has corners elsewhere: `has` for a point, `touches` for the box as a whole.
template <typename Has>
int part_inside(const Box& source, bool touches, Has&& has) {
    if (has(source.first) && has({source.last.x, source.first.y}) && has({source.first.x, source.last.y}) && has(source.last)) return 1;
    return touches ? 2 : 0;
}
Value rectangle_in_circle(Call& call) {
    const Box source = box(call, 0);
    const Point middle = point(call, 4);
    const double radius = call.real(6);
    return part_inside(source, is_near(source.nearest(middle), middle, radius), [&](Point p) { return is_near(p, middle, radius); });
}
Value rectangle_in_triangle(Call& call) {
    const Box source = box(call, 0);
    const Triangle shape = triangle(call, 4);
    bool touches = shape.has(source.first);
    for (int i = 0; i < 3; i++) touches |= crosses(source, shape.corners[i], shape.corners[(i + 1) % 3]);
    return part_inside(source, touches, [&](Point p) { return shape.has(p); });
}

const Function point_functions[] = {
    {"lengthdir_x", 2, 2, lengthdir_x},
    {"lengthdir_y", 2, 2, lengthdir_y},
    {"point_direction", 4, 4, point_direction},
    {"point_distance", 4, 4, point_distance},
    {"angle_difference", 2, 2, angle_difference},
    {"dot_product", 4, 4, dot_product},
    {"point_in_rectangle", 6, 6, point_in_rectangle},
    {"point_in_circle", 5, 5, point_in_circle},
    {"point_in_triangle", 8, 8, point_in_triangle},
    {"rectangle_in_rectangle", 8, 8, rectangle_in_rectangle},
    {"rectangle_in_circle", 7, 7, rectangle_in_circle},
    {"rectangle_in_triangle", 10, 10, rectangle_in_triangle},
};

}  // namespace

void add_point_functions(Scripts& scripts) { scripts.add(point_functions); }

}  // namespace beyond
