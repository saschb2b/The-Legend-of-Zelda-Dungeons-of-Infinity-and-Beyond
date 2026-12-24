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
    Effects(World& world, Drawing& drawing, const RoomModels& rooms, const Lighting& lighting);

    // The quality decides how many particles there may be. `noise` is the picture that the shaders have.
    void open(Quality quality, const Pixels& noise);
    void clear();                // the next picture has nothing in common with this one

    // Before the game draws, after so many steps of it. `floor` and `room` say where the player is.
    void begin(int64_t steps);
    // One of its things, that is drawn now. False if this view has something better than its picture.
    bool see(Instance& instance, const Stand& stand);
    // The same for what has come to rest and is a part of the floor's picture now.
    bool see_at_rest(Instance& instance);
    // Whether this view has something better than a picture that is only a part of what a thing draws.
    bool hides(int sprite) const { return sprite >= 0 && sprite == ray_sprite_; }
    // When all are known: everything moves on, in the light of the last picture. `time` counts the pictures.
    void end(const std::vector<Stand>& stands, const Lighting& lighting, const TiltedCamera& camera, int64_t time);

    const std::vector<Particle>& particles() const { return particles_.all(); }
    const std::vector<Particle>& shown() const { return shown_; }  // only in this picture
    const std::vector<ParticleDrawing::Piece>& pieces() const { return pieces_; }
    const std::vector<Lighting::Guest>& lamps() const { return lamps_; }
    const Storm& storm() const { return storm_; }

private:
    // An effect of the game that is being watched.
    struct Sight {
        int id = 0, object = -1;
        int age = 0;             // steps since it was first seen. 0 in its first picture
        bool seen = false;       // in this picture,
        bool wanted = true;      // and whether the game's own picture of it is, too
        bool rests = false;      // that picture is a part of the floor's
        Instance* instance = nullptr;    // only while it is looked at
        double x = 0, y = 0;     // of its middle on the floor or on a wall
        double z = 0;
        double foot = 0;         // the row of the flat picture that is on the floor
        double row = 0;          // and of the room, where it stands
        double aside = 0;        // the way from its place in the flat picture to that in the room
        Particle::Depth depth;
        double last_x = 0, last_y = 0;  // where it was in the picture before
        float picture = 0;       // the one of its sprite that is shown, and the one before
        float last_picture = 0;
        float held[4] = {};      // for whoever watches it
    };
    using Watch = bool (Effects::*)(Sight& sight);
    using Leave = void (Effects::*)(Sight& sight);
    struct Kind {
        const char* object;      // and all that descend from it, unless they have a kind of their own
        Watch watch;             // in every picture. False: the game's picture is not wanted. nullptr: never
        int number = 0;          // for kinds that are watched alike
        Leave leave = nullptr;   // when it has gone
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
    bool shows_something() const;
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
    void add(Particle particle, float matters = 1);
    // Only in this picture, for what always goes with its thing. It does not move by itself.
    void show(Particle particle);

    // --- Pieces of effects (effects_pieces.cpp) ----------------------------------------------------------------------
    void add_sparks(const Particle& from, int count, float speed, const Colour& colour);
    void add_flash(const Particle& from, float size, int life, const Colour& colour, float strength = 1);
    void add_dust(const Particle& from, int count, float far, float size, const Colour& colour, float strength);
    void add_glint(const Particle& from, float size, int life, const Colour& colour);
    void add_ring(const Particle& from, float size, int life, const Colour& colour, float strength);
    // On the floor below it, in rays: what fire and ice leave there.
    void add_stain(const Particle& from, float size, int life, const Colour& colour, float strength, float matters = 1);
    void add_soot(const Particle& from, float size, int life) { add_stain(from, size, life, {0.075f, 0.055f, 0.06f}, 0.62f); }
    // Bits of something hard that jump about and lie there for a moment.
    void add_chips(const Particle& from, int count, float speed, float rise, float size, const Colour& colour);
    void add_leaf(const Particle& from, float size, const Colour& colour, bool is_twig = false);
    void add_cloud(const Particle& from, float size, int count, const Colour& light, const Colour& dark, float strength);
    void add_motes(const Particle& from, int count, float far, const Colour& colour);
    // Of something thin and hard that was so wide to each side: plates like those of a pot, and long splinters.
    // Their shadows are so dark.
    void add_shards(const Particle& middle, int count, float half, const Colour (&colours)[3], float shades = 0.42f);
    void add_splinters(const Particle& middle, int count, float half, const Colour& colour, float shades = 0.30f);
    Particle piece_of(const Particle& middle, float way, float half);
    void add_lamp(const Particle& from, float reach, const Colour& colour, int life, float up = 10);
    double wall_behind(double x, double y, bool low, double most) const;  // how far the next one is to the north, or `most`
    void show_light(const Particle& at, float size, const Colour& colour, float strength);  // soft, around a point,
    void show_pool(const Particle& at, float size, const Colour& colour, float strength);   // and on the floor below it
    Band& find_band(const Sight& sight) { return bands_.find(sight.id, sight.depth); }  // its own
    void show_stroke(const Particle& from, const Particle& to, float wide, const Colour& colour, float strength);  // of a blade of light
    void add_mote(Particle mote, const Colour& colour);  // that goes where it wants to
    Colour dust_of(const Particle& place) const;
    Particle middle_of(const Sight& sight) const;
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

    // --- Enemies (effects_enemies.cpp) -------------------------------------------------------------------------------
    bool watch_enemy(Sight& sight);
    bool strike(const Sight& sight);
    void show_blow(const Sight& sight, float& age);
    bool watch_defeat(Sight& sight);
    bool watch_digger(Sight& sight);
    bool watch_slime(Sight& sight);
    bool watch_magician(Sight& sight);

    // --- What flies and hurts (effects_shots.cpp) --------------------------------------------------------------------
    bool watch_fire_ball(Sight& sight);
    bool watch_fire_dart(Sight& sight);
    bool watch_red_ball(Sight& sight);
    bool watch_half_moon(Sight& sight);
    bool watch_arrow(Sight& sight);
    bool watch_fire_bar(Sight& sight);
    bool watch_bubble(Sight& sight);
    bool watch_falling_bomb(Sight& sight);
    bool watch_statue(Sight& sight);
    bool watch_ray_hit(Sight& sight);
    void add_flame_behind(const Sight& sight, const Particle& from, float size, const Colour& colour);

    // --- Dust (effects_steps.cpp) ------------------------------------------------------------------------------------
    bool watch_player(Sight& sight);
    bool watch_push_block(Sight& sight);
    bool watch_roller(Sight& sight);
    bool watch_cart(Sight& sight);
    bool watch_poof(Sight& sight);
    void follow_player(Instance* link);
    Particle foot_of(const Sight& sight) const;

    // --- What can be found (effects_items.cpp) -----------------------------------------------------------------------
    enum Treasure { kPlain, kRupee, kGem, kHeart, kGolden, kMagic, kCrystal, kStar, kFairy };
    bool watch_item(Sight& sight);
    void leave_item(Sight& sight);
    bool watch_warp(Sight& sight);
    bool watch_switch(Sight& sight);
    bool watch_great_fairy(Sight& sight);
    void remember(Sight& sight, const Particle& middle, const Colour& colour) const;
    Particle part_of(const Sight& sight, float across, float down) const;

    // --- Magic (effects_magic.cpp) -----------------------------------------------------------------------------------
    enum Rod { kStoneRod, kIceRod, kFireRod };  // those without a cane
    bool watch_rod_beam(Sight& sight);
    void leave_rod_beam(Sight& sight);
    bool watch_rod_fire(Sight& sight);
    void fly_fire(const Sight& sight, const Particle& middle);
    void fly_stones(const Sight& sight, const Particle& middle);
    bool watch_cane_beam(Sight& sight);
    bool watch_cane_hit(Sight& sight);
    const Colour& cane_of(const Sight& sight) const;
    bool watch_powder(Sight& sight);
    bool watch_boomerang(Sight& sight);
    bool watch_hookshot(Sight& sight);
    bool watch_rod_charger(Sight& sight);
    void follow_cape(const Instance& link);
    void follow_medallion(const TiltedCamera& camera);

    // --- Ice (effects_ice.cpp) ---------------------------------------------------------------------------------------
    void fly_ice(const Sight& sight, const Particle& middle);
    bool watch_cold_fire(Sight& sight);
    bool watch_ice_tower(Sight& sight);
    bool watch_ice_shard(Sight& sight);
    void leave_ice_shard(Sight& sight);
    void show_ice(const Particle& foot, float size, float grown, int own);
    void burst_ice(const Particle& middle, float half);
    void add_mist(const Particle& from, float size, float strength);
    void add_frost(Particle grain);
    void chill(const Sight& sight, bool begins);

    // --- Electricity (effects_shock.cpp) -----------------------------------------------------------------------------
    struct Bolt {                // a crooked line of light
        struct Point {
            float x, y, high;    // as high as in an upright picture
        };
        std::vector<Point> points;
        Particle::Depth depth;
        Colour colour;
        float wide = 1;
        int age = 0, life = 6;
    };
    void add_bolt(const Particle& from, const Particle& to, float wide, int life, const Colour& colour, int branches);
    void move_bolts();
    void crackle(const Particle& middle, float wide, float high, const Colour& colour);
    bool watch_shocker(Sight& sight);
    void shock_player(const Sight& sight);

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
    const Lighting& lighting_;  // of the last picture
    struct Known {
        explicit Known(Names& names);
        Name paused, foot, height, index, palette, state, facing, wide, high, size, type, weapon, hit_across, hit_down, shooting, ray_x, ray_y, visible, spawning, spawn_type, burns;
    };
    const Known known_;
    std::vector<uint8_t> kinds_;  // of every object: its number in kKinds, or kNone
    static constexpr uint8_t kNone = 255;
    int link_ = -1, medallion_ = -1, queen_ = -1, cape_ = -1, campfire_ = -1;
    Sight player_;                // as he was seen last,
    int player_does_ = 0;         // and his state
    int flowers_sprite_ = -1, ray_sprite_ = -1, no_sprite_ = -1, shock_sprite_ = -1, campfire_sprite_ = -1;
    static constexpr int kSwords = 6;
    int swords_[kSwords] = {};    // sprites

    Quality quality_ = Quality::kSmallest;
    int64_t steps_ = 0;           // of the game
    int passed_ = 0;              // since the last picture, or none if the game waits
    int elapsed_ = 0;             // the same if it does not matter whether it waits
    bool is_still_ = false;
    int place_ = -1;              // the room
    std::vector<Sight> sights_;
    Particles particles_;
    Particles leaves_;            // in the storm, which does not wait when the game does
    std::vector<Particle> shown_;
    Bands bands_;
    std::vector<Bolt> bolts_;
    int storm_of_fire_ = 0;       // how long a medallion has been at work
    std::vector<ParticleDrawing::Piece> pieces_;
    std::vector<int> hidden_;     // doors that nobody has found, by their number
    int64_t blast_ = 0;           // the step of the last explosion,
    Particle::Depth blast_depth_;  // and where it was
    std::vector<Glow> glows_;
    std::vector<Lighting::Guest> lamps_;
    int next_lamp_ = 0;
    Storm storm_;
    struct Wet {                  // the player, who has been in the storm
        float drips = 0;          // how wet he and
        float soles = 0;          // his boots are, from 1 to 0
        double x = 0, y = 0;      // of his last step,
        bool is_right = false;    // which was one with this foot
    } wet_;
};

}  // namespace beyond
