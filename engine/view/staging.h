// Stages the turning points of the game: who dies, goes down a stair, opens a chest or meets a boss gets a light of his own, and the
// room around him steps back.
//
// It only looks at what the game does anyway, before every picture, and takes no time from it. Two moments are too short for that, and there the view
// lingers (linger.h). Each kind of moment is one of the functions below. It has a few numbers that go softly to and fro, and adds its part to the stage.
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "view/behind_doors.h"
#include "view/chest.h"
#include "view/door_motion.h"
#include "view/happenings.h"
#include "view/lamps.h"
#include "view/linger.h"
#include "view/rooms.h"
#include "view/stage.h"
#include "view/vector.h"

namespace beyond {

struct Instance;
class Value;
class World;

class Staging {
public:
    Staging(World& world, const RoomModels& rooms, const Lighting& lighting);

    // Before a picture. After a jump of the camera nothing goes on that belongs to the place before. On a slow device several steps of the game
    // lie between two pictures: what is counted here goes on for each of them, or its light would come too late for what it belongs to.
    // The lamps are those of the last picture, and so are the places of the flames on its walls.
    void update(bool jumped, const Lamps& lamps, const std::vector<Vector>& flames = {});
    void clear();
    Instance* dance() const { return find(kDanceGame); }
    const Stage& stage() const { return stage_; }
    const std::vector<Happening>& slams() const { return slams_; }  // of doors that have hit the floor since the picture before
    // The view's clock: the steps of the game, and as many sixtieths of a second as it has waited.
    int64_t now() const;
    Linger linger;
    float to_roof() const { return roof_; }
    bool shows_around = false;  // the window shows more of the place than the game's picture does (HdView::goes_on)
    bool lets_haze = false;     // Haze that only makes a room finer is worth it (let_haze_out)
    std::vector<Shine> asked_for;  // lights of the scripts, until they say something else
    static constexpr Vector kLean{0, -0.829, 0.559};
    Vector lean = kLean;        // so far from its foot the eye sees every row of a drawing (TiltedCamera::lean)

    // Whom it knows: the hero, what plays his death and his return, the night in front of the castle, the frog there, a message, the place
    // where the castle's wall can be blown open, chests, whatever he can pick up, what keeps him in a room, what else a switch can show, a
    // curse, a fairy over her water, the first boss with all that belongs to it, what bosses leave behind, a tent, its fire and
    // the page that comes when he has saved there, the queen of the fairies, what changes the whole picture, the other bosses, what opens the
    // last gate and ends the game, a gem that is thrown into a pond with who lives in there, all who talk to him, machines with a game,
    // what follows him through the rooms, what comes through a wall beside which he stands, a small fairy, and a game at the pool table.
    enum Actor {
        kLink, kDeath, kRevival, kIntro, kFrog, kMessage, kWallDoor, kChest, kLargeChest, kItem, kTrap, kCrystal, kWarp, kCurse, kFairy,
        kKnights, kKnight, kBreaking, kRemains, kHeartPiece, kBlueCrystal, kTent, kTentFire, kSavedPage, kQueen, kScreen, kWorms, kWorm, kHeap, kHighHeap,
        kSplash, kBigWorm, kWizard, kEnd, kCrystals, kGate, kGem, kWaterSplash, kZora, kZelda, kKing, kOldLady, kPrisoner, kDeadMan, kStranger,
        kHungryMan, kVillager, kPitfall, kZerberk, kTurtles, kPoker, kSlots, kCamera, kDraught, kSmallFairy, kPoolGame, kIceGame, kDanceGame, kActors
    };

private:
    void go_on(bool jumped);            // by one step
    void look_around();
    template <typename Moment>
    void of_one(Moment&& moment);
    void let_glow();
    void let_smoke(const Lamps& lamps, const std::vector<Vector>& flames);

    // --- What the game says ------------------------------------------------------------------------------------------
    Instance* find(Actor actor) const;  // the first one, or nullptr
    static double read(Instance* of, std::string_view name, double otherwise = 0);
    double global(std::string_view name, double otherwise = 0) const;
    int state() const;                  // what the hero does, by the game's numbers. -1 without him
    Place place_of(Instance& thing) const;
    int floor() const;                  // the game's number of it
    bool saves() const;                 // whether this is a room between two floors
    bool moves_smoothly() const;  // or he has switched that off
    Hour hour() const;                  // what time it is in the village, and noon everywhere else. On its last evening of the year all stays as it was made for that
    // The edges of the picture, in the colours of this area and a little of that light. It can be another time of the day there.
    void dissolve(float much, const Colour& shine, const Colour& light = {1, 1, 1});
    // Light that goes up behind somebody. Before him it would take his colours away. If he is not there it is before everything.
    void shine_behind(const Instance* who, Glow glow);

    // --- The ways: staging.cpp ---------------------------------------------------------------------------------------
    void go_down();
    void close_circle();
    void add_shines();
    // --- The first minutes: staging_beginning.cpp --------------------------------------------------------------------
    bool is_flash() const;              // a lightning, for as long as the game's
    void begin_adventure();
    void show_castle();
    void meet_frog();
    void talk();
    void open_wall();
    void arrive();
    // --- Doors: staging_doors.cpp ------------------------------------------------------------------------------------
    struct Way {
        enum Goes : uint8_t { kRests, kFalls, kOpens, kIsFound };
        int door;                       // the game's number
        Door::Status status;
        DoorMotion motion;              // of its leaf, as it is drawn
        Goes goes;                      // what it did last,
        int age;                        // and for how many pictures
        Ease shines = {};               // the light that falls in through it,
        Ease tells = {};                // and what it tells of the room behind it
        bool seen = true;               // in this picture
    };
    void watch_doors();
    void turn(Way& way, const Door& door);
    void hold_breath();
    void shine_through(const Door& door, const WallFrame& frame, const Colour& light, float far, bool burns = true);
    void tell_of_next(const Door& door, const WallFrame& frame, const BehindDoors::Light& behind, float part);
    void let_in(const Place& room, const Colour& light, float far);
    void add_dust(const WallFrame& frame, int count, float much, float wide = 1);
    void add_crumbs(const WallFrame& frame, int count);
    void unlock(const WallFrame& frame);
    void break_lock(const WallFrame& frame);
    void watch_hidden();
    void settle();
    void show_hidden();
    // --- What comes through the walls: staging_draught.cpp -----------------------------------------------------------
    void feel_draught();
    void shine_under(const Door& door, const WallFrame& frame, Instance& gap);
    int crumbs_ = 0;                    // that somebody who sleeps has shaken out of the wall
    // --- What he finds: staging_finds.cpp ----------------------------------------------------------------------------
    void find_something();
    static Colour light_of_find(int kind, int number);
    Instance* look_for_find(bool opens, bool holds) const;
    void look_for_chest();
    void take_up(Instance& item);
    void give();
    void show_chest(bool is_full);
    void let_cold_out();
    void let_haze_out();
    void show_find(bool is_there, bool waits);
    void add_glint(float aside, float size);
    // --- What becomes of the hero: staging_states.cpp ----------------------------------------------------------------
    void die();
    void heal();
    void float_over_pool();
    void curse();
    void add_wisp(const Place& from, float over, float goes);
    void sink_in();
    void set_free();
    void shine();
    void fall();

    // --- Bosses: staging_bosses.cpp ----------------------------------------------------------------------------------
    enum Phase : uint8_t { kNoBoss, kWaits, kWakes, kFights, kRages, kBreaks, kIsOver };
    enum BossKind : uint8_t { kStoneKnights, kSandWorms, kBigWormAlone, kLastWizard, kBossKinds };
    struct Tones {
        Colour waits, first;            // of the room while nothing happens yet, and of the only light in it
        Colour fights, eyes;            // of the room in the fight, and of what looks at him
        Colour rages, fury;             // of the room when it is furious, and of the light that comes from it
        Colour over;                    // of the room afterwards
        Colour stone, dust;             // what comes down from the vault
    };
    static const Tones kTones[];
    struct Burst {
        int instance;                   // the game's number
        Place at;
        int age;
        float much;
    };
    Phase look_at_boss();
    void fight();
    void shine_down();
    void add_mote(float x, float y, float z, const Colour& colour);
    void add_debris(const Place& around, float wide, float deep);
    void stomp(const Place& at, float much);
    void burst(int instance, const Place& at, float much);
    void show_bursts();
    void show_reward();
    // --- Each of them: staging_fights.cpp ----------------------------------------------------------------------------
    Phase look_at_knights(Instance& knights);
    Phase look_at_worms(Instance& worms);
    Phase look_at_big_worm(Instance& worm);
    Phase look_at_wizard(Instance& wizard);
    void face_knights();
    void face_worms();
    void face_big_worm();
    void face_wizard();
    void add_eye(const Instance& of, float x, float y, float wide, const Colour& colour);
    void pour_sand(const Place& at);
    void throw_sand(const Place& at, int count, float wide, float high);
    void add_dust_of(const Place& at, float much);
    void draw_in(const Place& to, float over, float far);
    void add_rings(const Place& at, bool runs_in, const Colour& colour);

    // --- The end of the adventure: staging_ending.cpp ----------------------------------------------------------------
    void open_gate();
    void strike_gate(const Place& at);
    void find_peace();

    // --- Where he rests and wishes: staging_places.cpp ---------------------------------------------------------------
    void rest();
    void wish();
    void play();
    void vanish();
    void shock(float part);
    // --- A game of pool: staging_table.cpp ---------------------------------------------------------------------------
    void play_pool();
    void play_ice();
    void play_dance();
    bool has_place(Instance& game) const;
    bool is_at_table(Instance& game) const;
    float leans_at_table(Instance& game) const;

    // --- Out into the open, and by the pond: staging_village.cpp -----------------------------------------------------
    bool leads_out(const Door& door) const;
    void step_out();
    void dazzle(float part, float hides);
    void darken(float part, float hides);
    void light_edges();
    void greet();
    void bargain();
    void splash(const Place& at, int count, float much, const Colour& colour);
    void add_ripple(const Place& at, int age, const Colour& colour, float strong);

    // --- Who talks to him: staging_people.cpp ------------------------------------------------------------------------
    void listen();
    void haunt();
    void mourn();

    static float ground(const void* self, float x, float y, bool& low);

    World& world_;
    const RoomModels& rooms_;
    const Lighting& lighting_;
    int objects_[kActors] = {};
    Stage stage_;
    std::vector<float> burnt_;          // how far its fires burnt in the last steps (Stage::burnt)
    Place hero_;                        // where he stands
    int busy_ = 0;                      // which of two heroes in the picture is busy with something that is shown (world/party.h),
    bool shares_ = false;               // and whether the other one plays on meanwhile
    int64_t time_ = 0;                  // counts the steps
    int64_t last_ = -1;                 // now(), at the last picture. None after a break

    bool last_stair_ = false, seen_roof_ = false;
    int64_t roof_start_ = 0, roof_step_ = 0;
    float roof_ = -1;
    Ease arrives_;                      // he comes down the stairs
    float walked_ = 0;                  // how far he has walked between two floors
    Ease opens_{1};                     // the night, after the beginning of an adventure
    Ease strikes_;                      // a lightning, and what is left of its light
    Ease near_frog_, talks_;
    Place speaker_;
    Ease shines_;                       // the light from inside the castle
    Place hole_;                        // the foot of the opening in its wall, seen from where he comes from
    bool is_open_ = false;
    float in_wall_ = 0;                 // how deep the hero is in there, in pixels
    Ease storm_;                        // the cold light that comes into the castle with him
    bool from_storm_ = false;
    float leads_ = -1;                  // which way that hole leads in: to the north
    struct {
        int instance = 0, kind = -1;    // the game's numbers of the thing and of its class. 0: there is none
        int chest = 0;                  // out of which it comes, if it does
        int age = 0;                    // in steps
        float much = 1;                 // how much it matters, from 0 to 1
        Colour colour;                  // of its light
        Place at;                       // on the floor below it,
        float over = 0;                 // and so many rows of the flat picture higher
        Ease there, shines;             // the light on him, and the rays
    } find_;
    struct {
        int instance = 0;
        Place at;                       // the middle of its opening,
        float wide = 7;                 // half as wide as that is
        int kind = 0, opened = 0;       // which one of kChestTable, and so many steps ago the game has opened it
        float front = 0;                // the row of the floor on which that stands,
        bool stands = false, low = false;  // if it does, and is not in his hands, and whether it is the lower floor
        Ease shines;
    } chest_;
    int chests_[kChestKinds] = {};      // the pictures of those kinds
    bool opens_chest_ = false;
    Ease near_;
    static constexpr int kThreads = 3;
    std::vector<Way> ways_;             // those of the rooms that are awake,
    BehindDoors behind_;                // and what is behind them
    int landed_ = 1000;                 // pictures since a door hit the floor
    std::vector<Happening> slams_;      // of those that have done so for this picture
    Ease held_, relief_;                // the room holds its breath, and breathes out
    std::vector<int> hidden_[2];        // things that cannot be seen, in the last picture and in this one
    struct {
        int instance = 0, age = 0;      // what has just appeared, and for how many pictures it is there
        float wide = 8;
        Place at;
    } shown_;
    Particles sparks_{240};             // that belong to these moments
    Ease hurt_;
    Spotlight dying_;
    Ease goes_dark_;                    // the fires around him go out, the furthest first
    Ease lives_;                        // the light in which he comes back
    Ease heals_, warms_;                // a fairy talks to him, and her light is in him
    Place healer_;                      // the water below her
    Ease cursed_;
    bool was_cursed_ = false;
    struct {
        Place at;                       // who laughs at him, over a place of the floor
        float over = 0;
        bool is_in_him = false;         // and then he is gone
    } laughs_;
    struct {
        BossKind kind = kStoneKnights;
        Phase phase = kNoBoss;
        int age = 0;                    // of that, in steps
        Place at, first;                // the middle of all of it, and where that was before the fight
        float high = 0;                 // how high it has jumped, or which way it looks
        Ease waits, awake, rages, over;
        std::vector<Place> lit;         // where light falls through holes in the vault,
        int floor = -1;                 // on which floor that is,
        float falls = 0;                // and how much of it does
        Place threads[kThreads];        // where sand trickles from the vault
        bool is_away = false;           // the wizard, between two places
        Ease gathers, shows;            // and what he does with the light
    } boss_;
    std::vector<int> holes_;            // that the worms have made, by the game's numbers
    std::vector<Burst> bursts_;
    Ease dusk_, night_, camp_;          // he is asked whether he wants to rest, and does it. His fire burns on
    Ease asleep_;                       // the game is saved, and the night goes on
    Ease gate_;                         // the crystals stand before the last gate
    Place gate_at_;
    int gate_hits_ = 0;                 // how many have struck it
    int struck_ = 1000;                 // and how many pictures ago the last one did
    Ease peace_;                        // the wizard is dead
    Ease wishes_, gives_;               // she comes, and leaves something
    Place gifts_;                       // the middle between the two
    Place pond_;                        // the middle of the water into which he has thrown the stone
    int under_sky_ = -1, last_floor_ = -1;  // whether he is in the open. -1: nobody knows yet
    Ease blinded_, dims_;               // he has just come out there, or in
    Ease greets_;                       // the floor to which he has come
    struct {
        Place at;                       // of the water below it
        Colour colour;
        bool flies = false;
        int age = 1000;                 // pictures since it has sunk
    } gem_;
    Ease rises_;                        // somebody comes up from the pond
    Ease listens_;                      // somebody talks to him
    struct {
        Place at;
        int manner = 0;                 // how it looks around him
    } partner_;
    struct {
        Place at;
        bool is_up = false;
    } deep_;
    Ease plays_;
    struct {
        Place at;
        Colour light;
    } screen_;                          // of the machine at which he stands
    Ease remembers_, dreams_;           // an old woman hears a letter, and thinks of who has written it
    struct {
        Ease there;
        Colour colour;                  // of its light
        Place at;                       // where he was in the last picture
    } star_;
    bool falls_ = false;                // over an edge
    static constexpr int kFreed = 170;
    int freed_ = kFreed;                // pictures since he is rid of it
    Ease goes_down_, cheers_;           // the picture to the pool table, and from there to whoever has won
    Ease at_ice_;
    Place ice_centre_;
    Place table_;
    Ease dancing_;
    Place pads_;
    float leans_ = 0;                   // and it leans to the south, for whoever stands there
};

}  // namespace beyond
