// How something is turned in space: around which way and how far, as the four numbers in which turns can be put together and mixed.
#pragma once

#include <cmath>

#include "view/vector.h"

namespace beyond {

struct Turn {
    double x = 0, y = 0, z = 0, w = 1;  // half of it: the way times its sine, and its cosine
    bool is_none() const { return x == 0 && y == 0 && z == 0; }
};

// Around a way that is 1 long. Around the one to the south, what points up goes to the east.
inline Turn turn_around(const Vector& way, double angle) {
    const double half = std::sin(angle / 2);
    return {way.x * half, way.y * half, way.z * half, std::cos(angle / 2)};
}

// It is 1 long, and of the two that look the same the one that is less than half a round.
inline Turn even(const Turn& turn) {
    const double by = (turn.w < 0 ? -1 : 1) / std::sqrt(turn.x * turn.x + turn.y * turn.y + turn.z * turn.z + turn.w * turn.w);
    return {turn.x * by, turn.y * by, turn.z * by, turn.w * by};
}

// Turned like `first`, and then all of that by `next`
inline Turn turned(const Turn& first, const Turn& next) {
    const Vector a{first.x, first.y, first.z}, b{next.x, next.y, next.z}, way = a * next.w + b * first.w + cross(b, a);
    return even({way.x, way.y, way.z, next.w * first.w - dot(b, a)});
}

inline Vector turned(const Vector& way, const Turn& turn) {
    const Vector axis{turn.x, turn.y, turn.z};
    return way + cross(axis, cross(axis, way) + way * turn.w) * 2;
}

// On the shorter way from one to the other
inline Turn mix(const Turn& from, const Turn& to, double part) {
    const double side = from.x * to.x + from.y * to.y + from.z * to.z + from.w * to.w < 0 ? -1 : 1, much = part * side, rest = 1 - part;
    return even({from.x * rest + to.x * much, from.y * rest + to.y * much, from.z * rest + to.z * much, from.w * rest + to.w * much});
}

}  // namespace beyond
