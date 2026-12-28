// Draws whatever stands like a card into the scene: creatures and people, items and what somebody carries, shots and effects.
//
// Whoever has a cell on the page of figures (figure_page.h) becomes a small body of clay from there, round and as thick as a finger. What shines
// by itself and what found no cell is drawn by its own Draw event.
#pragma once

#include <array>
#include <optional>

#include "draw/graphics.h"
#include "view/heroes.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/things.h"

namespace beyond {

class Figures {
public:
    Figures(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}
    // For an eye that goes around the player everybody is so many pixels nearer than he stands, or whoever leans on a wall would be in what hangs there.
    static constexpr double kBefore = 7;
    // What comes out of a chest is behind the front of that, and before the light in its middle. And what is drawn over others at the same place is a little nearer than they
    // are, or both would show through each other in stripes.
    // Over everything else the game draws the last things of a run: the crystals of its end go up past the stones of the gate.
    static double before_of(const Stand& stand) {
        constexpr double kEach = 0.25, kLast = 8;
        return (stand.room.below > 0 ? Stand::Room::kNearer : kBefore) + kEach * stand.over + stand.nearer + (stand.type && stand.type->last ? kLast : 0);
    }
    static constexpr double kOverHim = 4;  // And what he has in his hands is nearer than his drawing: even on its way there from behind his head, it lies over his cap.

    void begin(const Frame& frame);  // before a picture
    // `mark` is its row for the lens, and `seen` less than 1 for what only shines through something, or less than 0 for so much of all of it. Leaves
    // the shader and the blending as it needed them.
    void draw(const Frame& frame, const Stand& stand, float mark, float seen = 1);

private:
    bool is_full() const { return shaders_.have_all(); }
    TiltedCamera::Moved moved(const Frame& frame, const Stand& stand) const;
    Matrix upright(const Frame& frame, const Stand& stand) const;
    void draw_card(const Frame& frame, const Stand& stand, float mark, float seen);
    void draw_itself(const Frame& frame, const Stand& stand, float mark, float seen);
    void draw_below(const Frame& frame, const Stand& stand, const Graphics::Retouch& how_drawn);
    void put_place(const Frame& frame, const Stand& stand, float shade, float seen, bool upright);
    void put_kept(const Frame& frame, const Stand& stand, bool knows);
    void put_gate(const Stand& stand);
    void put_ice(const Frame& frame, const Stand& stand, bool there);
    void put_wading(const Frame& frame, const Stand& stand);
    void put_light(const Frame& frame, const Stand& stand, float shade);
    float shade_at(const Frame& frame, const Stand& stand) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    std::array<std::optional<TiltedCamera::Moved>, Heroes::kMost> heroes_;  // On a coarse scene what somebody bears goes with him.
};

}  // namespace beyond
