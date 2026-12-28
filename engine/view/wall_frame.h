// A drawing on one of the four walls of a room as its own small room: along the wall, down it and out of it. The game draws what hangs on a
// wall as seen from above, always with its top at the outer edge. Seen from the front all four are the same.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/walls.h"

namespace beyond {

class WallFrame {
public:
    enum Side : uint8_t { kNorth, kSouth, kWest, kEast };  // the wall as seen from the room

    WallFrame() = default;
    // `left` and `top` are the corner of the drawing in the flat picture, `wide` and `tall` its size as seen from the front.
    WallFrame(Side side, double left, double top, double wide, double tall) : side_(side), left_(left), top_(top), wide_(wide), tall_(tall) {}
    // Finds out where the wall is, beginning so far `along` the drawing: a door has its opening in the middle. False if there is none. Only
    // the first `deep` rows of the drawing are on it. Those below are in front of it, in the flat picture.
    bool hang(const Walls& walls, double along, double deep);
    bool hang(const Walls& walls, double along) { return hang(walls, along, tall_); }
    bool hang(const Walls& walls) { return hang(walls, wide_ / 2); }
    // The wall south of a lower floor is cut below what hangs on it. This puts the drawing upright on its top instead, so that a row of it
    // stands there. False if there is no such wall.
    bool stand(const Walls& walls, double row);
    // A deep sill needs a longer bracket for the bowls below it.
    void extend_bracket(double by) { reach_ = by; }
    double extra_reach() const { return reach_; }
    void leave_room_for_lid() { over_chest_ = true; }
    bool is_over_chest() const { return over_chest_; }
    bool is_standing() const { return stands_; }
    bool is_over_door() const { return over_door_; }  // and then there is the way out of the lower floor below it
    // From now on all rows of the drawing are on the wall, a little closer together.
    void gather();
    // Lays the drawing on a low wall from just behind the feet of whoever stands before it up to its outer edge.
    void set_back();
    // What hangs there is nearer to the viewer than everybody before that wall.
    bool is_near() const { return is_low(); }
    // It is a wall over which one looks into the room, or one along which one looks. In a room that is seen from all around there are neither.
    bool is_low() const { return side_ == kSouth && !around_; }
    bool is_aside() const { return (side_ == kWest || side_ == kEast) && !around_; }
    bool is_around() const { return around_; }
    Side looks() const { return around_ ? kNorth : side_; }  // as which wall one sees it
    // The same on another piece of such a wall.
    WallFrame moved(double x, double y) const;
    bool is_like(const WallFrame& other) const;  // but for less than what one could see
    // Whether the wall is there. In a corner another one stands before it, and the flat picture has more of both than the room.
    bool is_wall(double along, double down) const;
    // Takes away what would be in that one of a body on this wall. It has four corners for each face.
    void cut(std::vector<Corner>& corners) const;
    double first(double down) const { return first_.at(up(down)); }  // where it begins there,
    double last(double down) const { return last_.at(up(down)); }    // and where it ends

    // All of these are pixels from the upper left corner of the drawing, and `out` from the wall.
    struct Place { double x, y, z; };
    Place at(double along, double down, double out) const;
    // The same place in the flat picture.
    struct Shown { double u, v; };
    Shown shown(double along, double down) const;
    // A direction there as one in the room, one pixel long.
    Place way(double along, double down, double out) const;

    Side side() const { return side_; }
    double left() const { return left_; }
    double top() const { return top_; }
    double wide() const { return wide_; }
    double tall() const { return tall_; }
    // How high a place of the drawing is on its wall, from 0 to 1.
    double up(double down) const { return low_ + (high_ - low_) * (1 - down / deep_); }

private:
    void find_out();  // the way out of the wall from the ways along and down it
    // Where a wall ends: at its foot, how much further that is at its top, and the part of its height above which it goes on to another end.
    struct End {
        double along, leans, till, stops;
        double at(double up) const { return up > till ? stops : along + leans * up; }
    };
    static constexpr double kFar = 1e6, kAll = 9;
    Walls::Kind kind() const { return is_low() ? Walls::kLow : Walls::kHigh; }
    double along_of(double x, double y) const;  // of a place in the flat picture
    static const Walls::Tile& tile_at(const Walls& walls, const Shown& shows);
    Walls::Place place_of(const Walls& walls, const Walls::Place& foot, double rows, int height) const;
    void lay(const Walls& walls, const Walls::Place& foot, double along, double line, double deep);
    End find_end(const Walls& walls, double along, double line, int towards) const;

    Side side_ = kNorth;
    double left_ = 0, top_ = 0, wide_ = 0, tall_ = 0;
    Place corner_{}, along_{}, down_{}, out_{};
    double deep_ = 1, reach_ = 0;
    double down_length_ = 1;  // of one row of the drawing
    double low_ = 0, high_ = 1;
    bool stands_ = false, over_chest_ = false, over_door_ = false, around_ = false;
    End first_{-kFar, 0, kAll, -kFar}, last_{kFar, 0, kAll, kFar};
};

}  // namespace beyond
