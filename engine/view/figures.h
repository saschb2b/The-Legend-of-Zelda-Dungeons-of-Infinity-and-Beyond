// Draws whatever stands like a card into the scene: creatures and people, items and what somebody carries, shots and effects.
//
// Whoever has a cell on the page of figures (figure_page.h) becomes a small body of clay from there, round and as thick as a finger. What shines
// by itself and what found no cell is drawn by its own Draw event.
#pragma once

#include "draw/graphics.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/things.h"

namespace beyond {

class Figures {
public:
    Figures(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void begin(const Frame& frame);  // before a picture
    // `mark` is its row for the lens, and `seen` less than 1 for what only shines through something. Leaves the shader and the blending as it
    // needed them.
    void draw(const Frame& frame, const Stand& stand, float mark, float seen = 1);

private:
    bool is_full() const { return shaders_.have_all(); }
    TiltedCamera::Moved moved(const Frame& frame, const Stand& stand) const { return stand.borne && has_hero_ ? hero_ : frame.camera.moved(stand.spot, stand.middle); }
    Matrix upright(const Frame& frame, const Stand& stand) const;
    void draw_card(const Frame& frame, const Stand& stand, float mark, float seen);
    void draw_itself(const Frame& frame, const Stand& stand, float mark, float seen);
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
    bool has_hero_ = false;             // On a coarse scene
    TiltedCamera::Moved hero_{0, 0};    // what the player bears goes with him.
};

}  // namespace beyond
