// Liquid that has run onto a floor and lies there without a frame: how deep it is at every pixel.
//
// The game's drawing says which does. Around that it has two soft bands, the floor in a darker tone and then a thin film, and only behind them all of the
// colour. What somebody has built for it, a frame or a row of stakes, has it right behind that.
//
// The floor has a flat hollow there, and the liquid stands in it up to one level. So its outline is that of the floor: it fills the joints first, goes over
// the low corners of slabs then, and what stands out looks out of it. It keeps to those bands: there is some wherever the game has all of the colour, but for a
// few lumps of the floor beside its edge, and none beyond the outer one. Its skin pulls the outline round, so no tongue and no bay is narrower than a few pixels.
//
// The stones and joints are those of the game's drawing, which our floor (ground_painter.h) has at the same places. So this is known before that is painted,
// and nobody ever sees the outline change. It is done in small steps, as a part of the model of a room (room_builder.h). Plain data in and out, so it can be
// tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/png.h"
#include "view/outlets.h"

namespace beyond {

class Sheet;
class TilePictures;
struct RoomTiles;

class FreePools {
public:
    static constexpr float kDeepest = 4, kHighest = 1;  // pixels: how deep it gets, and how much floor over its level is told apart

    // Which tiles of a floor have some, row by row. Whatever belongs to a film lies free, unless it has a bed of its own (RoomTiles::has_bed).
    enum Kind : uint8_t { kNone, kBuilt, kFree };
    static std::vector<uint8_t> kinds(const RoomTiles& tiles, bool upper);

    // A part of a floor in pixels of the game, row by row
    struct Part {
        int left = 0, top = 0;         // where it begins in the room
        int width = 0, height = 0;     // whole tiles of them. 0: nothing lies free
        std::vector<uint32_t> drawn;   // the game's drawing of liquids there, red in the lowest byte. 0: none, or so little that one sees the floor in it
        std::vector<uint32_t> floor;   // what it has below that. 0 where nobody knows
        std::vector<uint8_t> tiles;    // kinds()
        std::vector<int> hems;         // tiles of the gold border of a rug, in the same order
        int seed = 0;                  // of its small accidents
        bool is_thick = false;         // it goes over joints, and its edge is round
        float stones = 1;              // how far its edge follows those of the floor. Next to nothing is left of a fine relief, which its skin pulls straight
        std::vector<Outlet> outlets;   // where it comes out of a basin
    };
    // The one around all that lies free on one of the floors of a room
    static Part read(const Sheet& sheet, const TilePictures& pictures, const RoomTiles& tiles, bool upper);

    explicit FreePools(Part part) : part_(std::move(part)) {}
    bool step();                       // some rows more. False if nothing was left to do
    static constexpr float kTakes = 150;  // such a step at most, in thousandths of a millisecond on a PC (spare_time.h)
    const Part& part() const { return part_; }
    // After the last step. Red says how deep it is, from the highest floor to the deepest liquid (deep). Green says whether that is so there: beside it is
    // nothing, or what somebody has built.
    Pixels take() { return std::move(result_); }
    static float deep(uint8_t red) { return static_cast<float>(red) / 255 * (kDeepest + kHighest) - kHighest; }

private:
    struct Phase {
        void (FreePools::*paint)(int y);  // a row
        int pixels;                       // so many of them in one step
        bool goes_up = false;
    };
    static const Phase kPhases[];
    // Sums of everything above and to the left, so that the mean of any part is known at once
    struct Sums {
        int width = 0, height = 0;
        std::vector<double> all;
        void begin(int wide, int high);
        void add(const std::vector<float>& values, int y);
        float mean(int x, int y, int far) const;
        size_t place(int x, int y) const { return static_cast<size_t>(y * (width + 1) + x); }
    };
    struct Tones {
        float dark, light;  // than what is around it
    };

    size_t at(int x, int y) const { return static_cast<size_t>(y * part_.width + x); }
    bool is_film(size_t i) const { return part_.drawn[i] != 0 && part_.drawn[i] >> 24 < 250; }
    bool is_near(size_t i) const;
    Tones tones(int x, int y) const;
    void find_covers();
    void go(std::vector<int>& ways, int y, int back) const;
    // Row by row, in this order
    void look(int y);
    void go_down(int y);
    void go_up(int y);
    void find_bands(int y);
    void find_usual(int y);
    void find_stones(int y);
    void leave_joints(int y);
    void return_to_joints(int y);
    void raise_stones(int y);
    void add_sways(int y);
    void blur(int y);
    void blur_more(int y);
    void find_edge(int y);
    void run_out(const Outlet& outlet, int y);
    template <bool kToLeast> void look_beside(int y);
    template <bool kToLeast> void pull(int y);
    void sink(int y);
    void finish(int y);
    void wet_hem(int tile);

    Part part_;
    size_t phase_ = 0;
    int row_ = 0;
    std::vector<uint8_t> covers_;             // the tiles without any that its colour touches: it goes on below them
    // For every pixel:
    std::vector<int> to_dry_, to_film_, to_joint_;  // the ways to the nearest ones, in fifths of a pixel. Below 0 where none leads through
    std::vector<float> bright_, within_;      // how light the floor is, and how far inside of the outer band it lies: all of the colour begins at kInner
    std::vector<float> high_;                 // what of the floor holds it back. After blur_more from -1, a joint, to 1, a stone
    std::vector<float> inside_, beside_, deeps_;  // how far it is inside of the edge, the least or most of that beside it, and how deep it is there
    std::vector<uint8_t> is_free_;
    Sums lights_, bands_, highs_, blurred_;
    std::vector<float> line_, lumps_;         // rows in hand
    double all_ = 0, known_ = 0;
    float usual_ = 0, darker_ = 0, lighter_ = 0, seen_ = 1;
    Pixels result_;
};

}  // namespace beyond
