// What every body has to be that is built from shapes (view/modeller.h), for the tests of doors, furniture and decorations: it keeps to its
// place, is lighter in the lighter qualities, and no face is there twice, because one of the two would flicker.
#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/models.h"
#include "view/wood_grain.h"

namespace beyond {

using Corners = std::vector<Corner>;

struct Bounds {
    Vector least, most;

    bool has(const Corner& corner) const {
        const Vector at{static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)};
        return at.x >= least.x && at.y >= least.y && at.z >= least.z && at.x <= most.x && at.y <= most.y && at.z <= most.z;
    }
    bool have(const Corners& corners) const {
        return std::all_of(corners.begin(), corners.end(), [&](const Corner& corner) { return has(corner); });
    }
    bool are_free(const Corners& corners) const {
        return std::none_of(corners.begin(), corners.end(), [&](const Corner& corner) { return has(corner); });
    }
};

// With what wood says about its fibres (view/wood_grain.h)
template <class Add>
Corners build_grown(bool fine, const Add& add) {
    Corners corners;
    Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
    add(to);
    return corners;
}
// Only with its colours
template <class Add>
Corners build(bool fine, const Add& add) {
    Corners corners = build_grown(fine, add);
    std::transform(corners.begin(), corners.end(), corners.begin(), WoodGrain::without);
    return corners;
}

inline bool is_twice(const Corners& corners) {
    std::vector<std::array<float, 12>> faces;
    for (size_t first = 0; first + 4 <= corners.size(); first += 4) {
        std::array<float, 12> face{};
        for (size_t i = 0; i < 4; i++) {
            const Corner& corner = corners[first + i];
            face[i * 3] = corner.x, face[i * 3 + 1] = corner.y, face[i * 3 + 2] = corner.z;
        }
        faces.push_back(face);
    }
    std::sort(faces.begin(), faces.end());
    return std::adjacent_find(faces.begin(), faces.end()) != faces.end();
}

// What all of them have to be, whatever they are.
struct Verdict {
    bool there = true, once = true, inside = true, free = true, lighter = true;
    size_t most = 0;

    void add(const Corners& fine, const Corners& coarse, const Bounds& bounds) {
        there = there && fine.size() >= 4 && coarse.size() >= 4;
        once = once && !is_twice(fine) && !is_twice(coarse);
        inside = inside && bounds.have(fine) && bounds.have(coarse);
        lighter = lighter && coarse.size() <= fine.size();
        most = std::max(most, fine.size() / 4);
    }
    void tell(const std::string& what, size_t allowed) const {
        check(there, "there is something to see of " + what);
        check(once, "no face is there twice in " + what);
        check(inside, what + " keep to their place");
        check(lighter, "and are not made of more in the lighter qualities");
        check(most <= allowed, "nor of too many faces: " + std::to_string(most));
    }
};

}  // namespace beyond
