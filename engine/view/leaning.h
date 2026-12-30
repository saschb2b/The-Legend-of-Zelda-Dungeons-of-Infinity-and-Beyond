// An eye behind the player has little room where he stands right before a wall. It climbs that, and looks into the room from over it in the end
// (follower.h). Only a wall over which the eye has gone leans back for it, each of the four for itself and only as far as it has to, while the
// stones above it lie down behind it: so what one looks at stays upright, and behind the eye one sees stone and never what is outside.
#pragma once

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/wall_frame.h"

namespace beyond {

struct Leaning {
    static constexpr double kBack = 0.72;             // of its height a wall leans back at most
    static constexpr double kFlat = 1.5;              // so far those above it turn, in radians
    static constexpr double kBefore = 26;             // pixels before a wall something begins to lean with it, as what hangs there does
    static constexpr double kEnds = 64, kSoft = 16;   // and so far behind its face nothing does any more: there the next room begins
    enum Side { kWest, kNorth, kEast, kSouth, kSides };

    double west = 0, north = 0, east = 0, south = 0;  // the faces of the walls around him
    double sides[kSides] = {};                        // how much each wall leans back (0 to 1)
    double above[kSides] = {};                        // how much what rises over each wall lies down (0 to 1)
    double foot = 0;                                  // the floor on which they stand
    bool corner = false;                              // two of them are the faces of one corner, which reaches into the room between him and the eye
    bool there = false;                               // whether he is between walls at all
    double cut_much = 0;                              // 0..1 sightline obstruction behind a close wall, hiding its north upper storey

    struct Point {
        double x, y, z;
    };
    double most_low() const { return std::max({sides[kWest], sides[kNorth], sides[kEast], sides[kSouth]}); }
    double most_above() const { return std::max({above[kWest], above[kNorth], above[kEast], above[kSouth]}); }
    double most() const { return std::max(most_low(), most_above()); }
    double face(int side) const { return side == kWest ? west : side == kNorth ? north : side == kEast ? east : south; }
    static int of_wall(WallFrame::Side side) {
        return side == WallFrame::kWest ? kWest : side == WallFrame::kNorth ? kNorth : side == WallFrame::kEast ? kEast : kSouth;
    }
    double of(WallFrame::Side side) const {
        const int index = of_wall(side);
        return std::max(sides[index], above[index]);
    }
    // How far something goes back then that is so high, and right at one wall (or the furthest of all four)
    double back(double z, int side) const {
        const double up = std::max(z - foot, 0.0), low = std::min(up, high());
        return kBack * sides[side] * low + std::sin(kFlat * above[side]) * (up - low);
    }
    double back(double z) const {
        return std::max({back(z, kWest), back(z, kNorth), back(z, kEast), back(z, kSouth)});
    }
    // Where something is then
    Point at(double x, double y, double z) const {
        if (most() <= 0) return {x, y, z};
        const double g[kSides] = {goes(west - x), goes(north - y), goes(x - east), goes(y - south)};
        const double low_x = g[kEast] * sides[kEast] - g[kWest] * sides[kWest], low_y = g[kSouth] * sides[kSouth] - g[kNorth] * sides[kNorth];
        const double high_x = g[kEast] * above[kEast] - g[kWest] * above[kWest], high_y = g[kSouth] * above[kSouth] - g[kNorth] * above[kNorth];
        const double up = std::max(z - foot, 0.0), low = std::min(up, high()), over = up - low;
        const double fold = std::max(std::fabs(high_x), std::fabs(high_y)), turned = kFlat * fold;
        const double scale = fold > 1e-4 ? std::sin(turned) / fold : kFlat;
        return {x + low_x * (kBack * low) + high_x * (scale * over), y + low_y * (kBack * low) + high_y * (scale * over), z + (std::cos(turned) - 1) * over};
    }
    double high() const { return static_cast<double>(kWallHeight) - foot; }
    // How far behind its foot a horizontal wall at `y` leans at height `up` over the floor: negative to the north, positive to the south
    double reach_y(double y, double up) const {
        return goes(y - south) * reach(sides[kSouth], above[kSouth], up) - goes(north - y) * reach(sides[kNorth], above[kNorth], up);
    }

    // So far a point is behind one of these faces
    double past_side(int side, double x, double y) const {
        return side == kWest ? west - x : side == kNorth ? north - y : side == kEast ? x - east : y - south;
    }
    // So far something is behind the nearest of these faces. Behind a corner is only what is behind both of its own.
    double beyond(double x, double y) const {
        const double across = std::max(west - x, x - east), down = std::max(north - y, y - south);
        return corner ? std::min(across, down) : std::max(across, down);
    }
    // Whether a point behind a wall at height `z` has been cleared by the walls that lean
    bool clears(double x, double y, double z) const {
        if (most() <= 0) return false;
        const auto clears_one = [&](int side) {
            const double past = past_side(side, x, y);
            return past > 0 && past <= back(z, side);
        };
        const bool across = clears_one(kWest) || clears_one(kEast), down = clears_one(kNorth) || clears_one(kSouth);
        return corner ? across && down : across || down;
    }
    // The column over which an eye is. Where one of the side walls leans back, it stays before that.
    double between(double x) const {
        if (west < east) {
            if (x < west && (sides[kWest] > 0 || above[kWest] > 0)) return west;
            if (x > east && (sides[kEast] > 0 || above[kEast] > 0)) return east;
        }
        return x;
    }
    // So far behind its foot a wall that leans that much is up there
    double reach(double lean_low, double lean_above, double up) const {
        const double low = std::min(up, high());
        return kBack * lean_low * low + std::tan(kFlat * lean_above) * (up - low);
    }
    // How far the lower wall has to lean so that a point `beyond` behind its face at height `up` is before it again (only when `up <= high()`)
    double needed_low(double beyond, double up) const {
        if (beyond <= 0 || up <= 0 || up > high()) return 0;
        return std::clamp(beyond / (kBack * up), 0.0, 1.0);
    }
    // How far what stands above the wall has to lie down so that a point `beyond` behind its face at height `up` is before it again, given `lean_low`
    double needed_above(double beyond, double up, double lean_low) const {
        const double h = high();
        if (beyond <= 0 || up <= h) return 0;
        const double rem = beyond - kBack * lean_low * h;
        return rem <= 0 ? 0 : std::clamp(std::atan2(rem, up - h) / kFlat, 0.0, 1.0);
    }

private:
    static double goes(double past) { return std::clamp(past / kBefore + 1, 0.0, 1.0) * std::clamp((kEnds - past) / kSoft, 0.0, 1.0); }
};

// The same for the corners of what stands in the rooms. Without these numbers everything stays where it is.
constexpr const char* kLeaningWalls = R"(
uniform vec4 WallsAt;   // west, north, east, south
uniform vec4 LeanLow;   // how much each wall leans back (west, north, east, south)
uniform vec4 LeanHigh;  // how much what rises over each wall lies down
uniform vec2 LeanZ;     // the foot of these walls and their height
uniform float CutCapShift;  // rigid vertical shift applied ONLY to solid cutaway stone cap
vec4 lean_goes(vec2 at) {
    vec4 past = vec4(WallsAt.xy - at, at - WallsAt.zw);
    return clamp(past / 26.0 + 1.0, 0.0, 1.0) * clamp((64.0 - past) / 16.0, 0.0, 1.0);
}
vec2 leaned_slope(vec3 at) {
    vec4 g = lean_goes(at.xy) * LeanLow;
    return (g.zw - g.xy) * 0.72;
}
float leaned_fold(vec3 at) {
    vec4 g = lean_goes(at.xy) * LeanHigh;
    vec2 way = g.zw - g.xy;
    return 1.5 * max(abs(way.x), abs(way.y));
}
vec3 leaned(vec3 at) {
    vec4 goes = lean_goes(at.xy), low_g = goes * LeanLow, high_g = goes * LeanHigh;
    vec2 way_low = low_g.zw - low_g.xy, way_high = high_g.zw - high_g.xy;
    float up = max(at.z - LeanZ.x, 0.0), low = min(up, LeanZ.y), over = up - low;
    float fold = max(abs(way_high.x), abs(way_high.y)), turned = 1.5 * fold;
    float scale = fold > 0.0001 ? sin(turned) / fold : 1.5;
    return at + vec3(way_low * (0.72 * low) + way_high * (scale * over), (cos(turned) - 1.0) * over + CutCapShift);
}
)";

}  // namespace beyond
