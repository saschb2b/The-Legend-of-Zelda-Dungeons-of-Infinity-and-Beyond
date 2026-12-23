// Makes small events of light, matter and movement out of the game's effects (docs/VIEW.md).
//
// The game draws its explosions, sparks and splinters like everything else. While it does, this looks at each of them: when one
// appears, moves or has gone, particles fly, a lamp shines for a moment, or something stays on the floor for a while. The game's own
// picture is left out where this has a better one, but never what it tells. Nothing here changes the game.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/drawing.h"
#include "script/names.h"
#include "view/bands.h"
#include "view/camera.h"
#include "view/lighting.h"
#include "view/marks.h"
#include "view/particle_drawing.h"
#include "view/particles.h"
#include "view/quality.h"
#include "view/rooms.h"
#include "view/storm.h"
#include "view/things.h"

namespace beyond {

class World;

class Effects {
public:
    Effects(World& world, Drawing& drawing, const RoomModels& rooms);

    // The quality decides how many particles there may be. `noise` is the picture that the shaders have.
    void open(Quality quality, const Pixels& noise);
    void clear();                // the next picture has nothing in common with this one

    // Before the game draws, after so many steps of it. `floor` and `room` say where the player is.
    void begin(int64_t steps);
    // One of its things, that is drawn now. False if this view has something better than its picture.
    bool see(Instance& instance, const Stand& stand);
    // The same for what has come to rest and is a part of the floor's picture now.
    bool see_at_rest(Instance& instance);
    // When all are known: everything moves on, in the light of the last picture. `time` counts the pictures.
    void end(const std::vector<Stand>& stands, const Lighting& lighting, const TiltedCamera& camera, int64_t time);

    const std::vector<Particle>& particles() const { return particles_.all(); }
    const std::vector<Particle>& shown() const { return shown_; }  // only in this picture
    const std::vector<ParticleDrawing::Piece>& pieces() const { return pieces_; }
    const std::vector<Lighting::Guest>& lamps() const { return lamps_; }
    const Marks& marks() const { return marks_; }
    const Storm& storm() const { return storm_; }

private:
    // An effect of the game that is being watched.
    struct Sight {
        int id = 0, object = -1;
        int age = 0;             // steps since it was first seen. 0 in its first picture
        bool seen = false;       // in this picture,
        bool wanted = true;      // and whether the game's own picture of it is, too
        Instance* instance = nullptr;    // only while it is looked at
        double x = 0, y = 0;     // of its middle on the floor or on a wall
        double z = 0;
        double foot = 0;         // the row of the flat picture that is on the floor
        double aside = 0;        // the way from its place in the flat picture to that in the room
        Particle::Depth depth;
        double last_x = 0, last_y = 0;  // where it was in the picture before
        float picture = 0;       // the one of its sprite that is shown, and the one before
        float last_picture = 0;
        float held[4] = {};      // for whoever watches it
    };
    using Watch = bool (Effects::*)(Sight& sight);
    struct Kind {
        const char* object;      // and all that descend from it, unless they have a kind of their own
        Watch watch;             // in every picture. False: the game's picture is not wanted. nullptr: never
        int number = 0;          // for kinds that are watched alike
        Watch leave = nullptr;   // when it has gone
    };
    static const Kind kKinds[];
    int number_of(const Sight& sight) const { return kKinds[kinds_[static_cast<size_t>(sight.object)]].number; }

    struct Glow {                // a lamp for a moment
        Lamp lamp;
        int name = 0;
        int age = 0, life = 10;  // in steps
        float weight = 1;
    };

    // --- For all kinds -----------------------------------------------------------------------------------------------
    Sight& find_sight(Instance& instance);
    void describe(Instance& instance, const Stand& stand, Sight& sight) const;
    bool is_still() const;       // the game waits, and so does everything here
    static float ground(const void* self, float x, float y, bool& low);
    double read(const Sight& sight, Name name, double otherwise = 0) const;
    int many(float count) const;         // so many particles in this quality
    bool now(const Sight& sight, int every, int from = 0) const;  // whether a step in this picture is one of every so many
    float chance() { return particles_.chance(); }
    float between(float least, float most) { return particles_.between(least, most); }
    float around(float middle, float far) { return particles_.around(middle, far); }

    // One that starts at a point of the flat picture, so high over the floor there.
    Particle at(const Sight& sight, double x, double y, double up = 0) const;
    // The same for a point of its own upright picture.
    Particle on(const Sight& sight, double x, double y) const;
    void add(const Particle& particle, float matters = 1) { particles_.add(particle, matters); }
    // Only in this picture, for what always goes with its thing. It does not move by itself.
    void show(Particle particle);

    // --- Pieces of effects (effects_pieces.cpp) ----------------------------------------------------------------------
    void add_sparks(const Particle& from, int count, float speed, const Colour& colour);
    void add_flash(const Particle& from, float size, int life, const Colour& colour, float strength = 1);
    void add_dust(const Particle& from, int count, float far, float size, const Colour& colour, float strength);
    void add_glint(const Particle& from, float size, int life, const Colour& colour);
    void add_ring(const Particle& from, float size, int life, const Colour& colour, float strength);
    // Bits of something hard that jump about and lie there for a moment.
    void add_chips(const Particle& from, int count, float speed, float rise, float size, const Colour& colour);
    void add_leaf(const Particle& from, float size, const Colour& colour, bool is_twig = false);
    // Cuts a picture into pieces that fly apart.
    struct Breaking {
        int cell = 4;            // pixels
        float speed = 1, rise = 1.6f, weight = 0.2f, bounce = 0.35f, spin = 0.25f;
        int life = 70;
    };
    void break_up(const Sight& sight, int sprite, double picture, double x, double y, const Breaking& how);
    // Makes a particle a part of one of the game's pictures, so many pixels wide and high. False if there is no such picture.
    bool cut(Particle& piece, int sprite, double picture, float left, float top, float wide, float high) const;
    void add_lamp(const Particle& from, float reach, const Colour& colour, int life, float up = 10);
    double wall_behind(double x, double y, bool low, double most) const;  // how far the next one is to the north, or `most`
    void show_light(const Particle& at, float size, const Colour& colour, float strength);  // soft, around a point,
    void show_pool(const Particle& at, float size, const Colour& colour, float strength);   // and on the floor below it
    Band& find_band(const Sight& sight) { return bands_.find(sight.id, sight.depth); }  // its own
    // Behind a small thing that flies: a band as wide as this across its way.
    void draw_trail(const Sight& sight, const Particle& middle, float wide, float life, const Colour& colour, float strength);

    // --- The sword (effects_sword.cpp) -------------------------------------------------------------------------------
    bool watch_sword(Sight& sight);
    void swing(Sight& sight, Instance& link, int state, const Colour& colour);
    bool meet_wall(Particle tip, float x, float y);
    void cut_grass(const Sight& sight, Instance& link, int state);
    bool watch_spin_spark(Sight& sight);
    bool watch_sparkle(Sight& sight);
    bool watch_charge_spark(Sight& sight);
    bool watch_sword_beam(Sight& sight);
    bool watch_beam_hit(Sight& sight);
    bool watch_wall_hit(Sight& sight);

    // --- Bombs and what breaks (effects_breaking.cpp) ----------------------------------------------------------------
    bool watch_bomb(Sight& sight);
    bool watch_explosion(Sight& sight);
    bool watch_large_explosion(Sight& sight);
    bool watch_small_explosion(Sight& sight);
    bool watch_pot(Sight& sight);
    bool watch_bush(Sight& sight);
    bool watch_broken_rock(Sight& sight);
    void explode(const Sight& sight, double y, float size);
    void open_walls();           // where a bomb has found a hidden door
    void crumble(const Door& door);

    // --- Fire (effects_fire.cpp) -------------------------------------------------------------------------------------
    bool watch_fire(Sight& sight);
    bool watch_lamp_flame(Sight& sight);
    bool watch_coal(Sight& sight);
    bool watch_mine_fire(Sight& sight);
    bool watch_fire_tower(Sight& sight);
    float progress(const Sight& sight) const;
    void burn(const Sight& sight, const Particle& foot, float size, const Colour& colour, float much);
    void show_flames(const Particle& foot, float size, const Colour& colour, float much, int own);
    void add_ember(const Particle& from, const Colour& colour, float up);
    void add_smoke(const Particle& from, float size, const Colour& colour, float strength);

    // --- Walls (effects_walls.cpp) -----------------------------------------------------------------------------------
    bool watch_wall_door(Sight& sight);
    void blow_in_rain(const Sight& sight);  // with a leaf that comes in behind the player
    void trickle(const Sight& sight, double x, double y, int count, float far);

    // --- The storm (effects_storm.cpp) -------------------------------------------------------------------------------
    bool watch_leaf(Sight& sight);
    void blow_leaves(const TiltedCamera& camera, float time);
    void tear_off_leaf(const TiltedCamera& camera, float time);
    void dry(const Instance* link, const std::vector<Stand>& stands, int facing);

    World& world_;
    Drawing& drawing_;
    const RoomModels& rooms_;
    struct Known {
        explicit Known(Names& names);
        Name paused, foot, height, index, palette, state, facing, wide, high;
    };
    const Known known_;
    std::vector<uint8_t> kinds_;  // of every object: its number in kKinds, or kNone
    static constexpr uint8_t kNone = 255;
    int link_ = -1, medallion_ = -1;
    int pot_sprite_ = -1, flowers_sprite_ = -1;
    static constexpr int kSwords = 6;
    int swords_[kSwords] = {};    // sprites

    Quality quality_ = Quality::kSmallest;
    int64_t steps_ = 0;           // of the game
    int passed_ = 0;              // since the last picture
    int place_ = -1;              // the room
    std::vector<Sight> sights_;
    Particles particles_;
    Particles leaves_;            // in the storm, which does not wait when the game does
    std::vector<Particle> shown_;
    Bands bands_;
    std::vector<ParticleDrawing::Piece> pieces_;
    std::vector<int> hidden_;     // doors that nobody has found, by their number
    int64_t blast_ = 0;           // the step of the last explosion,
    Particle::Depth blast_depth_;  // and where it was
    std::vector<Glow> glows_;
    std::vector<Lighting::Guest> lamps_;
    int next_lamp_ = 0;
    Marks marks_;
    Storm storm_;
    struct Wet {                  // the player, who has been in the storm
        float drips = 0;          // how wet he and
        float soles = 0;          // his boots are, from 1 to 0
        double x = 0, y = 0;      // of his last step,
        bool is_right = false;    // which was one with this foot
    } wet_;
};

}  // namespace beyond
