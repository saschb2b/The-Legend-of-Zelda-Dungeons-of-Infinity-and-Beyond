// Makes small events of light, matter and movement out of the game's effects (docs/VIEW.md).
//
// The game draws its explosions, sparks and splinters like everything else. While it does, this looks at each of them: when one
// appears, moves or has gone, particles fly, a lamp shines for a moment, or something stays on the floor for a while. The game's own
// picture is left out where this has a better one, but never what it tells. Nothing here changes the game.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "draw/drawing.h"
#include "script/names.h"
#include "view/bands.h"
#include "view/camera.h"
#include "view/gleam.h"
#include "view/ground_marks.h"
#include "view/happenings.h"
#include "view/heroes.h"
#include "view/kept_shards.h"
#include "view/life.h"
#include "view/lighting.h"
#include "view/particle_drawing.h"
#include "view/particles.h"
#include "view/pot_shards.h"
#include "view/quality.h"
#include "view/rooms.h"
#include "view/shot_lights.h"
#include "view/shown_before.h"
#include "view/stir.h"
#include "view/storm.h"
#include "view/switch_rings.h"
#include "view/things.h"
#include "view/tossing.h"

namespace beyond {

class World;

class Effects {
public:
    Effects(World& world, Drawing& drawing, const RoomModels& rooms, const Lighting& lighting, const Tossing* tossing = nullptr);

    // The quality decides how many particles there may be. `noise` is the picture that the shaders have.
    void open(Quality quality, const Pixels& noise);
    void clear();                // the next picture has nothing in common with this one

    // Before the game draws, after so many steps of it. `floor` and `room` say where the player is.
    void begin(int64_t steps, const TiltedCamera& camera);
    int passed() const { return passed_; }  // since the last picture, without those in which the game waits
    // One of its things, that is drawn now. False if this view has something better than its picture.
    bool see(Instance& instance, const Stand& stand);
    // The same for what has come to rest and is a part of the floor's picture now.
    bool see_at_rest(Instance& instance);
    // Whether this view has something better than a picture that is only a part of what a thing draws.
    bool hides(int sprite) const { return sprite >= 0 && sprite == ray_sprite_; }
    // When all are known: everything moves on, in the light of the last picture. `time` counts the steps.
    void end(const std::vector<Stand>& stands, const Heroes& heroes, int64_t time);
    void take_player(const Effects& other, int hero) { players_[static_cast<size_t>(hero)] = other.players_[static_cast<size_t>(hero)]; }  // as another one has seen him last

    const std::vector<Particle>& particles() const { return is_back_ ? back_.particles : particles_.all(); }
    const std::vector<Particle>& shown() const { return is_back_ ? back_.shown : shown_; }  // only in this picture
    const std::vector<ParticleDrawing::Piece>& pieces() const { return is_back_ ? back_.pieces : pieces_; }
    // What has happened in this picture, for those who go on with it.
    const std::vector<Happening>& happenings() const { return happened_; }
    const std::vector<BrokenPot>& broken() const { return broken_; }  // and what has broken into pieces of its own (broken_things.h).
    void sink(const std::vector<KeptShards::Sunk>& pieces);           // Some of those have fallen into water since the last picture.
    const std::vector<Lighting::Guest>& lamps() const { return lamps_; }
    double sand_wave(int room) const { return life_.sand_wave(room); }  // how far the sand on the ledges of that room has come (SandWave)
    const Storm& storm() const { return storm_; }
    const std::vector<Stir>& stirs() const { return stirs_; }  // what of this has moved the air on the ground since the last picture

    // --- Pictures between two steps (between.h, effects_between.cpp) ---------------------------------------------------
    void keep(bool on);  // From the next step on there may be some
    // All of this as it was so many steps before the last one, less than 1, or with 0 as it is now
    void look_back(float early);
    size_t memory() const;

private:
    // What is known of an effect of the game that is being watched, also when it is gone. So it has no way to the object: what somebody wants to know of
    // that in a later step has to be kept in `held`.
    struct Trace {
        int id = 0, object = -1;
        int age = 0;             // steps since it was first seen. 0 in its first picture
        bool seen = false;       // in this picture,
        bool wanted = true;      // and whether the game's own picture of it is, too
        bool rests = false;      // that picture is a part of the floor's
        bool wades = false;      // it is in water
        bool armed = false;      // and wears metal
        bool flies = false;      // an enemy over the floor,
        Rectangle drawn;         // and what its picture covers in the flat one
        double x = 0, y = 0;     // of its middle on the floor or on a wall
        double z = 0;
        double foot = 0;         // the row of the flat picture that is on the floor
        double row = 0;          // and of the room, where it stands
        double order = 0;        // the row by which it is drawn. What is held over a table is in front of that
        double aside = 0;        // the way from its place in the flat picture to that in the room
        Particle::Depth depth;
        uint8_t level = 0;       // in which its own picture is drawn, a ThingLevel. That of `depth` is the one of its floor
        double last_x = 0, last_y = 0;  // where it was in the picture before
        float picture = 0;       // the one of its sprite that is shown, and the one before
        float last_picture = 0;
        float held[4] = {};      // for whoever watches it
        Particle middle;         // what somebody remembers of it for the time when it is gone, and its colour. Black: nothing
        Colour colour{0, 0, 0};
    };
    // The same while it is looked at, with the instance. There are none at any other time, and nobody can keep one.
    struct Sight : Trace {
        Sight(const Trace& trace, Instance* thing) : Trace(trace), instance(thing) {}
        Sight(const Sight&) = delete;
        Sight& operator=(const Sight&) = delete;
        Instance* const instance;
    };
    using Watch = bool (Effects::*)(Sight& sight);
    using Leave = void (Effects::*)(const Trace& sight);
    struct Kind {
        const char* object;      // and all that descend from it, unless they have a kind of their own
        Watch watch;             // in every picture. False: the game's picture is not wanted. nullptr: never
        int number = 0;          // for kinds that are watched alike
        Leave leave = nullptr;   // when it has gone
    };
    static const Kind kKinds[];
    static const char* const kSecret[];
    int number_of(const Trace& sight) const { return kKinds[kinds_[static_cast<size_t>(sight.object)]].number; }

    struct Glow {                // a lamp for a moment
        Lamp lamp;
        int name = 0;
        int age = 0, life = 10;  // in steps
        float weight = 1;
        float opens = 0;         // so many steps until all of it is there
    };

    static constexpr float kBehind = -8;  // rows: whatever stands there is in front of it
    static constexpr float kLeastWeight = 0.02f;  // of a lamp that only has a place while no other wants it
    static constexpr float kTells = Particles::kTells;  // for what stands in place of the game's own picture

    // --- For all kinds -----------------------------------------------------------------------------------------------
    Trace& find_trace(const Instance& instance);
    void describe(const Instance& instance, const Stand& stand, Trace& sight) const;
    bool is_still() const;       // the game waits, and so does everything here
    bool is_quiet() const;       // and here nobody fights
    bool is_awake(const Sight& sight) const;  // of an enemy
    bool shows_something() const;
    bool is_christmas() const;   // on the 25th of December the game puts other things in place of the pots and the chests
    static float ground(const void* self, float x, float y, bool& low);
    static bool water(const void* self, float x, float y, Colour& ring);
    double read(const Sight& sight, Name name, double otherwise = 0) const;
    int many(float count) const;         // so many particles in this quality
    bool now(const Trace& sight, int every, int from = 0) const;  // whether a step in this picture is one of every so many
    float chance() { return particles_.chance(); }
    float between(float least, float most) { return particles_.between(least, most); }
    float around(float middle, float far) { return particles_.around(middle, far); }

    // One that starts at a point of the flat picture, so high over the floor there.
    Particle at(const Trace& sight, double x, double y, double up = 0) const;
    // Over such a point, where the picture shows a pixel so far up in something upright that stands there.
    Particle over(const Trace& sight, double x, double y, double pixels) const;
    // On something solid that one sees from the front, like a wall.
    Particle on_front(const Trace& sight, double x, double y) const { return at(sight, x, sight.foot, (sight.foot - y) * kSolidRise); }
    // At a point of its own upright picture.
    Particle on(const Trace& sight, double x, double y) const { return over(sight, x, sight.foot, sight.foot - y); }
    void add(Particle particle, float matters = 1);
    // Only in this picture, for what always goes with its thing. It does not move by itself.
    void show(Particle particle);

    // --- Pieces of effects (effects_pieces.cpp) ----------------------------------------------------------------------
    void add_sparks(const Particle& from, int count, float speed, const Colour& colour);
    void add_cold_sparks(const Particle& from, int count, float speed);  // of hard things on stone
    static Particle behind(const Particle& from, float size);
    void add_flash(const Particle& from, float size, int life, const Colour& colour, float strength = 1);
    void add_dust(const Particle& from, int count, float far, float size, const Colour& colour, float strength);
    void roll_dust(const Particle& from, float way, float far, float size, const Colour& colour, float strength);
    void add_glint(const Particle& from, float size, int life, const Colour& colour);
    void add_ring(const Particle& from, float size, int life, const Colour& colour, float strength);
    // Bits of something hard that jump about and lie there for a moment.
    void add_chips(const Particle& from, int count, float speed, float rise, float size, const Colour& colour, float matters = 1);
    enum class Leaf : uint8_t { kWhole, kTwig, kPetal };
    void add_leaf(const Particle& from, float size, const Colour& colour, Leaf what = Leaf::kWhole, float matters = 1);
    void add_cloud(const Particle& from, float size, int count, const Colour& light, const Colour& dark, float strength);
    void add_motes(const Particle& from, int count, float far, const Colour& colour);
    // Of something thin and hard that was so wide to each side: plates like those of a pot, and long splinters.
    // Their shadows are so dark.
    void add_shards(const Particle& middle, int count, float half, const Colour (&colours)[3], float shades = 0.42f);
    void add_splinters(const Particle& middle, int count, float half, const Colour& colour, float shades = 0.30f);
    Particle piece_of(const Particle& middle, float way, float half);
    void add_lamp(const Particle& from, float reach, const Colour& colour, int life, float up = 10);
    void cast_light(const Particle& from, const Colour& colour);  // over the whole room, for a moment
    void light_around(const Sight& sight, const Particle& from, float reach, const Colour& colour);  // for as long as it is said in every step
    void light_shot(const Sight& sight, const Particle& from, float reach, const Colour& colour, float dark = 1);  // the same for one that flies (shot_lights.h)
    double wall_behind(double x, double y, bool low, double most) const;  // how far the next one is to the north, or `most`
    void show_light(const Particle& at, float size, const Colour& colour, float strength);  // soft, around a point,
    void show_pool(const Particle& at, float size, const Colour& colour, float strength);   // and on the floor below it
    Band& find_band(const Trace& sight) { return bands_.find(sight.id, sight.depth); }  // its own
    void show_stroke(const Particle& from, const Particle& to, float wide, const Colour& colour, float strength);  // of a blade of light
    void add_mote(Particle mote, const Colour& colour);  // that goes where it wants to

    // --- What stays (effects_left.cpp) -------------------------------------------------------------------------------
    Happening& tell(Happening::Kind kind, const Particle& place, float size, float much = 1);  // to those who go on with it
    void blacken_floor();  // below everything that burns there
    // Of the particles after the one with this number, so many small ones stay on the floor. `add_chips` and the others make them.
    void let_stay(size_t first, int count, GroundMark::What what);
    // What a pot leaves apart from its pieces: a warm puff at its foot, and crumbs of what it is made of, raw and glazed, that stay. `across` and `down` say where the
    // blow went, up to 1 for a strong one.
    void leave_crumbs(const Particle& foot, float across, float down, const Colour& raw, const Colour& glazed);
    size_t next_number() const { return particles_.all().size(); }
    void pick_up();

    // --- Signs (effects_signs.cpp) -----------------------------------------------------------------------------------
    // What the game draws where magic works or something hits, in its form, size and colours. `later`: so many steps from now.
    static Particle sign_of(Particle::Shape shape, const Particle& from, float size, int life, const Colour& colour, int later = 0);
    void add_star(const Particle& from, float size, int life, const Colour& colour, float plump = 0, int later = 0, float matters = kTells);
    void add_cross(const Particle& from, float size, int life, int later = 0);  // slanted and red-hot: something met something hard
    void add_orb(const Particle& from, float size, int life, const Colour& colour, float clear = 0, int later = 0);
    void add_burst(const Particle& from, float size, int life, const Colour& colour, float flares = 0, int later = 0);
    void add_hoop(const Particle& from, float size, int life, const Colour& colour, int dots = 0, int later = 0);
    // Four of them fly from a place to the corners of the picture, so far.
    void add_bolts(const Particle& from, float begins, float far, float size, int life, const Colour& colour, int later = 0);
    void add_pool(const Particle& from, float size, int life, const Colour& colour, float strength);  // light on the floor below it
    void add_puff(const Particle& from, float size, int life, const Colour& colour, int later = 0, float breaks = 1);  // and how far it falls apart. Above 1 it already has
    void fan_out(const Particle& foot, const Particle& lump, int count, float size);
    void part_cloud(const Particle& from, float size, int later = 0);  // white and blue. Four puffs fly out of its middle to the corners

    // --- What lies on the floor (effects_dust.cpp) -------------------------------------------------------------------
    void stir_up(const Particle& from, int count, float far, float size, float strength);
    // The same from under the edge of something that sinks or stops there and is so large to each side.
    void blow_out(const Particle& middle, float wide, float deep, int count, float far, float size, float strength);
    bool is_wet(const Particle& place) const;  // what is stirred up there are drops
    Colour dust_of(const Particle& place) const;
    Colour crumbs_of(const Particle& place) const;
    Colour colour_of_walls(const Particle& place) const;  // in this area
    // A colour of the game's drawings as things of that matter have it there (tones.h), and as it leans to that where it hangs in the light.
    Colour as_there(const Particle& place, const Colour& drawn, Matter::Kind matter) const;
    Colour cloud_there(const Particle& place, const Colour& drawn, Matter::Kind matter) const;

    // --- Places ------------------------------------------------------------------------------------------------------
    struct Pixel {
        double x, y;
    };
    // A place of its picture, from -1 at its left or upper end to 1: in the flat picture, and in the room.
    Pixel pixel_of(const Instance& self, double across, double down) const;
    Particle part_of(const Sight& sight, float across, float down) const;
    Particle middle_of(const Sight& sight) const;
    // Behind a small thing that flies: a band as wide as this across its way.
    void draw_trail(const Sight& sight, const Particle& middle, float wide, float life, const Colour& colour, float strength);

    // --- The sword (effects_sword.cpp) -------------------------------------------------------------------------------
    bool watch_sword(Sight& sight);
    void swing(Sight& sight, Instance& link, int state, const Colour& colour);
    enum Wall { kNoWall, kStoneWall, kHollowWall, kOnlyLooksSo };  // what the blade points at (NovaWall in game/scripts/NovaKnock.gml)
    bool put_at_wall(Particle& tip, float x, float y) const;
    void strike_sparks(const Particle& tip);
    bool watch_knock(Sight& sight);
    void cut_grass(const Sight& sight, Instance& link, int state);
    bool watch_spin_spark(Sight& sight);
    bool watch_sparkle(Sight& sight);
    bool follow_gleam(Sight& spark);  // where something polished mirrors a lamp. False if it belongs to no such thing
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
    const Tossing::Last* seen_before(const Sight& sight, Breaks what) const;
    void break_up(const Sight& sight, const Particle& foot, Breaks what);
    PotBlow blow_on(const Vector& at, const Tossing::Last* last, const Vector& slants) const;
    void turn_blows();           // as the blade went that hit it
    void let_snow(const Particle& middle, const Particle& foot);
    void spill_seeds(const Particle& middle);
    void push(Particle& middle, double x, double y) const;
    bool watch_bush(Sight& sight);
    bool watch_broken_rock(Sight& sight);
    void burst_open(const Particle& middle);
    void explode(const Sight& sight, double y);
    void smoke_over(const Particle& middle, float size);
    void trickle_from_walls(const Particle& floor);
    void open_walls();           // where a bomb has found a hidden door
    void crumble(const Door& door);

    // --- Fire (effects_fire.cpp) -------------------------------------------------------------------------------------
    bool watch_fire(Sight& sight);
    bool watch_lamp_flame(Sight& sight);
    bool watch_coal(Sight& sight);
    bool watch_mine_fire(Sight& sight);
    float raise_column(const Sight& sight, const Particle& foot, const Colour& colour, const Colour& stars);
    bool watch_fire_tower(Sight& sight);
    float progress(const Sight& sight) const;
    void burn(const Sight& sight, const Particle& foot, float size, const Colour& colour, float much, const Burning::Moment& moment);
    void burn_under_kettle(const Sight& sight, const Particle& foot, float much, const Burning::Moment& moment);
    void throw_embers(const Sight& sight, const Particle& foot, float size, const Colour& colour, float much);
    void show_flames(const Particle& foot, float size, const Colour& colour, float much, int own);
    void add_ember(const Particle& from, const Colour& colour, float up);
    void add_smoke(const Particle& from, float size, const Colour& colour, float strength);

    // --- Enemies (effects_enemies.cpp) -------------------------------------------------------------------------------
    enum Fate { kAny, kIsFrozen = 15, kIsOnFire = 16 };  // EnemyState
    bool watch_enemy(Sight& sight);
    // Whatever the game draws over the picture of somebody who flies is as high over the floor as he is. `place` stays as it is if nobody does.
    void lift(const Sight& effect, double x, double y, Particle& place, Fate fate) const;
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
    void leave_arrow(const Trace& sight);
    bool watch_fire_bar(Sight& sight);
    bool watch_bubble(Sight& sight);
    bool watch_falling_bomb(Sight& sight);
    bool watch_statue(Sight& sight);
    static void reach(Band& band, const Particle& place);
    bool watch_ray_hit(Sight& sight);
    void add_flame_behind(const Sight& sight, const Particle& from, float size, const Colour& colour);
    void leave_muzzle(const Sight& sight, const Particle& from, const Colour& colour);

    // --- Dust (effects_steps.cpp) ------------------------------------------------------------------------------------
    bool watch_player(Sight& sight);
    bool watch_push_block(Sight& sight);
    bool watch_roller(Sight& sight);
    bool watch_cart(Sight& sight);
    bool watch_poof(Sight& sight);
    struct Wet {                  // somebody who has been in the storm
        float drips = 0;          // how wet he and
        float soles = 0;          // his boots are, from 1 to 0
        float dry = 0;            // so much less with every step
        double x = 0, y = 0;      // of his last step,
        bool is_right = false;    // which was one with this foot
    };
    struct Tread {                // where dust lies
        double x = 0, y = 0;      // of his last step,
        bool is_right = false;    // which was one with this foot
    };
    struct Player {               // a hero
        Trace sight;              // as he was seen last,
        int does = 0;             // his state,
        int facing = 0;           // and where he looks, as the game counts it
        Wet wet;
        Tread tread;
    };
    Player& player();             // the hero of this moment (world/party.h),
    Player& player_of(const Instance& tool);  // and the one whose this is
    void follow_player(Instance* link, Player& player);
    Particle foot_of(const Sight& sight) const;

    // --- What can be found (effects_items.cpp) -----------------------------------------------------------------------
    enum Treasure { kPlain, kRupee, kGem, kHeart, kGolden, kMagic, kCrystal, kStar, kFairy };
    bool watch_item(Sight& sight);
    void leave_item(const Trace& sight);
    bool watch_warp(Sight& sight);
    bool watch_kinstone(Sight& sight);
    bool watch_switch(Sight& sight);

    // --- What is polished (effects_gleams.cpp) -----------------------------------------------------------------------
    // The game lets some things flash all the time. Whoever watches such a thing says in each picture where its round is.
    struct Polished {
        Particle middle;          // of it, with the row by which it is drawn,
        double x = 0, y = 0;      // and the same place in the flat picture
        double reach = 0;         // so far around that begin its flashes
        float round = 0;          // pixels from its middle to its rim
        int every = 0;            // steps between two of them
        float inside = 1;         // the part of that way that a light goes at most. What is no ball has none at its rim
    };
    // What shines there of all lamps: the way in which a round thing of this size faces where one sees the strongest, or the one that is still next to `last`.
    struct Mirrored {
        Gleam::Way way;
        Colour colour;
        bool is_lamp = false;     // There is one near it.
    };
    Mirrored mirrored_in(const Particle& middle, float round, const Gleam::Way* last = nullptr) const;
    Particle on_round(const Particle& middle, float round, const Gleam::Way& way) const;  // the place that faces that way
    static Particle before(const Sight& sight, Particle place);                           // on the picture of the thing itself, which may be above its floor
    bool watch_great_fairy(Sight& sight);

    // --- Magic (effects_magic.cpp) -----------------------------------------------------------------------------------
    enum Rod { kStoneRod, kIceRod, kFireRod };  // those without a cane
    bool watch_rod_beam(Sight& sight);
    void leave_rod_beam(const Trace& sight);
    bool watch_rod_fire(Sight& sight);
    void fly_orbs(const Sight& sight, const Particle& middle, const Colour& colour, float size, float clear);
    void fly_fire(const Sight& sight, const Particle& middle);
    void fly_stones(const Sight& sight, const Particle& middle);
    bool watch_cane_beam(Sight& sight);
    bool watch_cane_hit(Sight& sight);
    const Colour& cane_of(const Sight& sight) const;
    bool watch_powder(Sight& sight);
    bool watch_boomerang(Sight& sight);
    bool watch_hookshot(Sight& sight);
    bool watch_rod_charger(Sight& sight);
    bool watch_orb(Sight& sight);
    void leave_orb(const Trace& sight);
    void follow_cape(const Player& player);
    void follow_medallion(const Player& player);

    // --- Ice (effects_ice.cpp) ---------------------------------------------------------------------------------------
    void fly_ice(const Sight& sight, const Particle& middle);
    bool watch_cold_fire(Sight& sight);
    bool watch_ice_tower(Sight& sight);
    bool watch_ice_shard(Sight& sight);
    void leave_ice_shard(const Trace& sight);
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

    // --- Water (effects_water.cpp) -----------------------------------------------------------------------------------
    bool watch_water_splash(Sight& sight);
    bool watch_zora(Sight& sight);
    bool watch_zora_splash(Sight& sight);
    bool watch_great_splash(Sight& sight);
    bool watch_water_source(Sight& sight);
    bool watch_water_ball(Sight& sight);
    bool watch_water_burst(Sight& sight);
    void wade(Sight& sight);
    void follow_waterfalls();
    void boil(const Particle& foot, float often);
    bool is_water(double x, double y) const;
    Colour water_of(const Particle& place) const;
    Colour foam_of(const Particle& place) const;
    float shown_there(const Particle& place) const;  // how much of a light that shines by itself: less in a dark room
    void add_drops(const Particle& from, int count, float far, float high, const Colour& colour);
    float open_water(const Particle& place, float most) const;
    void add_wave(const Particle& from, float size, int life, const Colour& colour, float strength, int later);
    void add_foam(const Particle& from, int count, float far, float size, float strength);
    void splash(const Particle& place, float size);
    void show_crown(const Particle& middle, float size, float part, const Colour& colour);
    void show_fans(const Particle& middle, float part);
    Particle middle_of_water(const Sight& sight) const;
    void show_blue(const Particle& middle, float size);
    void show_whirl(const Particle& middle, float half, float turn, const Colour& colour, bool dense);
    static Particle ball_of_water(const Particle& from, float size);

    // --- The great enemies (effects_bosses.cpp) ----------------------------------------------------------------------
    bool watch_great_statue(Sight& sight);
    bool watch_broken_statue(Sight& sight);
    bool watch_heaving_sand(Sight& sight);
    void show_heap(const Particle& middle, float half, float wild, float time, const Colour& colour);
    bool watch_sand_fountain(Sight& sight);
    bool watch_rolling_rock(Sight& sight);
    void leave_rolling_rock(const Trace& sight);
    bool watch_tower_worm(Sight& sight);
    const Colour& magic_of_boss() const;
    bool watch_energy_ball(Sight& sight);
    bool watch_gravity_ball(Sight& sight);
    bool watch_dark_ball(Sight& sight);
    bool watch_last_crystals(Sight& sight);

    // --- Walls (effects_walls.cpp) -----------------------------------------------------------------------------------
    bool watch_wall_door(Sight& sight);
    bool watch_curtain(Sight& sight);
    bool watch_key_block(Sight& sight);
    void leave_key_block(const Trace& sight);
    bool watch_floor_switch(Sight& sight);
    bool watch_low_walls(Sight& sight);
    void blow_in_rain(const Sight& sight);  // with a leaf that comes in behind the player
    void trickle(const Particle& from, int count, float far, const Colour& colour, float lasts = 1, float matters = 0.5f);
    // Air that comes through one (effects_draught.cpp)
    bool watch_draught(Sight& sight);

    // --- The storm (effects_storm.cpp) -------------------------------------------------------------------------------
    bool watch_leaf(Sight& sight);
    void blow_leaves(float time);
    void tear_off_leaf(float time);
    void dry(Player& player, const std::vector<Stand>& stands, int hero);
    void tread(Player& player, const std::vector<Stand>& stands, int hero);

    // What goes on by itself in the room (life.h).
    void live(const std::vector<Stand>& stands, const Heroes& heroes, float time);

    World& world_;
    Drawing& drawing_;
    const RoomModels& rooms_;
    const Lighting& lighting_;  // of the last picture
    const Tossing* tossing_;    // and what flew in that. There is none before the title
    struct Known {
        explicit Known(Names& names);
        Name paused, foot, height, index, palette, state, facing, wide, high, size, type, weapon, hit_across, hit_down, shooting, ray_x, ray_y, visible, spawning, spawn_type, burns,
            in_water, energy_palette, crystal_x, crystal_y, crystal_z, crystal_visible, crystals_begin, meets_across, meets_down, revealed, unlocked, beam_colour,
            beam_x, beam_y, beam_turn, beam_way, started, christmas, blade_meets, hollow, struck, opened, comes, there, air, way_across, way_down, puff, puff_much,
            leaf, leaf_aside, up, half_x, half_y;
    };
    const Known known_;
    const SwitchRing low_walls_;
    TiltedCamera camera_;         // of this picture
    std::vector<uint8_t> kinds_;  // of every object: its number in kKinds, or kNone
    std::vector<bool> secret_;    // and whether the dark hides it (kSecret),
    std::vector<bool> foes_;      // or whether it is an enemy
    bool is_chased_ = false;      // Somebody is after the player in this picture, and one sees him.
    static constexpr uint8_t kNone = 255;
    int link_ = -1, ray_hit_ = -1, medallion_ = -1, cape_ = -1, waterfall_ = -1, pond_ = -1, magician_ = -1, campfire_ = -1, kinstone_ = -1, bowl_ = -1, message_ = -1;
    Props::Hot kettle_;           // what steams over his own fire in this picture
    std::array<Player, Heroes::kMost> players_;
    std::vector<Rectangle> ponds_;  // water that is no part of a room
    int flowers_sprite_ = -1, ray_sprite_ = -1, no_sprite_ = -1, shock_sprite_ = -1, splash_sprite_ = -1, campfire_sprite_ = -1;
    int wakings_[2] = {};         // of the water before Zora comes
    std::vector<Polished> polished_, was_polished_;  // in this picture so far, and in the one before
    static constexpr int kShows = 5;
    int shows_[kShows] = {};      // while one of these is there, the game stops to show something
    static constexpr int kSwords = 6;
    int swords_[kSwords] = {};    // sprites

    Quality quality_ = Quality::kSmallest;
    int64_t steps_ = 0;           // of the game
    int passed_ = 0;              // since the last picture, or none if the game waits
    int elapsed_ = 0;             // the same if it does not matter whether it waits
    int flown_ = 0;               // for what is loose in the air: it goes on while somebody talks
    bool is_still_ = false;
    float shown_part_ = 1;        // how much of what shines by itself may be seen now
    int place_ = -1;              // the room
    std::vector<Trace> sights_;
    Particles particles_;
    Particles leaves_;            // in the storm, which does not wait when the game does
    std::vector<Particle> shown_;
    Bands bands_;
    std::vector<Bolt> bolts_;
    int storm_of_fire_ = 0;       // how long a medallion has been at work
    std::vector<ParticleDrawing::Piece> pieces_;
    size_t first_band_ = 0, after_bands_ = 0;  // of these
    bool keeps_ = false, is_back_ = false;     // for pictures between two steps
    ShownBefore before_;
    struct {
        std::vector<Particle> particles, shown;
        std::vector<ParticleDrawing::Piece> pieces;
    } back_;                      // in such a picture
    std::vector<int> hidden_;     // doors that nobody has found, by their number
    Particle thrown_;             // where the hookshot or the boomerang was seen last,
    int64_t thrown_at_ = -1;      // and in which step
    int64_t blast_ = 0;           // the step of the last explosion,
    Particle::Depth blast_depth_;  // and where it was
    Vector blast_at_;
    std::vector<BrokenPot> broken_;  // in this step
    std::vector<Happening> happened_;
    struct Later {                // what happens so many steps from now
        Happening one;
        int left = 0;
    };
    std::vector<Later> later_;
    std::vector<Glow> glows_, steady_;    // the second are said anew in every step
    ShotLights shots_;
    std::vector<Lighting::Guest> lamps_;
    int next_lamp_ = 0;
    std::vector<Stir> stirs_;
    Storm storm_;
    Life life_;
};

}  // namespace beyond
