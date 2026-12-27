// What every upper storey has to be, whatever floor it is of (view/hall.h): it hides no place on which somebody walks, wherever the camera is, one sees no hole in
// it, and no face of it is without an area. view_upper_storey.cpp asks that of every floor that has one. One that has more to ask has a test of its own.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/camera.h"
#include "view/hall.h"
#include "view/upper_storey.h"
#include "view/wall_mass.h"
#include "view_test_halls.h"

namespace beyond {

// A hall without one of its corners in the east: there the floor ends further in, at a column.
inline Room make_corner_hall(bool in_north, int from = 18) {
    constexpr int kUntil = 13;
    Room room = make_hall(0, false);
    const int first = left_of(0), line = top_of(0);
    for (int row = in_north ? 0 : 18; row < (in_north ? kUntil : kHallSize); row++) {
        for (int column = from; column < kHallSize; column++) {
            const int west = column - from, other = in_north ? kUntil - 1 - row : row - 18, near = std::min(west, other), deep = kHallWall - 1 - near;
            uint32_t &wall = room.at(Map::kWalls, column, row), &ceiling = room.at(Map::kCeiling, column, row);
            wall = ceiling = 0;
            if (near >= kHallWall) ceiling = sheet_tile(first + 8, line + 2);
            else if (near == west) wall = sheet_tile(10 + first - deep, line + row % 2);
            else wall = in_north ? sheet_tile(6 + first + column % 2, line + deep) : sheet_tile(9 + first + column % 2, line + 4 - deep);
        }
    }
    return room;
}

// One that is narrower for a while in the east. The wall at that side goes on, so there is a recess between both, with solid stone in it, and a wall south of that.
inline Room make_recess_hall() {
    constexpr int kFrom = 18, kFirst = 8, kLast = 20;
    Room room = make_hall(0, false);
    const int first = left_of(0), line = top_of(0);
    for (int row = kFirst; row <= kLast; row++) {
        for (int column = kFrom; column < kHallSize; column++) {
            const int west = column - kFrom, north = row - kFirst, south = kLast - row, near = std::min({west, north, south}), deep = kHallWall - 1 - near;
            uint32_t &wall = room.at(Map::kWalls, column, row), &ceiling = room.at(Map::kCeiling, column, row);
            wall = ceiling = 0;
            if (near >= kHallWall) ceiling = sheet_tile(first + 8, line + 2);
            else if (near == west) wall = sheet_tile(10 + first - deep, line + row % 2);
            else wall = near == south ? sheet_tile(6 + first + column % 2, line + deep) : sheet_tile(9 + first + column % 2, line + 4 - deep);
        }
    }
    return room;
}

// One that fills only the western half of the game's picture, with solid stone in the other one. So the eye stands behind its wall in the east.
inline Room make_half_hall() {
    constexpr int kWide = 14, kSide = kHallRoof + kHallWall;
    Room whole = make_hall(0, false), room = make_hall(0, false);
    for (int row = 0; row < kHallSize; row++) {
        for (int column = kWide - kSide; column < kHallSize; column++) {
            for (const Map map : {Map::kWalls, Map::kCeiling}) room.at(map, column, row) = whole.at(map, std::min(column + kHallSize - kWide, kHallSize - 1), row);
        }
    }
    return room;
}

// Whether that face is the foot of a wall at the side: down to the solid stone that the room is cut out of (StoreyMason::foot)
inline bool is_foot(const StoreySite& site, const Corner* around) {
    constexpr double kSame = 0.01;
    const auto [left, right] = std::minmax({around[0].x, around[1].x, around[2].x, around[3].x});
    const auto [low, high] = std::minmax({around[0].z, around[1].z, around[2].z, around[3].z});
    const double x = static_cast<double>(left), y = static_cast<double>(around[0].y + around[1].y + around[2].y + around[3].y) / 4;
    const std::pair<double, double> sides = WallMass::between(site.runs, y);
    return static_cast<double>(right) - x < kSame && high - low > 1 && std::min(std::fabs(x - sides.first), std::fabs(x - sides.second)) < kSame;
}

// Behind all of these feet the walls begin that rise.
inline int first_that_rises(const UpperStorey& storey) {
    const auto first = std::find_if(storey.parts.begin(), storey.parts.end(), [&](const UpperStorey::Part& part) { return part.first >= storey.mass; });
    return first == storey.parts.end() ? storey.mass : first->first;
}

class StoreyChecks {
public:
    StoreyChecks(std::string what, const StoreySite& site, const Hall& hall) : what_(std::move(what)), site_(site), storey_(build_upper_storey(site, hall)) { camera_.aim(1); }

    void all() const {
        const size_t count = storey_.corners.size();
        check(storey_.quads > storey_.mass && storey_.rear > storey_.mass && storey_.moving >= storey_.quads && count == static_cast<size_t>(storey_.moving) * 4, what_ + ": its parts follow each other");
        check_faces();
        check_what_stays();
        check_that_it_hides_nothing();
        check_that_it_is_closed();
        check_that_corners_meet();
    }
    const UpperStorey& storey() const { return storey_; }

private:
    // On the way to another room all that rises goes dark before the room does (RoomModels::Passing). Only the pale ledges at the ends of its walls do not, so they end at
    // the crown, but for the stones in its corners that lie on that.
    void check_what_stays() const {
        constexpr double kLies = 1;
        double highest = -1e9;
        for (size_t i = static_cast<size_t>(storey_.walls) * 4; i < static_cast<size_t>(storey_.rear) * 4; i++) highest = std::max(highest, static_cast<double>(storey_.corners[i].z));
        check(highest < storey_.crown + kLies + 0.01, what_ + ": what stays in the light on the way out of the room does not rise over its walls: " + std::to_string(highest - storey_.crown));
    }

    static bool is_quad_there(const Corner* around) {
        double area = 0;
        for (const int i : {1, 2}) {
            const auto way = [&](int to, float Corner::*of) { return static_cast<double>(around[to].*of - around[0].*of); };
            const double ax = way(i, &Corner::x), ay = way(i, &Corner::y), az = way(i, &Corner::z), bx = way(i + 1, &Corner::x), by = way(i + 1, &Corner::y), bz = way(i + 1, &Corner::z);
            area += std::hypot(ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx) / 2;
        }
        return std::isfinite(area) && area > 1e-4;
    }
    void check_faces() const {
        int without = 0;
        for (size_t i = 0; i < storey_.corners.size(); i += 4) without += !is_quad_there(&storey_.corners[i]);
        if (without) std::printf("%s: %d faces\n", what_.c_str(), without);
        check(without == 0, what_ + ": every face has an area");
    }

    void check_that_it_hides_nothing() const {
        constexpr int kSteps = 12;      // over each face
        constexpr double kLeast = 0.1;  // of a pixel, no eye sees it
        const Walls& walls = site_.walls;
        int hidden = 0;
        for (size_t i = static_cast<size_t>(storey_.mass) * 4; i < static_cast<size_t>(storey_.quads) * 4; i += 4) {
            const Corner* const around = &storey_.corners[i];
            for (int step = 0; step < (kSteps + 1) * (kSteps + 1); step++) {
                const float a = static_cast<float>(step % (kSteps + 1)) / kSteps, b = static_cast<float>(step / (kSteps + 1)) / kSteps;
                const auto mixed = [&](float Corner::*of) { return static_cast<double>((around[0].*of * (1 - a) + around[1].*of * a) * (1 - b) + (around[3].*of * (1 - a) + around[2].*of * a) * b); };
                const TiltedCamera::Point point = camera_.project(mixed(&Corner::x), mixed(&Corner::y), mixed(&Corner::z));
                const TiltedCamera::Place place = camera_.place_at(point.x, point.y, walls.base());
                const auto is_floor = [&](double off) {
                    const int column = static_cast<int>(std::floor((place.x + off - walls.x()) / kTile)), row = static_cast<int>(std::floor((place.y - walls.y()) / kTile));
                    return walls.kind(column, row) == Walls::kOpen;
                };
                hidden += is_floor(-kLeast) && is_floor(kLeast);
            }
        }
        if (hidden) std::printf("%s: %d places of it lie before a floor\n", what_.c_str(), hidden);
        check(hidden == 0, what_ + ": it hides no floor");
    }

    struct Face {
        TiltedCamera::Point at[4];
        double left, top, right, bottom;
    };
    std::vector<Face> find_faces() const {
        std::vector<Face> faces;
        for (size_t i = static_cast<size_t>(storey_.mass) * 4; i < static_cast<size_t>(storey_.quads) * 4; i += 4) {
            Face face{};
            face.left = face.top = 1e9, face.right = face.bottom = -1e9;
            for (size_t j = 0; j < 4; j++) {
                const Corner& corner = storey_.corners[i + j];
                face.at[j] = camera_.project(static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z));
                face.left = std::min(face.left, face.at[j].x), face.right = std::max(face.right, face.at[j].x);
                face.top = std::min(face.top, face.at[j].y), face.bottom = std::max(face.bottom, face.at[j].y);
            }
            faces.push_back(face);
        }
        return faces;
    }
    static bool covers(const Face& face, double x, double y) {
        if (x < face.left || x > face.right || y < face.top || y > face.bottom) return false;
        // A face may be bent a little, so each of its halves counts.
        for (const int half : {1, 2}) {
            int right = 0, left = 0;
            const TiltedCamera::Point* const of[3] = {&face.at[0], &face.at[half], &face.at[half + 1]};
            for (int i = 0; i < 3; i++) {
                const TiltedCamera::Point &a = *of[i], &b = *of[(i + 1) % 3];
                const double side = (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
                right += side >= -1e-6, left += side <= 1e-6;
            }
            if (right == 3 || left == 3) return true;
        }
        return false;
    }

    // Behind the crown of the walls below something of it is everywhere, up to where the picture ends.
    void check_that_it_is_closed() const {
        constexpr double kAlong = 5.3, kUp = 7.1, kInside = 0.4;
        const std::vector<Face> faces = find_faces();
        int open = 0, places = 0;
        for (const UpperStorey::Run& run : storey_.runs) {
            const bool north = run.side == WallFrame::kNorth;
            const double until = north ? run.to - kInside : run.to - UpperStorey::kFades;
            for (double along = run.from + kInside; along < until; along += kAlong) {
                for (double up = storey_.crown + kInside; up < UpperStorey::kHigh; up += kUp) {
                    const TiltedCamera::Point point = north ? camera_.project(along, run.at, up) : camera_.project(run.at, along, up);
                    if (point.y < 0) break;
                    const bool is_there = std::any_of(faces.begin(), faces.end(), [&](const Face& face) { return covers(face, point.x, point.y); });
                    if (!is_there && !open) std::printf("%s: open at %.1f, %.1f up on side %d\n", what_.c_str(), along, up - storey_.crown, run.side);
                    places++, open += !is_there;
                }
            }
        }
        if (open) std::printf("%s: %d of %d places\n", what_.c_str(), open, places);
        check(places > 100 && open == 0, what_ + ": one sees no hole in it");
    }

    // Nor beside the line where two walls meet, where the joints of both end.
    void check_that_corners_meet() const {
        constexpr double kNear = 3, kAlong = 0.31, kUp = 0.37, kAbove = 112;  // so much more a high window shows
        const std::vector<Face> faces = find_faces();
        int open = 0;
        for (const UpperStorey::Run& run : storey_.runs) {
            if (run.side != WallFrame::kNorth) continue;
            for (const bool at_end : {false, true}) {
                if ((at_end ? run.ends : run.begins) != 1) continue;
                const double corner = at_end ? run.to : run.from;
                for (double up = storey_.crown + 0.4; up < UpperStorey::kHigh; up += kUp) {
                    const TiltedCamera::Point from = camera_.project(corner - kNear, run.at, up), to = camera_.project(corner + kNear, run.at, up);
                    if (from.y < -kAbove) break;
                    std::vector<const Face*> near;
                    for (const Face& face : faces) if (face.left <= to.x && face.right >= from.x && face.top <= from.y && face.bottom >= from.y) near.push_back(&face);
                    for (double x = from.x; x < to.x; x += kAlong) {
                        const bool is_there = std::any_of(near.begin(), near.end(), [&](const Face* face) { return covers(*face, x, from.y); });
                        if (!is_there && !open) std::printf("%s: a hole %.1f beside the corner at %.1f, %.1f up\n", what_.c_str(), x - camera_.project(corner, run.at, up).x, corner, up - storey_.crown);
                        open += !is_there;
                    }
                }
            }
        }
        if (open) std::printf("%s: %d places at its corners\n", what_.c_str(), open);
        check(open == 0, what_ + ": its walls meet in the corners");
    }

    const std::string what_;
    const StoreySite& site_;
    const UpperStorey storey_;
    TiltedCamera camera_;
};

}  // namespace beyond
