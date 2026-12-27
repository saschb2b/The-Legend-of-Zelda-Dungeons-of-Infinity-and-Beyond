// The valley in which the floor in front of the castle lies (kept_floor.h), as only the title shows it: at both sides the ground rises, the
// forest goes on there, and the castle's wall climbs up the slopes. This says how the land is shaped and where mist lies. What stands on it is
// made by surroundings.h, grove.h and heights.h.
//
// Plain numbers, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <vector>

#include "view/camera.h"
#include "view/cover.h"

namespace beyond {

struct Valley {
    static constexpr double kWest = -320, kEast = 2208, kNorth = 480, kSouth = 2240;  // where it ends
    static constexpr double kWoods = 1760;     // So far south something grows. Behind that only upright screens show anything, near the path,
    static constexpr double kLastTree = 1990;  // but some old trees stand there, where the flight to the hero begins,
    static constexpr double kSlopes = 2048;    // and there the ground beside the path goes on until right below the lens of the main menu.
    static constexpr double kFromAbove = 1200;  // At the end of that flight one looks down on the trees so far south.
    // North of a row there is more and more air before everything: two thirds after so many. That is the first one where the camera rests, and
    // it is as far away from the eye everywhere.
    static constexpr double kClear = 1400, kHazy = 860, kEye = 2212;
    static double clear_to(const TiltedCamera& camera) { return kClear + std::min(static_cast<double>(camera.eye().y) - kEye, 0.0); }
    // The lens knows of every pixel in which row of the picture something stands (scene.h), from 0 at its upper edge to 1. The first one of the land, and
    // that of all that lies behind it: close to the other, but in a high window not nearer than where castle and clouds are as soft behind the menu as
    // in any other.
    static double first_row(const TiltedCamera& camera) { return camera.project(camera.x + camera.width() / 2, camera.north(), 0).y / camera.height(); }
    static double row_behind(const TiltedCamera& camera) { return std::clamp(first_row(camera) - 0.03, 0.0, 0.34); }

    // How high the ground is. Nowhere in the rooms, and not close beside them.
    static double ground(double x, double y);
    static double wall_line(double x);  // where the front of the castle's wall is
    // How large a tree of the rooms is whose foot is there. The two before the torches are younger than in the game, so that one sees both flames
    // and between them the cracked place in the wall.
    static double tree_size(double x, double y);
    // How much mist lies there, from 0 to 1: most of it far away, and none beside the torches, which dry the air.
    static double mist(double x, double y);
    // How much of it lies on the ground there and before the feet of the trees. At the wall it hangs in the air, and one sees the grass: a smooth
    // plane would show where the wall cuts it off.
    static double haze(double x, double y);
    // The same for sheets between what stands in the rooms (fog.h): so far to both sides of their middle there are some.
    static constexpr double kFoggy = 290;
    static double fog(double x, double y);

    // The crown of a tree: its middle, and half its width. Before those of a tree with several of them comes one around all, which says how many
    // these are. So whoever looks for one of them passes over most trees at once.
    struct Crown {
        float x = 0, y = 0, z = 0, wide = 0;
        int inside = 0;
    };
    // What this camera shows at a place of its picture, as far as rain can fall on it: nothing for what lies behind the wall.
    static Cover seen(const std::vector<Crown>& crowns, const TiltedCamera& camera, double across, double down);
    // And how much of a place is seen past those close to the camera, from 0 to 1. Of those far away only so much counts.
    static double seen_past(const std::vector<Crown>& crowns, const TiltedCamera& camera, double x, double y, double z, double far_away);
    // Somewhere on the lower rim of a crown near the path, by two numbers from 0 to 1.
    static Cover rim(const std::vector<Crown>& crowns, double which, double around);
};

}  // namespace beyond
