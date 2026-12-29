// An eye behind the player has little room where he stands right before a wall. It climbs that, and looks into the room from over it in the end
// (follower.h). Then all walls around him lean back, as those of the game's own view do, and the stones above them, which lose themselves in the dark,
// lie down around the room: so one sees stone there, and never what is outside.
#pragma once

#include <algorithm>
#include <cmath>

#include "view/cells.h"

namespace beyond {

struct Leaning {
    static constexpr double kBack = 0.72;             // of its height a wall leans back at most
    static constexpr double kFlat = 1.5;              // so far those above it turn, in radians
    static constexpr double kBefore = 26;             // pixels before a wall something begins to lean with it, as what hangs there does
    static constexpr double kEnds = 64, kSoft = 16;   // and so far behind its face nothing does any more: there the next room begins

    double west = 0, north = 0, east = 0, south = 0;  // the faces of the walls around him
    double much = 0;                                  // from 0 to 1
    double foot = 0;                                  // the floor on which they stand
    bool corner = false;                              // two of them are the faces of one corner, which reaches into the room between him and the eye
    bool there = false;                               // whether he is between walls at all

    struct Point {
        double x, y, z;
    };
    // How far something goes back then that is so high, and right at a wall
    double back(double z) const {
        const double up = std::max(z - foot, 0.0), low = std::min(up, high());
        return kBack * much * low + std::sin(kFlat * much) * (up - low);
    }
    // Where something is then
    Point at(double x, double y, double z) const {
        if (much <= 0) return {x, y, z};
        const double across = goes_across(x), down = goes_down(y);
        const double up = std::max(z - foot, 0.0), low = std::min(up, high()), over = up - low, turned = kFlat * much;
        return {x + across * back(z), y + down * back(z), z + (std::cos(turned) - 1) * over * std::max(std::fabs(across), std::fabs(down))};
    }
    double high() const { return static_cast<double>(kWallHeight) - foot; }
    // Which way what stands in that row leans, and how much of all that: from -1, to the north, to 1
    double goes_down(double y) const { return goes(y - south) - goes(north - y); }
    double goes_across(double x) const { return goes(x - east) - goes(west - x); }  // and in that column, from the west to the east

    // So far something is behind the nearest of these faces. Behind a corner is only what is behind both of its own.
    double beyond(double x, double y) const {
        const double across = std::max(west - x, x - east), down = std::max(north - y, y - south);
        return corner ? std::min(across, down) : std::max(across, down);
    }
    // The column over which an eye is. Where these lean back, all of them are before it, also what stands on them.
    double between(double x) const { return much > 0 && west < east ? std::clamp(x, west, east) : x; }
    // So far behind its foot a wall that leans that much is up there
    double reach(double leans, double up) const {
        const double low = std::min(up, high());
        return kBack * leans * low + std::tan(kFlat * leans) * (up - low);
    }
    // How far they have to lean at least, so that what is so far behind their faces and so high over their feet is before them again
    double needed(double beyond, double up) const {
        if (beyond <= 0 || up <= 0) return 0;
        double from = 0, to = 1;
        for (int i = 0; i < 9; i++) {
            const double middle = (from + to) / 2;
            (reach(middle, up) < beyond ? from : to) = middle;
        }
        return to;
    }

private:
    static double goes(double past) { return std::clamp(past / kBefore + 1, 0.0, 1.0) * std::clamp((kEnds - past) / kSoft, 0.0, 1.0); }
};

// The same for the corners of what stands in the rooms. Without these numbers everything stays where it is.
constexpr const char* kLeaningWalls = R"(
uniform vec4 WallsAt;  // west, north, east, south
uniform vec3 Leaning;  // how much, the foot of these walls and their height
vec3 leaned(vec3 at) {
    vec4 past = vec4(WallsAt.xy - at.xy, at.xy - WallsAt.zw), goes = clamp(past / 26.0 + 1.0, 0.0, 1.0) * clamp((64.0 - past) / 16.0, 0.0, 1.0);
    vec2 way = goes.zw - goes.xy;
    float up = max(at.z - Leaning.y, 0.0), low = min(up, Leaning.z), over = up - low, turned = 1.5 * Leaning.x;
    return at + vec3(way * (0.72 * Leaning.x * low + sin(turned) * over), (cos(turned) - 1.0) * over * max(abs(way.x), abs(way.y)));
}
)";

}  // namespace beyond
