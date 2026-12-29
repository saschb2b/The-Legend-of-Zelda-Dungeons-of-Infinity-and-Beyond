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
#include "view/solids.h"
#include "view/storey_colours.h"
#include "view/upper_storey.h"
#include "view/wall_fill.h"
#include "view/wall_mass.h"
#include "view_test_halls.h"

namespace beyond {

// A hall without one of its corners in the east: there the floor ends further in, at a column.
inline Room make_corner_hall(bool in_north, int from = 18, int begins = 18) {
    constexpr int kUntil = 13;
    Room room = make_hall(0, false);
    const int first = left_of(0), line = top_of(0);
    for (int row = in_north ? 0 : begins; row < (in_north ? kUntil : kHallSize); row++) {
        for (int column = from; column < kHallSize; column++) {
            const int west = column - from, other = in_north ? kUntil - 1 - row : row - begins, near = std::min(west, other), deep = kHallWall - 1 - near;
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
inline Room make_recess_hall(int begins = 8, int ends = 20) {
    constexpr int kFrom = 18;
    Room room = make_hall(0, false);
    const int first = left_of(0), line = top_of(0);
    for (int row = begins; row <= ends; row++) {
        for (int column = kFrom; column < kHallSize; column++) {
            const int west = column - kFrom, north = row - begins, south = ends - row, near = std::min({west, north, south}), deep = kHallWall - 1 - near;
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
    StoreyChecks(std::string what, const StoreySite& site, const Hall& hall) : what_(std::move(what)), site_(site), is_broken_(hall.is_broken), storey_(build_upper_storey(site, hall)), has_walker_(hall.moment.walkers[0]), is_glazed_(hall.draws_water) { camera_.aim(1); }

    void all() const {
        const size_t count = storey_.corners.size();
        check(storey_.quads > storey_.mass && storey_.rear > storey_.mass && storey_.moving >= storey_.quads && storey_.over >= storey_.moving && count == static_cast<size_t>(storey_.over) * 4, what_ + ": its parts follow each other");
        const size_t most = storey_.of_light.empty() ? 3 : Lamps::kMost * storey_.runs.size();  // or as many for each wall (Hall::lights_each)
        check(storey_.lights.size() <= most && std::all_of(storey_.lights.begin(), storey_.lights.end(), [&](const Lamp& light) { return static_cast<double>(light.z) > storey_.crown && light.reach > 1 && !light.flame; }),
              what_ + ": it has a few lights of its own at most, above the walls and without a flame");
        check_faces();
        check_what_stays();
        check_that_it_hides_nothing();
        if (is_broken_) return;
        check_that_it_is_closed();
        check_that_corners_meet();
        check_its_colours();
        check_the_edges();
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

    // In the lighter qualities its shader knows nothing else (storey_shaders.h). Whoever walks there with what goes by is a picture, which the shader of bodies draws.
    void check_its_colours() const {
        int others = 0, cards = 0, soft = 0;
        for (size_t i = 0; i < static_cast<size_t>(has_walker_ ? storey_.quads : storey_.over) * 4; i++) {
            const Corner& corner = storey_.corners[i];
            if (StoreyColour::runs(corner)) continue;
            const uint32_t matter = corner.colour >> 24;
            const bool is_shade = (matter & 31) == Matter::kShade && !(matter & kGleams);
            others += !is_shade && !StoreyColour::is_known(corner);
            cards += (matter & 32) != 0;
            const int aside = static_cast<int>(corner.colour & 255) - 128, down = static_cast<int>(corner.colour >> 8 & 255) - 128;
            soft += is_shade && (std::abs(aside) > 1 || (std::abs(down) > 1 && down < 63));
        }
        check(others == 0 && cards == 0, what_ + ": every face but running water has one colour from the paint box, and none is a card: " + std::to_string(others) + " and " + std::to_string(cards));
        check(soft == 0, what_ + ": a shade says at its corners how dark it is, and has no edge of its own but one below: " + std::to_string(soft));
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
        // The last digit of the light on something polished says whether it shows a small light (find_small_light). Where only some corners say so, the face is strewn with bright dots.
        int torn = 0;
        for (size_t i = 0; i < storey_.corners.size(); i += 4) {
            const Corner* const around = &storey_.corners[i];
            const auto shines = [&](int corner) { return (around[corner].colour >> 16 & 1) != 0; };
            torn += is_polished(around->colour >> 24) && (shines(1) != shines(0) || shines(2) != shines(0) || shines(3) != shines(0));
        }
        if (torn) std::printf("%s: %d torn faces\n", what_.c_str(), torn);
        check(torn == 0, what_ + ": all corners of a polished face say the same about its small light");
    }

    void check_that_it_hides_nothing() const {
        constexpr int kSteps = 12;      // over each face
        constexpr double kLeast = 0.1;  // of a pixel, no eye sees it
        const Walls& walls = site_.walls;
        // Solid stone between two high walls is a part of these, and begins where the one beside it does.
        const WallFill fill(walls, site_.runs);
        const auto is_filled = [&](const Corner* around) {
            const double x = static_cast<double>(around[0].x + around[1].x + around[2].x + around[3].x) / 4, y = static_cast<double>(around[0].y + around[1].y + around[2].y + around[3].y) / 4;
            return std::any_of(fill.places().begin(), fill.places().end(), [&](const WallFill::Place& place) { return x > place.left && x < place.right && y > place.top - WallFill::kBefore && y < place.bottom; });
        };
        int hidden = 0;
        for (size_t i = static_cast<size_t>(storey_.mass) * 4; i < static_cast<size_t>(storey_.quads) * 4; i += 4) {
            const Corner* const around = &storey_.corners[i];
            if (is_filled(around)) continue;
            // One looks through a film of water, on a wall and on the floor.
            if ((around[0].colour >> 24) == (static_cast<uint32_t>(Matter::kWet) | kFlames | kLies)) continue;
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
        const auto add = [&](const std::vector<Corner>& corners, int first, int last) {
            for (size_t i = static_cast<size_t>(first) * 4; i < static_cast<size_t>(last) * 4; i += 4) {
                Face face{};
                face.left = face.top = 1e9, face.right = face.bottom = -1e9;
                for (size_t j = 0; j < 4; j++) {
                    const Corner& corner = corners[i + j];
                    face.at[j] = camera_.project(static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z));
                    face.left = std::min(face.left, face.at[j].x), face.right = std::max(face.right, face.at[j].x);
                    face.top = std::min(face.top, face.at[j].y), face.bottom = std::max(face.bottom, face.at[j].y);
                }
                faces.push_back(face);
            }
        };
        add(storey_.corners, storey_.mass, storey_.quads);
        if (is_glazed_) add(storey_.water, 0, storey_.drops);  // The glass before a lake closes its arches (lake_panes.h).
        return faces;
    }
    static bool covers(const Face& face, double x, double y) {
        if (x < face.left || x > face.right || y < face.top || y > face.bottom) return false;
        // A face may be bent a little, so each of its halves counts. A place on the edge of one belongs to it, as exactly as the corners know that.
        constexpr double kOnEdge = 2e-3;
        for (const int half : {1, 2}) {
            int right = 0, left = 0;
            const TiltedCamera::Point* const of[3] = {&face.at[0], &face.at[half], &face.at[half + 1]};
            for (int i = 0; i < 3; i++) {
                const TiltedCamera::Point &a = *of[i], &b = *of[(i + 1) % 3];
                const double side = (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
                right += side >= -kOnEdge, left += side <= kOnEdge;
            }
            if (right == 3 || left == 3) return true;
        }
        return false;
    }

    // Behind the crown of the walls below something of it is everywhere, up to where the picture ends.
    void check_that_it_is_closed() const {
        constexpr double kAlong = 5.3, kUp = 7.1, kInside = 0.4, kPast = 4;  // Beside the end of one that just ends one looks past it.
        const std::vector<Face> faces = find_faces();
        int open = 0, places = 0;
        for (const UpperStorey::Run& run : storey_.runs) {
            const bool north = run.side == WallFrame::kNorth;
            const double until = north ? run.to - (run.ends == 0 ? kPast : kInside) : run.to - UpperStorey::kFades;
            for (double along = run.from + (run.begins == 0 ? kPast : kInside); along < until; along += kAlong) {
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

    // Around a corner no wall goes on past its end, but for so much as it stands out there: ledges and feet meet in the line of the corner. One that leans out less than the wall
    // around the corner goes on to where it meets that.
    void check_the_edges() const {
        constexpr double kLedges = 2.5, kSame = 0.1;
        int past = 0;
        const auto meets_another = [&](const UpperStorey::Part& own, const Corner& corner) {
            return std::any_of(storey_.parts.begin(), storey_.parts.end(), [&](const UpperStorey::Part& other) {
                if (other.run == own.run) return false;
                const auto first = storey_.corners.begin() + static_cast<ptrdiff_t>(other.first) * 4, last = storey_.corners.begin() + static_cast<ptrdiff_t>(other.last) * 4;
                return std::any_of(first, last, [&](const Corner& there) { return std::max({std::fabs(there.x - corner.x), std::fabs(there.y - corner.y), std::fabs(there.z - corner.z)}) < static_cast<float>(kSame); });
            });
        };
        for (const UpperStorey::Part& part : storey_.parts) {
            const UpperStorey::Run& run = storey_.runs[part.run];
            const bool north = run.side == WallFrame::kNorth;
            for (size_t i = static_cast<size_t>(part.first) * 4; i < static_cast<size_t>(part.last) * 4; i++) {
                const Corner& corner = storey_.corners[i];
                const double along = static_cast<double>(north ? corner.x : corner.y), across = static_cast<double>(north ? corner.y : corner.x), out = run.side == WallFrame::kEast ? run.at - across : across - run.at;
                const double most = std::max(out, kLedges) + kSame;
                const bool is_past = ((run.begins < 0 && run.from - along > most) || (run.ends < 0 && along - run.to > most)) && !meets_another(part, corner);
                if (is_past && !past) std::printf("%s: %.1f past the end of side %d, %.1f before it and %.1f up\n", what_.c_str(), std::max(run.from - along, along - run.to), run.side, out, static_cast<double>(corner.z) - storey_.crown);
                past += is_past;
            }
        }
        check(past == 0, what_ + ": no wall goes on past its edge");
    }

    const std::string what_;
    const StoreySite& site_;
    const bool is_broken_;
    const UpperStorey storey_;
    const bool has_walker_, is_glazed_;
    TiltedCamera camera_;
};

}  // namespace beyond
