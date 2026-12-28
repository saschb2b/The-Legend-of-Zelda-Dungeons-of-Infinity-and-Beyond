// The fog that lies on the ground of the forest, a hand deep: between the trunks and at the banks of puddles, thinner on the way, and nowhere on open
// water. It flows by itself and answers whoever walks or strikes there (fog_flow.h).
//
// It is a skin over the ground, higher where there is more, and drawn in strips from the back to the front together with all that stands there: so
// a foot or a trunk stands in it. Every strip is soft at its ends, and two of them together are exactly as thick as one. Between blades of grass such an end
// winds, or their tips would stand in straight rows.
//
// An eye that goes around the player has no order from the back to the front, but it knows how far away everything is. So all of the fog comes at once there,
// after what stands in it, as a few skins one over the other of which each has its part of it: into that a trunk sinks softly from every side.
//
// Elsewhere there is none, and nothing is worked out. But whatever is on the stage can let some out (Pour): then it falls from an edge there, spreads over
// the floor around it, with a light in it, and dries up when no more comes.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/fog_flow.h"
#include "view/look.h"
#include "view/quality.h"
#include "view/rings.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/stir.h"

namespace beyond {

class GroundFog {
public:
    GroundFog(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void open(Quality quality);
    void clear();
    void take_over(const GroundFog& other);  // what another one has worked out until now, in the same quality
    // Once for all pictures of a step of the game. The stirs are those of its effects. Whoever walks is known here.
    void step(const Frame& frame, int64_t time, int passed, const std::vector<Stir>& stirs);

    // A picture, with all strips that it has on this level (things.h). There are none on most.
    void begin(const Frame& frame, int level, RoomModels::Which which);
    double next() const { return next_; }  // up to this row everything that stands has to be there before the next one, or infinity
    void draw(const Frame& frame);         // that one

    // Or all of it at once for an eye that goes around the player, when everything that hides something is there.
    void draw_around(const Frame& frame);

private:
    struct Walker {
        int instance = 0;
        double x = 0, y = 0, air = 0;
        bool seen = false;
    };
    struct Home {
        float x = 0, y = 0;
    };
    struct Cut {
        double row = 0, order = 0;  // on the ground, and among what stands (each_from_the_back)
        float swings = 0;           // so far to both sides of that row, so that no straight line runs through the meadow
        float phase() const;        // each has a line of its own,
        float at(float x) const;    // and is here at this column
    };
    // Who asks for one cell after the other. The shade of the crowns is soft, so it is only looked for here and there.
    struct Asking {
        const GroundFog& fog;
        const Frame& frame;
        mutable int column = 1 << 20, row = 1 << 20;
        mutable float shades[4] = {};
        float shade_at(float x, float y) const;
    };
    // What falls from an edge: a sheet of its own from there down to the floor
    struct Fall {
        static constexpr int kSteps = 32;
        Pour pour;
        float much[kSteps] = {};  // what has come over the edge in each of the last steps, the newest first
        int age = 0;              // steps since it has begun
        float fallen = 0;         // where in the structure the sheet has begun
        float gone = 0;           // and up to where it has come out over the floor
        bool seen = false;        // it is on the stage now
        bool is_dry() const;
    };
    static FogFlow::Ground ask(const void* self, float x, float y);
    FogFlow::Ground ground_at(const Asking& asking, float x, float y) const;
    void follow(const Frame& frame, int passed);
    void let_fall(const std::vector<Pour>& pours, int passed);
    Rectangle part_of_floor(const Frame& frame);
    void draw_fall(const Frame& frame, const Fall& fall);
    void read_noise();
    void read(const float* across, const float* down, int count, int channel, float* values) const;
    void find_forms(const Home* homes, const float* calm, float torn, int count, float* forms) const;
    float noise_at(float u, float v) const;
    float form_at(float x, float y, float torn) const;
    float thick_from(float x, float y, float across, float down) const;
    void put_lights();
    static constexpr int kLights = 3;  // of what pours, in the shader as well
    static constexpr int kNoise = 64, kAtOnce = 64;
    void find_cuts(const Frame& frame);
    void build(const Frame& frame);
    void leave_out_unseen(const TiltedCamera& camera);
    void put_all(const Frame& frame);
    void find_next();

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    std::vector<uint8_t> noise_;    // its first two channels, with kNoise points in every direction
    FogFlow flow_;
    Rings puddles_;
    bool is_there_ = false;
    bool lies_here_ = false;        // by itself
    Rectangle around_;              // or else as much of the floor as it can reach,
    bool low_ = false, tall_ = false;  // that is the lower one, and the only one of its room
    int level_ = 0;                 // of what stands there
    float floor_ = 0;               // and how high it is
    float grain_ = 1, torn_ = 1;    // how much finer the structure of the fog is here than in the forest, and how much of it is there
    std::vector<Fall> falls_;
    std::vector<FogFlow::Source> sources_;
    int64_t time_ = 0;
    int apart_ = 8;                 // rows of the ground from one strip to the next
    int cell_ = 4, every_ = 2;      // of the flow in the forest
    bool is_small_ = false;         // in the smallest quality the corners say how thick it lies
    bool is_fine_ = false;
    bool is_plain_ = false;         // and in both lighter ones those of what pours do, without any structure in between
    int skins_ = 1;                 // for an eye that goes around the player,
    bool goes_around_ = false;      // which is there now,
    int came_ = 0;                  // and the steps since it is, up to those in which the fog comes
    uint32_t ground_known_ = 0;     // of which rooms it knows the ground
    std::vector<Walker> walkers_;
    std::vector<Stir> stirs_;
    std::vector<Cut> cuts_;
    size_t strip_ = 0;              // the next one
    double next_ = 0;
    // The corners of its skin in this picture: the middles of the cells that one sees
    std::vector<Vertex> corners_, fall_corners_;
    std::vector<float> thick_;
    std::vector<float> calm_, forms_;  // of one row of them: how much of the structure is there, and how thick
    std::vector<uint8_t> shows_;       // of each of them: whether one sees any fog from there to the next one and to the two below
    std::vector<float> begins_, ends_;  // the rows where the strip does it, for each column of them
    std::vector<Home> homes_;
    int first_column_ = 0, first_row_ = 0, columns_ = 0, rows_ = 0;
    float early_ = 0;               // so many steps before the last one it is
    float from_x_ = 0, from_y_ = 0;  // the homes of its structure are counted from here, so that the numbers stay small
};

}  // namespace beyond
