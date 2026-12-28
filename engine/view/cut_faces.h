// What is left of a quad when a part of it is cut off: walls that end at a door or behind a hearth (closed_walls.h), and stones that lie in two parts of a wall (wall_courses.h).
#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

// Its corners one after the other
struct CutFace {
    Corner around[8];
    size_t count = 0;

    static CutFace of(const Corner* quad) {
        CutFace face;
        std::copy(quad, quad + 4, face.around);
        face.count = 4;
        return face;
    }
    // What lies on one side of a line
    CutFace cut(float Corner::*way, double line, bool above) const {
        const float at = static_cast<float>(line);
        const auto stays = [&](const Corner& corner) { return above ? corner.*way >= at : corner.*way < at; };
        CutFace rest;
        for (size_t i = 0; i < count; i++) {
            const Corner &here = around[i], &next = around[(i + 1) % count];
            if (stays(here)) rest.around[rest.count++] = here;
            if (stays(here) != stays(next)) rest.around[rest.count++] = between(here, next, (at - here.*way) / (next.*way - here.*way));
        }
        return rest;
    }
    // As quads
    void add(std::vector<Corner>& quads) const {
        for (size_t at = 1; at + 1 < count; at += 2) {
            for (const size_t which : {size_t{0}, at, at + 1, std::min(at + 2, count - 1)}) quads.push_back(around[which]);
        }
    }

private:
    static Corner between(const Corner& a, const Corner& b, float part) {
        const auto mix = [part](float from, float to) { return from + (to - from) * part; };
        Corner corner = part < 0.5f ? a : b;
        corner.x = mix(a.x, b.x);
        corner.y = mix(a.y, b.y);
        corner.z = mix(a.z, b.z);
        corner.u = mix(a.u, b.u);
        corner.v = mix(a.v, b.v);
        return corner;
    }
};

}  // namespace beyond
