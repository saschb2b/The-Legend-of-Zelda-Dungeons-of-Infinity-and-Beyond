// What stands at the wall of a house reaches into it, as the game draws it: the back of a shelf, and a hearth with its hollow. Its own view draws walls
// first, so they hide nothing of that. An eye that goes around the player (all_around.h) would see the wall in there, instead of soot and boards. So for it
// the wall goes back into the shade behind such a body, just as far as it would hide something of that, and only where the body itself closes the hole. Where he
// stands before that and the eye comes over the wall, the body gives way, and one looks into a niche.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <vector>

#include "draw/graphics.h"
#include "view/relief.h"

namespace beyond {

class WallNiches {
public:
    // A body that stands in the room, with four corners for each quad
    void add(const std::vector<Corner>& body);
    // Lets the walls in the north go back in a room that is closed on all sides. What stands before the other ones turns its side or its back to them.
    void open(Relief& relief) const;
    // So many pixels of all those bodies do these walls hide. At its outline a body may go into a wall.
    int count_hidden(const Relief& relief) const;
    // And through so many does one see that a wall is missing: nothing stands before them.
    int count_open(const Relief& before, const Relief& after) const;

private:
    struct Hole { double from, to, low, high; };  // of a wall: along it, and how high
    // What one sees of something from the south, pixel by pixel: how far to the south its nearest face there is
    class Front {
    public:
        static constexpr float kNothing = -1e9f;
        Front(int left, int width, int height) : left_(left), width_(width), height_(height), seen_(static_cast<size_t>(width * height), kNothing) {}
        Front bare() const { return Front(left_, width_, height_); }
        void add_body(const Corner* quad);  // the upper left corner, the upper right, the lower left and the lower right one (solids.h)
        void add_wall(const Corner* quad);  // its corners go around it (relief.h)
        void close_joints();
        bool reaches(const Corner* quad) const;
        // A wall hides something of this in there, or is so close behind it that one would see both.
        std::vector<Hole> hidden_by(const Front& wall) const;
        int count_before(const Front& wall) const;  // so many pixels of this does it really hide
        bool is_at(int x, int up) const { return x >= left_ && x < left_ + width_ && up >= 0 && up < height_ && seen(x - left_, up) != kNothing; }
        template <typename Test>
        int count(Test&& test) const {
            int pixels = 0;
            for (int up = 0; up < height_; up++) {
                for (int along = 0; along < width_; along++) pixels += test(left_ + along, up);
            }
            return pixels;
        }

    private:
        struct Box { int from, to, low, high; bool more_left, more_right; };  // pixels, the last ones as well, and whether the body goes on beside them
        void add(const Corner& a, const Corner& b, const Corner& c);
        float seen(int along, int up) const { return seen_[static_cast<size_t>(up * width_ + along)]; }
        bool covers(int from, int to, int up) const;
        bool is_hidden(const Front& wall, int along, int up, float least) const;
        int left_, width_, height_;
        std::vector<float> seen_;
    };
    // Whether one sees a part of the walls from the south
    static bool is_northern(const Relief::Part& part) { return part.across == 0 && part.down == 1; }
    static void cut(std::vector<Corner>& wall, const Hole& hole, std::vector<Corner>& inside);
    static void add_sides(const std::vector<Hole>& holes, size_t which, const Corner& stone, double face, double foot, std::vector<Corner>& sides);
    static void push_back(std::vector<Corner>& wall, const std::vector<Hole>& holes);  // The wall goes back there.
    static Front front_of(const Relief& relief, const Relief::Part& part, const Front& as);
    std::vector<Front> fronts_;
};

}  // namespace beyond
