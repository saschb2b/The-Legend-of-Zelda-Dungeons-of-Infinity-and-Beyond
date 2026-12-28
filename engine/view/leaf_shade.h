// The shadow of a tree that stands beside an opening in the wall of a ruin (Opening::leaves). Some of its boughs hang into the light that falls in there, leaf by leaf,
// and sway a little. Further into the room the edge of its crown ends that light.
//
// The boughs lie on the canvas of the shadows (shadows.h) in what takes the main light, and only where the light of the opening is: no other place gets darker, no lamp
// is less bright, and a picture asks for nothing more. Some trees are grown once. Which of them it is and how far each bough reaches down follows from the opening's place,
// so two openings side by side are never alike. So does the side on which it stands if nobody knows that better (RoomWindow::boughs).
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/shader_set.h"
#include "view/sunlight.h"

namespace beyond {

// The light of one opening on a floor. `x` and `y` are where it ends.
struct LeafField {
    float x = 0, y = 0;
    float aside_x = 1, aside_y = 0;  // what a pixel along its wall is there, towards the tree,
    float back_x = 0, back_y = -1;   // and one back to that wall
    float wide = 0;                  // half of it
    float much = 0;                  // of it the tree takes so much. 0: there is none
    int tree = 0;
    float own = 0;                   // From -1 to 1. By that its boughs hang elsewhere than those of the same tree before another opening.
};
LeafField leaf_field_of(const Sunlight& light, const RoomWindow& window, float floor);
// Where the two shafts of light end, relative to the middle of the opening projected onto the ground.
struct SunRays {
    static constexpr float kSway = 0.0175f;  // once in six seconds
    float here[4] = {};
    float in_air(float x, float y) const;
};
SunRays sun_rays(int room, const RoomWindow& window, float stir);
// How much of that light the crown keeps from a place, from 0 to 1. Whoever stands below single leaves is larger than these.
// The same falloff ends the opening in passes (window_shaders.h). It never covers the light of the sky.
float shade_of_crown(const LeafField& field, float x, float y);

class LeafShade {
public:
    static constexpr int kTrees = 4;

    LeafShade(Graphics& graphics, const ShaderSet& shaders) : graphics_(graphics), shaders_(shaders) {}

    void open();
    void close();
    void draw(const LeafField& field, float time) const;  // which counts steps

private:
    float much_of(const LeafField& field) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    int mesh_ = 0;
    std::vector<uint32_t> first_;  // of the leaves of each bough, and where the last of them end
};

}  // namespace beyond
