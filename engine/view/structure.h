// How the surfaces in the flat pictures look from close by: the skins of all rooms in the picture (skins.h) on one canvas, which is laid out
// like the one with the flat pictures but has a few pixels for each one of them: three across and three down in the best qualities, and in the
// lighter ones two, which only have two bytes (skin_texture.h).
//
// It shows more of the room than the picture, so it stays as it is until the camera has gone some way or something has changed.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/look.h"
#include "view/prints.h"
#include "view/roofs.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/skins.h"
#include "view/thing_skins.h"

namespace beyond {

class Structure {
public:
    Structure(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms), skins_(graphics, rooms), bodies_(graphics, shaders) {}

    void open(bool full);
    void close();

    // At the beginning of a picture, with the rooms of it and the part of them that the flat pictures show.
    void begin(const Atlas& atlas);
    // Takes the black lines out of what one of the game's maps has just drawn on one of the flat pictures (skins.h).
    void take_lines(Atlas::Place place, int map) const { skins_.draw_over(place, map); }
    // What the game draws over the floors and walls in this picture stays as it is drawn there: this part of the room, on one of the flat
    // pictures.
    void leave(Atlas::Place place, const Rectangle& part);
    // Draws the pictures of all solid things on the canvas with the flat ones, without their black lines.
    void lay(std::vector<Stand>& stands, SolidThings& bodies, const TiltedCamera& camera) { bodies_.lay(stands, bodies, camera); }
    void draw(const Frame& frame, const Roofs& roofs);  // these say which stones of walls are there
    void press(const Atlas& atlas, const Prints& prints);  // on a canvas of their own, for the upper floor. Only the best qualities have it

    // For the present shader (skin_shaders.h). Things have their pictures below the others (solid_things.h).
    void put(const Atlas& atlas, bool things) const;
    int prints() const { return prints_; }

private:
    void draw_fine(const Frame& frame);  // of drawings that are finer than those of the game

    static constexpr int kHeight = Atlas::kCells;  // of what is not things, in those
    static constexpr float kFar = 8;              // that the camera may go until it is drawn anew
    struct Left {
        Atlas::Place place;
        Rectangle part;
        bool operator==(const Left& other) const {
            return place == other.place && part.left == other.part.left && part.top == other.part.top && part.right == other.part.right &&
                part.bottom == other.part.bottom;
        }
    };
    struct Known {                                // what is on the canvas
        float x = 0, y = 0;                       // the corner of the part of the room
        uint32_t skins = 0, rooms = 0;
        int roofs = 0;
        std::vector<Left> left;
        bool operator==(const Known& other) const {
            return x == other.x && y == other.y && skins == other.skins && rooms == other.rooms && roofs == other.roofs && left == other.left;
        }
    };

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    Skins skins_;
    ThingSkins bodies_;
    int fine_ = 0;                                // texels side by side in a pixel of the game
    bool is_small_ = false;
    int canvas_ = 0, things_ = 0, prints_ = 0;
    bool is_new_ = true;
    Known known_;
    std::vector<Left> left_;
};

}  // namespace beyond
