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
#include "view/heroes.h"
#include "view/lighting.h"
#include "view/shader_set.h"
#include "view/things.h"
#include "view/trail.h"

namespace beyond {

class BrokenThings;
class Falls;
class FigurePage;
class FireShadows;
class Kinds;
class LampShade;
class PlantPage;
class PoolGame;
struct IceGame;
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
    const Heroes& heroes;              // who walks there,
    const Trails& trails;              // and where they have walked
    const Kinds* kinds = nullptr;      // there if this picture only says what everything is
    int floor = 0;                     // of the game, whose plants have a green of their own
    const Falls* falls = nullptr;      // water that stands among the things, if there is any
    int last = 0;                      // the picture before this one, blurred. 0: there is none
    const BrokenThings* broken = nullptr;  // what lies there in pieces, if anything can
    const PoolGame* pool = nullptr;    // and what somebody plays at the table of the pub
    const IceGame* ice = nullptr;
    // Whether the scene has only one pixel for each of the game (kCoarseSteps).
    bool is_coarse() const { return density.across <= 1 && !camera.is_low(); }
};

// The same for the shaders of pictures that are drawn before there is any frame: the colours of the plants of a floor of the game, and those of an
// area, with how much of them each matter takes on.
// With a `tone` they have that already, for a shader that does not know it (around_shaders.h).
void put_plant_colours(Graphics& graphics, int floor, bool snows, const Season& season = {}, const Tone* tone = nullptr);
void put_tone(Graphics& graphics, const Tone& tone);

// Sets these values of the present shader, as far as it has them.
class Look {
public:
    Look(Graphics& graphics, const ShaderSet& shaders, const Frame& frame) : graphics_(graphics), shaders_(shaders), frame_(frame) {}

    // For what belongs to these floors, and the eye. `others` are some that only what comes now has, in the places of the weakest of them.
    void put_lamps(Lamps::Floors floors = Lamps::kBoth, const std::vector<Lamp>& others = {}) const;
    // Of these only those that reach what lies between two rows, for what works its light out at its corners: a lamp without a colour takes no time there.
    void put_lamps_near(double from, double to) const;
    void put_patches(const std::vector<Lamp>& others = {}) const;  // how much the game shows of its dark rooms, for what this view has painted. put_lamps does that, too
    // The same for a thing. The game's own pictures are dark where it is dark, but a chest is painted by this view, so it has to be told.
    float hidden(const Stand& stand) const;
    void put_room(const Lighting::Room& room, float present) const;  // its mood, and how much of the room is there
    void put_returned(int room, float share) const;               // and how much of what comes back there (returned_light.h): all of it, if nobody says less
    void put_tone(const Tone& tone) const { beyond::put_tone(graphics_, tone); }  // the colours of its area. put_room does that, too,
    void put_sunlight(const Lighting::Room& room, float present = 1) const;  // and how light falls in there
    void put_pictures(const Lighting::Room& room, float floor) const;  // where that lies on a floor of this height, for a shader that does not know the windows (kPictures)
    void put_falling(RoomWindow::Style style) const;              // what becomes of it on its way (window_light.h),
    void put_opening(RoomWindow::Style style, float far = 1) const;  // and the edge and the bars of one that has numbers for that (openings.h). `far`: Rounds::far
    void put_watcher(int room, const RoomWindow& window) const;   // and whoever stands behind this one of its windows (watcher.h), for a shader that knows no other
    void put_back() const;                                        // what is behind all rooms
    void put_ways(const RoomModel& room) const;                   // what moves through the main light there,
    void put_passage(const WayLight& passage) const;  // in which the light of a room falls off
    void put_polish(const RoomModel& room, bool upper) const;     // and what one of its floors shows of what is above it (polish_shaders.h)
    void put_wind() const;                                        // and the night, if there is one
    void put_night() const;
    void put_steps() const;                                       // where grass lies that the player has walked on
    void put_matter() const;                                      // of all kinds, for the corners that carry their number
    void put_plants() const;                                      // their colours, and where their pictures lie
    int picture(Props::Kind kind) const;                          // what scenery of this kind is drawn with
    void put_patterns() const;
    // What an eye close to the ground sees of one that is made of this. `is_body`: it has a form of its own (ground_bodies.h). Without a matter: nothing
    void put_close(ClosePicture::Matter matter = ClosePicture::kMatters, bool snows = false) const;
    // How the flat pictures are read, for a target of this density.
    void put_flat(Atlas::Place place, Density density) const;
    void put_lean(bool is_upright = false) const;                 // of what stands like a card, or like the crowns of trees around Link
    void put_scenery() const;                                     // takes back what SolidThings and a thing's shade have set

private:
    void put_panes(const char* at, const char* turned, const Sunlight& light) const;
    void put_walls(const Sunlight& light) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const Frame& frame_;
};

}  // namespace beyond
