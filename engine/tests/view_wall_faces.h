// The faces of the walls of a room, for the tests that look whether something lies on them (view_hangings.cpp, view_rooms.cpp).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

#include "view/relief.h"
#include "view/wall_frame.h"

namespace beyond {

using Place = WallFrame::Place;
inline Place from_to(const Place& a, const Place& b) { return {b.x - a.x, b.y - a.y, b.z - a.z}; }
inline double dot(const Place& a, const Place& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Place cross(const Place& a, const Place& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

class WallFaceMap {
public:
    explicit WallFaceMap(const Relief& relief) {
        for (const Relief::Part& part : relief.parts) {
            if (part.layer != Relief::kSteep) continue;
            // Of the tops only those of low walls: what hangs there lies on them, too.
            const float highest = part.pass == Relief::kRoof ? static_cast<float>(Walls::kLowRise) + 2 : 1000;
            for (uint32_t i = part.first; i < part.first + part.count; i++) {
                const Corner* const at = &relief.corners[i * 4];
                if (std::max({at[0].z, at[1].z, at[2].z, at[3].z}) < highest) add(at);
            }
        }
    }
    // Whether a wall is straight behind a place, near enough, and none before it. Its stones stand out from its plane, and what hangs there
    // is drawn over them.
    bool has(const Place& place) const {
        constexpr double kBehind = 6.5, kBefore = 12.5, kBeside = 4;  // the bowls of a light stand out furthest
        const auto found = near_.find(tile_of(place.x, place.y));
        if (found == near_.end()) return false;
        bool has = false;
        for (const size_t number : found->second) {
            const Face& face = faces_[number];
            const double out = dot(from_to(face.corners[0], place), face.out);
            const double beside = beside_of(face, place);
            has = has || (out > -kBehind && out < kBefore && beside < kBeside);
            if (out < -kBehind && out > -kBefore && beside < -kBeside) return false;
        }
        return has;
    }

private:
    struct Face {
        std::array<Place, 4> corners;  // around it
        Place out;
    };
    static std::pair<int, int> tile_of(double x, double y) { return {static_cast<int>(std::floor(x / kTile)), static_cast<int>(std::floor(y / kTile))}; }

    void add(const Corner* at) {
        Face face;
        for (size_t i = 0; i < 4; i++) face.corners[i] = {static_cast<double>(at[i].x), static_cast<double>(at[i].y), static_cast<double>(at[i].z)};
        face.out = cross(from_to(face.corners[0], face.corners[2]), from_to(face.corners[1], face.corners[3]));
        const double size = std::sqrt(dot(face.out, face.out));
        if (size < 0.01) return;
        // It looks up a little.
        const double turn = (face.out.z < 0 ? -1 : 1) / size;
        face.out = {face.out.x * turn, face.out.y * turn, face.out.z * turn};
        if (face.out.z < 0.05) return;  // where a wall is cut
        constexpr double kNear = 10;
        const auto [west, east] = std::minmax({face.corners[0].x, face.corners[1].x, face.corners[2].x, face.corners[3].x});
        const auto [north, south] = std::minmax({face.corners[0].y, face.corners[1].y, face.corners[2].y, face.corners[3].y});
        const auto first = tile_of(west - kNear, north - kNear), last = tile_of(east + kNear, south + kNear);
        for (int row = first.second; row <= last.second; row++) {
            for (int column = first.first; column <= last.first; column++) near_[{column, row}].push_back(faces_.size());
        }
        faces_.push_back(face);
    }

    // How far a place is outside of the edges of a face, or inside if that is less than 0.
    static double beside_of(const Face& face, const Place& place) {
        double most = -1e6;
        Place middle{};
        for (const Place& corner : face.corners) middle = {middle.x + corner.x / 4, middle.y + corner.y / 4, middle.z + corner.z / 4};
        for (size_t i = 0; i < 4; i++) {
            const Place &corner = face.corners[i], along = from_to(corner, face.corners[(i + 1) % 4]);
            Place away = cross(along, face.out);
            const double size = std::sqrt(dot(away, away));
            if (size < 0.01) continue;
            const double turn = dot(from_to(corner, middle), away) > 0 ? -1 : 1;
            most = std::max(most, dot(from_to(corner, place), away) * turn / size);
        }
        return most;
    }

    std::vector<Face> faces_;
    std::map<std::pair<int, int>, std::vector<size_t>> near_;
};

}  // namespace beyond
