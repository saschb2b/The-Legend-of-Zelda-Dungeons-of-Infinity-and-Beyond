// Bodies for what falls out of something that breaks (shards.h), and for what of it stays whole: turned around an axis, balls and rods. All of them are closed, and each shows
// a colour of the paint box.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <functional>
#include <vector>

#include "view/shards.h"
#include "view/vector.h"

namespace beyond {

class ShardMaker {
public:
    struct Paint {
        float u = 0, v = 0;       // where that colour is,
        int matter = Shard::kOwn; // what it is made of,
        float light = 1, whole = 1;  // and how much light comes there now, and did before anything was broken
    };
    struct Ring {
        double far, high;
        const Paint* paint = nullptr;  // from there to the next one, if it is another
    };
    using Place = std::function<Vector(const Vector&)>;
    explicit ShardMaker(Shard& to, Place place = [](const Vector& at) { return at; }) : to_(to), place_(std::move(place)) {}

    // Around an axis that goes up through this place, from its lowest ring to its highest one. `wave`: every other corner of a ring is so much nearer to that, and so much higher.
    void turned(const Vector& foot, const std::vector<Ring>& rings, size_t sides, const Paint& paint, double wave = 0, double rise = 0);
    void ball(const Vector& middle, const Vector& half, size_t sides, size_t rows, const Paint& paint);
    void rod(const Vector& from, const Vector& till, double wide, double narrow, size_t sides, const Paint& paint);
    // Rings of as many corners each, from the lowest to the highest one, a paint for each two of them, and a lid on both ends
    void tube(const std::vector<std::vector<Vector>>& rings, const std::vector<const Paint*>& paints);
    void add(const Shard& piece);  // one that is weighed already, where it was

private:
    Shard& to_;
    const Place place_;
};

}  // namespace beyond
