// What every body has to be that is built from shapes (view/modeller.h), for the tests of doors, furniture and decorations: it keeps to its
// place, is lighter in the lighter qualities, and no face is there twice, because one of the two would flicker.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/camera.h"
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

// What an eye far away sees of a body. At 0 it is in the south of it, after a quarter of a turn in the east, and `high` is the angle above the floor.
class Sight {
public:
    static constexpr double kWhole = 6.28318530717959;  // a whole turn
    Sight(const Corners& corners, double turn, double high) : to_eye_{std::sin(turn) * std::cos(high), std::cos(turn) * std::cos(high), std::sin(high)} {
        std::vector<Vector> at;  // to the right, down and towards the eye, in cells
        Vector least{1e9, 1e9, 0}, most{-1e9, -1e9, 0};
        for (const Corner& corner : corners) {
            const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), z = static_cast<double>(corner.z), south = x * std::sin(turn) + y * std::cos(turn);
            at.push_back(Vector{x * std::cos(turn) - y * std::sin(turn), south * std::sin(high) - z * std::cos(high), south * std::cos(high) + z * std::sin(high)} * kFine);
            least = {std::min(least.x, at.back().x), std::min(least.y, at.back().y), 0};
            most = {std::max(most.x, at.back().x), std::max(most.y, at.back().y), 0};
        }
        if (corners.empty()) return;
        wide_ = static_cast<int>(most.x - least.x) + 2;
        tall_ = static_cast<int>(most.y - least.y) + 2;
        cells_.resize(static_cast<size_t>(wide_) * static_cast<size_t>(tall_));
        for (Vector& spot : at) spot = spot - least;
        for (size_t first = 0; first + 4 <= at.size(); first += 4) {
            const bool is_inner = looks_away(&corners[first]);
            for (const auto& [a, b, c] : {std::array<size_t, 3>{0, 1, 2}, {1, 3, 2}}) fill(at[first + a], at[first + b], at[first + c], is_inner);
        }
    }

    // How many of a thousand cells in which one sees the body show an inner side
    double inner() const {
        const auto seen = std::count_if(cells_.begin(), cells_.end(), [](const Cell& cell) { return cell.near > kNothing; });
        const auto inner = std::count_if(cells_.begin(), cells_.end(), [](const Cell& cell) { return cell.near > kNothing && cell.is_inner; });
        return seen > 0 ? 1000.0 * static_cast<double>(inner) / static_cast<double>(seen) : 0;
    }

private:
    static constexpr double kFine = 2, kNothing = -1e8, kSame = 0.1 * kFine;  // cells for a pixel of the game
    struct Cell {
        double near = 10 * kNothing;
        bool is_inner = false;
    };

    // None of its corners faces the eye.
    bool looks_away(const Corner* corners) const {
        return std::none_of(corners, corners + 4, [&](const Corner& corner) {
            const double x = ((corner.colour & 255) - 128.0) / 127, y = ((corner.colour >> 8 & 255) - 128.0) / 127, z = std::sqrt(std::max(1 - x * x - y * y, 0.0));
            return x * to_eye_.x + y * to_eye_.y + z * to_eye_.z >= -0.12;
        });
    }

    void fill(const Vector& a, const Vector& b, const Vector& c, bool is_inner) {
        const Vector one = b - a, other = c - a;
        const double area = one.x * other.y - one.y * other.x;
        if (std::abs(area) < 1e-9) return;
        const auto [left, right] = std::minmax({a.x, b.x, c.x});
        const auto [top, bottom] = std::minmax({a.y, b.y, c.y});
        for (int y = static_cast<int>(top); y <= std::min(static_cast<int>(bottom), tall_ - 1); y++) {
            for (int x = static_cast<int>(left); x <= std::min(static_cast<int>(right), wide_ - 1); x++) {
                const double from_x = x + 0.5 - a.x, from_y = y + 0.5 - a.y;
                const double along = (from_x * other.y - from_y * other.x) / area, down = (one.x * from_y - one.y * from_x) / area;
                if (along < 0 || down < 0 || along + down > 1) continue;
                const double near = a.z + one.z * along + other.z * down;
                Cell& cell = cells_[static_cast<size_t>(y) * static_cast<size_t>(wide_) + static_cast<size_t>(x)];
                // Of two sides of one thin sheet it is the one that looks here.
                const bool is_nearer = near > cell.near + kSame || (near > cell.near && (cell.is_inner || !is_inner)) || (near > cell.near - kSame && cell.is_inner && !is_inner);
                if (is_nearer) cell = {std::max(near, cell.near), is_inner};
            }
        }
    }

    Vector to_eye_;
    int wide_ = 0, tall_ = 0;
    std::vector<Cell> cells_;
};

// Whether the camera sees something of it at a place of the picture, which has x as the room and its rows downwards
inline bool is_covered(const Corners& corners, const Dot& at) {
    const auto shown = [](const Corner& corner) {
        return Dot{static_cast<double>(corner.x), static_cast<double>(corner.y) * TiltedCamera::kCosine - static_cast<double>(corner.z) * TiltedCamera::kSine};
    };
    for (size_t first = 0; first + 4 <= corners.size(); first += 4) {
        constexpr size_t kHalves[][3] = {{0, 1, 2}, {1, 3, 2}};
        for (const auto& half : kHalves) {
            const Dot a = shown(corners[first + half[0]]), b = shown(corners[first + half[1]]), c = shown(corners[first + half[2]]);
            const double whole = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (std::fabs(whole) < 1e-6) continue;
            const double along = ((at.x - a.x) * (c.y - a.y) - (at.y - a.y) * (c.x - a.x)) / whole, across = ((b.x - a.x) * (at.y - a.y) - (b.y - a.y) * (at.x - a.x)) / whole;
            if (along > -1e-6 && across > -1e-6 && along + across < 1 + 1e-6) return true;
        }
    }
    return false;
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
