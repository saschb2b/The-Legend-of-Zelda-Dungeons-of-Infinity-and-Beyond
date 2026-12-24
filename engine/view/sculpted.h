// What is carved out of one stone: a face, which is a surface whose height is a function of the place, and an arch. What is worn, painted or cut
// into them lies on the same surface and follows it. So a brow or a lip is a part of its head, and not a stick that lies on it.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/modeller.h"

namespace beyond {

// A place of a line, and how far the line goes to both sides there
struct Stroke {
    double x, y, wide;
};
using Strokes = std::vector<Stroke>;

// A bump or a hollow that has no edge: one in its middle, and nothing far from it
inline double swell(double x, double y, double wide, double tall) { return std::exp(-(x * x) / (wide * wide) - (y * y) / (tall * tall)); }

// One on a line, and less and less beside it
inline double ridge(const Strokes& strokes, double x, double y) {
    double most = 0;
    for (size_t i = 0; i + 1 < strokes.size(); i++) {
        const Stroke &from = strokes[i], &until = strokes[i + 1];
        const double across = until.x - from.x, down = until.y - from.y, part = std::clamp(((x - from.x) * across + (y - from.y) * down) / (across * across + down * down), 0.0, 1.0);
        const double wide = from.wide + (until.wide - from.wide) * part;
        most = std::max(most, swell(x - from.x - across * part, y - from.y - down * part, wide, wide));
    }
    return most;
}

template <typename High>
class Sculpted {
public:
    // `high(x, y)` is how far it stands out of the wall.
    Sculpted(Modeller& to, High high) : to_(to), high_(high) {}

    // All of it: as far as `half` to both sides, from the line `top(x)` down to `bottom(x)`. Its edge goes back to the wall, and that is
    // further away below, as a face looks up.
    template <typename Top, typename Bottom>
    void body(double half, const Top& top, const Bottom& bottom, const Modeller::Paint& paint) {
        const int columns = to_.is_fine() ? 28 : 12, rows = to_.is_fine() ? 20 : 8;
        to_.surface(columns + 2, rows + 2, paint, [&](double across, double below) {
            const double x = std::clamp((across * (columns + 2) - 1) / columns * 2 - 1, -1.0, 1.0) * half, down = std::clamp((below * (rows + 2) - 1) / rows, 0.0, 1.0);
            const double y = top(x) + (bottom(x) - top(x)) * down;
            const bool is_edge = across <= 0 || across >= 1 || below <= 0 || below >= 1;
            return Vector{x, y, is_edge ? -0.3 - 2.7 * down : high_(x, y)};
        });
    }
    void line(const Strokes& strokes, const Modeller::Paint& paint, double over = 0.14) {
        const int last = static_cast<int>(strokes.size()) - 1;
        to_.surface(to_.is_fine() ? last * 3 : last, 1, even(paint), [&](double across, double below) {
            const auto at = [&](double where) {
                const double inside = std::clamp(where, 0.0, static_cast<double>(last));
                const size_t number = std::min(static_cast<size_t>(inside), static_cast<size_t>(last - 1));
                const double part = inside - static_cast<double>(number);
                const Stroke &one = strokes[number], &next = strokes[number + 1];
                return Stroke{one.x + (next.x - one.x) * part, one.y + (next.y - one.y) * part, one.wide + (next.wide - one.wide) * part};
            };
            const Stroke here = at(across * last), before = at(across * last - 0.4), after = at(across * last + 0.4);
            const double way = std::hypot(after.x - before.x, after.y - before.y), aside = here.wide * (2 * below - 1);
            const double x = here.x - (after.y - before.y) / way * aside, y = here.y + (after.x - before.x) / way * aside;
            return Vector{x, y, high_(x, y) + over};
        });
    }
    // Its edge is worn: there it is between its own tone and that of the stone.
    void worn_line(const Strokes& strokes, const Modeller::Paint& paint, double over = 0.14) {
        Strokes wider(strokes);
        for (Stroke& stroke : wider) stroke.wide = stroke.wide * 1.25 + 0.2;
        Modeller::Paint less = paint;
        less.light *= 0.84;
        line(wider, less, over);
        line(strokes, paint, over + 0.05);
    }
    void two_worn_lines(const Strokes& left, const Modeller::Paint& paint, double over = 0.14) {
        Strokes right(left);
        for (Stroke& stroke : right) stroke.x = -stroke.x;
        worn_line(left, paint, over);
        worn_line(right, paint, over);
    }
    // The left one of two, and the other with it
    void two_lines(const Strokes& left, const Modeller::Paint& paint, double over = 0.14) {
        Strokes right(left);
        for (Stroke& stroke : right) stroke.x = -stroke.x;
        line(left, paint, over);
        line(right, paint, over);
    }
    // An oval, turned as the hands of a clock go
    void patch(const Dot& middle, double wide, double tall, const Modeller::Paint& paint, double over = 0.14, double turn = 0) {
        to_.surface(to_.is_fine() ? 16 : 8, to_.is_fine() ? 2 : 1, even(paint), [&](double across, double below) {
            const double angle = 2 * 3.14159265358979 * across, x = std::sin(angle) * wide * (1 - below), y = -std::cos(angle) * tall * (1 - below);
            const double at_x = middle.x + x * std::cos(turn) - y * std::sin(turn), at_y = middle.y + x * std::sin(turn) + y * std::cos(turn);
            return Vector{at_x, at_y, high_(at_x, at_y) + over};
        });
    }
    void two_patches(const Dot& left, double wide, double tall, const Modeller::Paint& paint, double over = 0.14, double turn = 0) {
        patch(left, wide, tall, paint, over, turn);
        patch({-left.x, left.y}, wide, tall, paint, over, -turn);
    }
    // All that a closed line goes around, which the hands of a clock do too. Everything of it is seen from its middle.
    void inside(const Strokes& around, const Dot& middle, const Modeller::Paint& paint, double over = 0.07) {
        const int last = static_cast<int>(around.size()) - 1;
        to_.surface(last, to_.is_fine() ? 3 : 1, even(paint), [&](double across, double below) {
            const Stroke& edge = around[static_cast<size_t>(std::lround(across * last))];
            const double x = edge.x + (middle.x - edge.x) * below, y = edge.y + (middle.y - edge.y) * below;
            return Vector{x, y, high_(x, y) + over};
        });
    }
    void two_insides(const Strokes& left, const Dot& middle, const Modeller::Paint& paint, double over = 0.07) {
        Strokes right(left.rbegin(), left.rend());
        for (Stroke& stroke : right) stroke.x = -stroke.x;
        inside(left, middle, paint, over);
        inside(right, {-middle.x, middle.y}, paint, over);
    }
    double high(double x, double y) const { return high_(x, y); }

private:
    // What lies on it has no foot of its own that would be darker.
    static Modeller::Paint even(Modeller::Paint paint) {
        paint.foot = 1;
        return paint;
    }

    Modeller& to_;
    High high_;
};

// A round stone that goes along a path on the wall as the hands of a clock do: the front half of a pipe. A place on it is counted in the dots of
// the path, and an angle goes from its front to its inner side.
class Arch {
public:
    Arch(Modeller& to, const Outline& path, bool is_closed, double z, double thick) : to_(to), path_(path), is_closed_(is_closed), z_(z), thick_(thick) {}

    void body(const Modeller::Paint& paint) {
        const int parts = static_cast<int>(path_.size()) - (is_closed_ ? 0 : 1);
        lay(0, parts, -1.75, 1.75, 0, to_.is_fine() ? parts * 4 : parts * 2, to_.is_fine() ? 10 : 5, paint);
    }
    // A thin line across it, between two stones
    void joint(double where, const Modeller::Paint& paint) {
        const double part = 0.24 / std::hypot(spot(where + 0.5).x - spot(where - 0.5).x, spot(where + 0.5).y - spot(where - 0.5).y);
        lay(where - part, where + part, -1.4, 1.4, 0.06, 1, to_.is_fine() ? 8 : 4, paint);
    }
    void line(double from, double until, double angle, double wide, const Modeller::Paint& paint) {
        const double half = wide / thick_;
        lay(from, until, angle - half, angle + half, 0.1, static_cast<int>((until - from) * (to_.is_fine() ? 4 : 2)), 1, paint);
    }

private:
    // On a curve through the dots of the path
    Dot spot(double where) const {
        const int number = static_cast<int>(std::floor(where)), count = static_cast<int>(path_.size());
        const auto of = [&](int i) { return path_[static_cast<size_t>(is_closed_ ? (i % count + count) % count : std::clamp(i, 0, count - 1))]; };
        const Dot before = of(number - 1), from = of(number), until = of(number + 1), after = of(number + 2);
        const double t = where - number;
        const auto mixed = [&](double a, double b, double c, double d) { return (b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * t * t + (b * 3 - a - c * 3 + d) * t * t * t) * 0.5; };
        return {mixed(before.x, from.x, until.x, after.x), mixed(before.y, from.y, until.y, after.y)};
    }
    void lay(double from, double until, double first, double last, double over, int columns, int rows, Modeller::Paint paint) {
        if (over > 0) paint.foot = 1;
        to_.surface(columns, rows, paint, [&](double across, double below) {
            const double where = from + (until - from) * across, angle = first + (last - first) * below, aside = std::sin(angle) * (thick_ + over);
            const Dot here = spot(where), back = spot(where - 0.1), ahead = spot(where + 0.1);
            const double way = std::max(std::hypot(ahead.x - back.x, ahead.y - back.y), 1e-6);
            return Vector{here.x - (ahead.y - back.y) / way * aside, here.y + (ahead.x - back.x) / way * aside, z_ + std::cos(angle) * (thick_ + over)};
        });
    }

    Modeller& to_;
    Outline path_;
    bool is_closed_;
    double z_, thick_;
};

}  // namespace beyond
