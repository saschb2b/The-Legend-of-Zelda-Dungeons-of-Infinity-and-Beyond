// What one picture is made with, and how the shaders of everything in the light get to know it: the lamps and the eye, the mood of a room,
// the wind, and what things are made of.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/solid_things.h"
#include "view/camera.h"
#include "view/fitting.h"
#include "view/lighting.h"
#include "view/shader_set.h"
#include "view/things.h"
#include "view/trail.h"

namespace beyond {

class Falls;
class FigurePage;
class FireShadows;
class Kinds;
class LampShade;
class PlantPage;
class ReturnedLight;
class ShadeMaps;
class Shadows;
struct Stage;

struct Frame {
    const TiltedCamera& camera;
    const Atlas& atlas;
    const Lighting& lighting;
    const Stage& stage;
    const std::vector<Stand>& stands;  // in order
    const SolidThings& bodies;              // of those that are solid
    const FigurePage& figures;         // and of the others
    const PlantPage& plants;           // empty where every leaf is drawn
    const ShadeMaps& shades;           // what stands still in the rooms keeps from their floors
    const LampShade& fires;            // and what of the light of lamps,
    const FireShadows& moving;         // of which whoever moves keeps some as well
    const Shadows& shadows;            // The canvas with all of that
    const ReturnedLight& returned;     // and what walls and floors throw back
    int flat = 0;                      // the canvas with the flat pictures
    Density density;                   // of the scene
    float time = 0;                    // counts the steps of the game (passed.h)
    double link_x = 0, link_y = 0;     // where the player walks,
    double walked_x = 0, walked_y = 0;  // and where he is seen, which is the same but for a picture between two steps (between.h)
    bool has_link = false;
    const Trail& trail;                // where he has walked
    const Kinds* kinds = nullptr;      // there if this picture only says what everything is
    int floor = 0;                     // of the game, whose plants have a green of their own
    const Falls* falls = nullptr;      // water that stands among the things, if there is any
    int last = 0;                      // the picture before this one, blurred. 0: there is none
    // Whether the scene has only one pixel for each of the game (kCoarseSteps).
    bool is_coarse() const { return density.across <= 1 && !camera.is_low(); }
};

// The same for the shaders of pictures that are drawn before there is any frame: the colours of the plants of a floor of the game, and those of an
// area, with how much of them each matter takes on.
void put_plant_colours(Graphics& graphics, int floor, bool snows);
void put_tone(Graphics& graphics, const Tone& tone);

// Sets these values of the present shader, as far as it has them.
class Look {
public:
    Look(Graphics& graphics, const ShaderSet& shaders, const Frame& frame) : graphics_(graphics), shaders_(shaders), frame_(frame) {}

    // For what belongs to these floors, and the eye. `other` is one that only what comes now has, in the place of the weakest of them.
    void put_lamps(Lamps::Floors floors = Lamps::kBoth, const Lamp* other = nullptr) const;
    void put_patches() const;                                     // how much the game shows of its dark rooms, for what this view has painted. put_lamps does that, too
    // The same for a thing. The game's own pictures are dark where it is dark, but a chest is painted by this view, so it has to be told.
    float hidden(const Stand& stand) const;
    void put_room(const Lighting::Room& room, float present) const;  // its mood, and how much of the room is there
    void put_returned(int room, float share) const;               // and how much of what comes back there (returned_light.h): all of it, if nobody says less
    void put_tone(const Tone& tone) const { beyond::put_tone(graphics_, tone); }  // the colours of its area. put_room does that, too,
    void put_sunlight(const Lighting::Room& room, float present = 1) const;  // and how light falls in there
    void put_falling(RoomWindow::Style style) const;              // what becomes of it on its way (window_light.h)
    void put_back() const;                                        // what is behind all rooms
    void put_ways(const RoomModel& room) const;                   // what moves through the main light there,
    void put_polish(const RoomModel& room, bool upper) const;     // and what one of its floors shows of what is above it (polish_shaders.h)
    void put_wind() const;                                        // and the night, if there is one
    void put_night() const;
    void put_steps() const;                                       // where grass lies that the player has walked on
    void put_matter() const;                                      // of all kinds, for the corners that carry their number
    void put_plants() const;                                      // their colours, and where their pictures lie
    int picture(Props::Kind kind) const;                          // what scenery of this kind is drawn with
    void put_patterns() const;
    // How the flat pictures are read, for a target of this density.
    void put_flat(Atlas::Place place, Density density) const;
    void put_lean() const;                                        // of what stands
    void put_scenery() const;                                     // takes back what SolidThings and a thing's shade have set

private:
    Graphics& graphics_;
    const ShaderSet& shaders_;
    const Frame& frame_;
};

}  // namespace beyond
