// The game's things in the view: which of them it shows by itself, and where they stand.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <limits>
#include <vector>

#include "draw/graphics.h"
#include "script/names.h"
#include "view/arcade_scenes.h"
#include "view/body_cuts.h"
#include "view/cart_turns.h"
#include "view/chest.h"
#include "view/floor_pieces.h"
#include "view/forms.h"
#include "view/hero_motion.h"
#include "view/matter.h"
#include "view/pot_form.h"
#include "view/rooms.h"
#include "view/switch_rings.h"
#include "view/switch_walls.h"
#include "view/turn.h"
#include "world/layers.h"

namespace beyond {

class World;

// The layers of objects from the lower floor up.
enum ThingLevel { kLevelLower, kLevelAboveLower, kLevelUpper, kLevelAboveUpper, kLevelHighest, kLevels };

struct ThingType {
    enum Kind : uint8_t {
        kStanding,
        kSky,      // far below everything
        kFloor,    // spread over the floor
        kPainted,  // part of the room's picture
        kFall,     // a waterfall
        kCover,    // covers the picture
        kSorter,   // the game's object that draws the sorted ones
        kHidden,   // this view has something else for it
    };
    Kind kind = kStanding;
    Matter::Kind matter = Matter::kFigure;
    float clear = 0;      // how far light goes through it
    float glow = 0;       // light of its own, for what does not shine like a flame
    float own = 0;        // how much it keeps its own colours in every area (tones.h)
    float round = 1;      // how much of a form the light finds in its parts. A ball that is drawn with rings of its own needs none
    float thick = 1;      // how much of a side its card has, below it and towards the middle of the picture
    bool armed = false;   // what is grey or golden of it is metal
    bool sorted = false;  // drawn by the game in the order of their position, not by their layer
    bool casts = false;   // a shadow
    bool solid = false;   // stands on the floor even if the game paints it on that: it casts a shadow or has a form
    bool placed = false;  // may hang on a house, lie on a table or sit on a stool, and moves with it
    bool stays = false;   // never goes through a door
    bool found = false;   // The player can take it.
    bool statue = false;  // looks like one until it wakes up
    bool falls = false;   // rain and leaves, which nothing lights by itself
    bool seal = false;    // the light between the posts of the last gate faces down the way
    bool hero = false;    // the player
    bool strung = false;  // a chain: each of its pictures is somewhere else over the floor,
    bool hovers = false;  // and that over the game's own shadow, which it draws first
    bool held = false;    // the player always has it in his hand or at his belt,
    bool lantern = false; // and this is what burns in the lantern there: as bright as his light
    bool last = false;    // stands in the room though the game draws it over everything
    bool flies = false;   // from where it was shot to a wall
    bool follows = false;  // the trail or the end of a shot that the game takes away outside of its picture
    float flight = 0;     // lying in the air, so high above the floor
    float weighs = 0;     // The player can lift it. 1: as heavy as a pot
    bool boss = false;
    bool hosts = false;   // its picture may show somebody else beside it
    bool built = false;   // the castle's wall shows it (rampart.h)
    bool breathes = false;  // somebody whose breath one sees in the cold (village_life.h)
    float spirit = 0;     // for a ghost: so much of him the game shows at most. He has no body, so he throws no shadow either
    bool shines() const { return matter == Matter::kFire; }
};

struct Stand {
    const ThingType* type = nullptr;
    int object = -1;
    int instance = 0;
    int piece = 0;           // of those that this one draws (between.h)
    double x = 0, y = 0;     // where the game has it
    struct {
        double x = 0, y = 0;
    } start;                 // and where that was at first
    int level = 0;
    Graphics::Recording drawing;  // what its Draw event drew
    double middle = 0;       // the sprite's, in the flat picture. Its place on a wall lies `spot.aside` further
    Spot spot;               // whose foot is the lowest row of the picture that touches something
    bool low = false;        // belongs to the lower floor,
    bool tall = false;       // and that is the only one of its room
    bool raised = false;     // on scenery,
    bool flat = false;       // and that is as low as the plate under a pot or the logs of a bridge: the light there and the shadows on it are those of a floor
    static constexpr double kFlat = 4;
    bool borne = false;      // the player wears, holds or carries it
    int8_t hero = -1;        // which one of them this is, or who has it on him (world/party.h). -1: neither
    Turn turn;               // a body that he carries or has thrown does not stand upright (tossing.h),
    bool rocks = false;      // nor does one that rocks on its foot (rocking.h), and that does not turn around its middle
    double in_hands = 0;     // How much of its place is one in his drawing: 1 as long as he has it, less on its way there and from there.
    float riding = 0;       // how far above the floor a friend is carried or thrown
    int carries = 0;        // the instance in her hands, which can also be another player
    float spun = 0;         // how many eighths of a turn the teeth of a pot have gone with its bearer
    bool on_hat = false;     // Its foot lies inside the hollow of the crown.
    bool behind_him = false;  // And that drawing hides it.
    // What the player does with his hands right now: he lifts something or puts it down.
    struct Lifting {
        float picture = -1;  // of his drawing, from 0 up when he lifts it and down to 0 when he puts it down. Less: neither
        bool puts_down = false;
        int8_t x = 0, y = 0;  // The way he looks in that drawing. What he lifts has the one in which he looks in the room, and only an eye behind him sees
                              // another one (NovaThird_Turn).
    } lifting;
    HeroMoment shown;          // of the player: what the game shows of him
    int8_t in_fist = -1;       // Which player has it in his hand. That of a hero of ours is a little elsewhere than where the game draws it (HeroFigure::off).
    // In the way through a wall, how deep in there, and through which door.
    double inside = 0;
    const Door* gate = nullptr;
    static constexpr double kDeepInside = 5;  // no floor mirrors it any more, and it throws no shadow
    static constexpr double kGone = 22;       // nothing is seen of it
    // The spot that the game itself draws under it, for which this view has a better shadow: half as wide as this, 0 for none.
    struct Mark {
        double half = 0, x = 0, y = 0;
    } mark;
    // Where it touches the floor, or would if it came down: the middle in the flat picture, half its width, and how far below it that is.
    struct Touch {
        double x = 0, y = 0, half = 7, air = 0;
        double to_come = 0;     // of that in a picture between two steps (between.h)
        double parted = 0;      // and how high it is for its shadows, which leave it slowly (leaps.h)
        bool on_own = true, on_other = false;  // of the two floors: which show the mark of what is in the air
        // So high it is for where they lie: at most twice that, or they would be far away before anybody has seen them go.
        double apart() const { return std::min(air - to_come, 2 * parted); }
    } touch;
    bool casts = false;        // a shadow there, or if it shines at least a mark while it is in the air
    // It stands in water or in sand, which reaches so high above its foot. Its middle is there, and half as wide as this is the hole that it
    // makes in the surface.
    struct Wading {
        double deep = 0, x = 0, half = 0;  // 0: on dry land
        Liquid liquid = Liquid::kNone;     // none: sand
    } wading;
    float there = 1;           // less for what a window shows beside the game's picture, where the game takes it away or brings it all at once
    bool blinks = false;       // the game does not show him right now. His shadow, and what he does to grass and water, stay
    // What the moment makes of a creature.
    enum Condition : uint8_t { kUsual, kStruck, kFrozen, kBurning, kShocked, kPetrified } condition = kUsual;
    bool has_metal() const { return type->armed && condition != kPetrified; }  // stone is grey, too, but does not gleam
    float asleep = 0;          // how much of a statue is still stone. It loses that when it wakes up
    // Something solid. Its picture is drawn into a place of its own on the canvas of the flat pictures.
    const Form* form = nullptr;
    const PotForm* pot = nullptr;  // which clay pot it is, if it is one,
    int pumpkin = -1;          // or which of the pumpkins that stand in the place of all pots and skulls on some days (pumpkins.h)
    // Whether it breaks into itself when somebody throws or strikes it, and which one of what that is then (body_cuts.h)
    bool breaks(Breaks& what, int& which) const;
    int screen = -1;           // of a machine in the arcade: what falls out of it (ArcadeScenes::light)
    int chest = -1;            // which of the kinds of chests it is (chest.h),
    double opened = 0;         // and how many steps ago the game has opened it (chest_motion.h), 0 for one that is shut
    int find = 0;              // what comes out of it, by the game's number (chest_finds.h)
    enum Shows : uint8_t { kWhole, kBox, kLid } shows = kWhole;  // of that, as long as something is between its box and its lid (chest_finds.h)
    double rises = -1;         // How high the game has what comes out of a chest. Below 0: it does not come out of one
    double rows = 0;           // of that, those of its picture that have pixels
    double ends = std::numeric_limits<double>::infinity();  // the row of its picture below which nothing of it is seen
    // An eye that goes around sees the chest from all sides, and what is drawn may be wider than that is deep. So far to each side of its middle there is room for it: above
    // that row, where the lid is at first, and below it in the box. 0: it is in none
    struct Room {
        static constexpr double kNearer = 1;  // than its middle it is drawn, or it would be in one plane with the light in the chest
        double above = 0, below = 0;
    } room;
    double nearer = 0;         // And if he holds that chest up, it is nearer by so many pixels, for its depth alone, as the chest is (SolidThings::nearer_in_hands).
    bool priced = false;       // for sale: its price stands at it
    bool twin = false;         // a piece of the room that looks the same is at the same place, and it has a shadow already
    int over = 0;              // so many pictures at the same place are drawn before it: an eye behind the player has them in one plane
    double left = 0, top = 0;  // the upper left corner of its picture, in the room
    bool burns = false;        // a flame stands on it
    float moved = 0;           // how far a part of an attraction in the arcade is on its way (arcade_fair.h), and how many fields of the tower are lit
    const WallPicture* hung = nullptr;  // has a body on a wall (wall_things.h)
    Area cell;                 // that place. Empty as long as nobody can see it
    int model = -1;            // in SolidThings
    // Anything else has its picture on the page of figures: the cell there, and which place of the flat picture its upper left corner is. Without a cell
    // that is a corner of its pixels.
    struct Figure {
        Area cell;
        float left = 0, top = 0;
        int fine = 1;          // pixels in a row for one of the game
        float seen = 1;        // less for a ghost
        bool own = false;      // a hero of ours (hero_figure.h)
    } figure;

    // On a table or something else that is as high as that.
    bool is_up() const { return raised && !flat; }
    // Whether something below it shows where it is,
    bool is_over_floor() const { return casts && !is_up() && inside < kDeepInside; }
    // and whether it keeps light from there.
    bool has_shadow() const { return is_over_floor() && (type->casts || !type->shines()); }
    // Which one of the players it is, or goes with. -1: none of them. A test doesn't say which one, then it is the first
    int whom() const { return borne || type->hero ? std::max<int>(hero, 0) : -1; }
    bool is_his(int player) const { return player >= 0 && whom() == player; }
    // Wall lights and pieces of the floor belong to the picture that is draped over the room.
    bool is_painted() const { return type->kind == ThingType::kPainted && level < kLevelAboveUpper && !raised; }
    bool is_in(RoomModels::Which which) const {
        return which == RoomModels::kEvery || level > kLevelAboveLower || tall == (which == RoomModels::kTall);
    }
};

// This hero, or the first one there if it is all the same. nullptr if he isn't to be seen.
const Stand* find_hero(const std::vector<Stand>& stands, int hero = -1);
// The one who holds this, or else the one nearest to it.
const Stand* find_hero_of(const std::vector<Stand>& stands, const Stand& thing);

// Goes through what stands on a level, which is in order, from the back to the front. Calls `thing` for each and before that `scenery` for
// the rows that lie further back.
template <typename Scenery, typename Thing>
void each_from_the_back(const std::vector<Stand>& stands, int level, RoomModels::Which which, Scenery&& scenery, Thing&& thing) {
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    double done = -kInfinity;
    for (const Stand& stand : stands) {
        if (stand.level != level || stand.is_painted() || !stand.is_in(which)) continue;
        // Scenery with its foot in the same row stands behind.
        const double until = std::floor(stand.spot.order + 4) + 1;
        if (until > done) {
            scenery(done, until);
            done = until;
        }
        thing(stand);
    }
    scenery(done, kInfinity);
}

// A waterfall as the flat picture has it, from the upper edge of the wall on.
struct Fall {
    double x = 0, y = 0, wide = 0, tall = 0;
    bool green = false;
};

class Things {
public:
    Things(World& world, const RoomModels& rooms, const ArcadeScenes& games);

    // Whether the game has what the view cannot do without.
    bool complete() const { return link_ >= 0 && camera_ >= 0; }
    int link() const { return link_; }      // the player's object
    int camera() const { return camera_; }
    int renderer() const { return renderer_; }  // which brings the room's picture to the window, or -1
    int intro() const { return intro_; }        // the night in front of the castle, or -1

    // Before a picture, so many steps after the last one: looks up the layers of the present room.
    void begin(int passed = 1);
    // For an eye behind the player: how far north of his place he is drawn, before something solid (NovaThird_StandsOff).
    void hold_off(double off) { off_ = off; }
    // Whether the next one that `add` gets is a hero of our own, who has to know what the game's does (Stand::shown), and whether his lamp burns.
    // `stair`: how far he has gone on the one between two floors (HdView::stair)
    void follow_hero(bool on, bool is_lit = false, double stair = 0) { follows_hero_ = on, is_lit_ = is_lit, on_stair_ = stair; }
    bool is_blade(const Instance& instance) const { return instance.object == sword_; }
    bool is_dying(const Instance& instance) const { return instance.object == death_; }  // It draws the hero then.
    HeroGear gear() const;  // what the player has on
    // If it is a rod, what is about to fly from the hand, or what he has just been given. That turns about him then, not about itself.
    void lay_in_fist(Instance& instance, int hero, Stand& stand) const;
    const ThingType& type_of(int object) const { return types_[static_cast<size_t>(object)]; }
    const ThingType& type_of(const Instance& instance) const { return type_of(instance.object); }
    // An instance's sprite as it is drawn, with its origin from the upper left corner. All 0 without one.
    struct Size {
        double width = 0, height = 0, left = 0, top = 0;
    };
    Size size_of(const Instance& instance) const;
    // Whether the game's tiles or one of its waterfalls hide an item in a layer completely. It has put some behind statues and shelves for whoever looks
    // there, and those of this view have another outline.
    bool is_out_of_sight(const Instance& instance, const Layer& layer) const;
    bool is_on_lower(Instance& instance) const;  // of the two floors, also where a bridge leads over it
    // Finds out where a thing stands. False if it belongs into the flat picture.
    bool find_stand(Instance& instance, const Layer& layer, Stand& stand);
    // Adds it to those that stand, in one or many pieces. What it draws is known by now.
    void add(Instance& instance, Stand stand, std::vector<Stand>& to);
    // After a hit the game leaves the hero out of every other few pictures. Between these two his Draw event draws him in one of those, too, for the
    // sake of his shadow. What that event writes down is as before afterwards. False if he is hidden for another reason.
    bool unhide(Instance& hero);
    void hide(Instance& hero);
    // Finds out who else is in a thing's picture, like somebody who plays at an arcade, and where he stands. Gives his sprite, or -1.
    int find_guest(Instance& instance, const Stand& host, Stand& guest) const;
    // At a switch the game draws a cart and the dwarf who walks around it as one (cart_turns.h). Here he is cut out of a picture, and the cart is drawn by the
    // one that the game leaves empty. No sprite for anything else, and all of one if nothing is cut.
    struct Cutting {
        int sprite = -1, picture = 0;
        double x = 0, y = 0;  // its upper left corner in the room
        int left = 0, top = 0, wide = 0, tall = 0;
    };
    Cutting cut_at_switch(Instance& instance) const;
    // What the Draw event of a thing may draw besides itself: somebody else, or what it holds.
    enum Piece : uint8_t { kItself, kGuest, kGear, kLantern, kFlame, kLink, kPart };
    // Which of the three that the player has on him it is: his shield or bow, the lantern at his belt, or what burns in that. Himself if none of them.
    Piece gear_of(const ThingType& type, int sprite) const;
    void add_gear(const Stand& bearer, Piece piece, std::vector<Stand>& to) const;
    // What has a body of its own though it is only a sprite in that event: the eye of a statue, the two posts of the last gate, and the rod in a ring that
    // fills it. A rod for sale is an item like others.
    bool is_part(const ThingType& type, int sprite) const { return sprite == eye_ || sprite == post_ || (sprite == rod_ && charger_ >= 0 && &type == &types_[static_cast<size_t>(charger_)]); }
    void add_part(Instance& instance, const Stand& whole, int sprite, double x, double y, std::vector<Stand>& to);
    // One link of a chain, whose picture has its origin there. `below` is the row of its shadow, if it has one.
    void add_link(const Stand& chain, int sprite, double x, double y, double below, std::vector<Stand>& to) const;
    // Whether this sprite is one of the game's own shadows, and how wide.
    bool is_shadow(int sprite, double& half) const;
    // Whether it is the ring that the game draws around somebody who stands in water or in sand, and how high that reaches if the ring is there.
    bool is_ripple(int sprite) const;
    void set_wading(int ripple, double y, Stand& stand) const;
    Fall fall_of(Instance& instance) const;
    double beats() const { return beats_; }  // the time of the arcade's stage, in steps
    // Whether it is a piece of the floor that we paint ourselves, and which one.
    bool find_piece(const Instance& instance, FloorPiece& piece) const;
    // The parts of a ring of blocks while it is sunk into the floor. Empty for everything else.
    std::vector<Rectangle> sunk_parts(Instance& instance) const;

private:
    template <size_t kCount>
    void mark(const char* const (&names)[kCount], bool ThingType::*what);
    template <typename Change>
    void each_kind_of(int ancestor, Change&& change);
    int level_of(const Instance& instance, const Layer& layer) const;
    Instance* holder_of(Instance& instance) const;
    bool is_under_pot(const Instance& instance) const;
    bool is_in_hands(Instance& instance) const;
    int find_held_up() const;  // its number, 0 for nothing
    Rectangle drawn_part(const Instance& instance) const;
    int floor_of(Instance& instance, int level) const;
    enum Slow { kHeight, kStone, kLid };
    double glide(const Instance& instance, Slow what, double to);
    int raised(const Instance& ring, double picture);
    double order_over(const Instance& instance, bool lower) const;
    bool stand_off(const ThingType& type, double foot, double end, Stand& stand, Walls::Place& off) const;
    void place(const ThingType& type, double foot, double end, Stand& stand) const;
    const Form* form_of(Instance& instance, const Size& size) const;
    const WallPicture* hung_as(const Instance& instance) const;
    void add_ring(Instance& instance, const Stand& ring, std::vector<Stand>& to);
    void add_roller(Instance& instance, const Stand& roller, std::vector<Stand>& to);
    Stand::Condition condition_of(Instance& instance) const;
    Stand::Lifting lifting_of(Instance& hero) const;
    HeroMoment moment_of(Instance& hero);
    bool is_asleep(Instance& instance) const;
    int inside_of(Instance& instance, ThingShape shape) const;
    const PotForm& pot_from(double x, double y);  // the one that stood there at first
    static int screen_of(const Instance& instance, ThingShape shape, int inside);
    double read(Instance& instance, Name name, double otherwise = 0) const;

    World& world_;
    const RoomModels& rooms_;
    struct Known {  // the game's own variables
        explicit Known(Names& names);
        Name foot, width, height, floor, state, colour, lit, lighting, which, shows_price, price, player, player_foot, pusher, leaves, load, ring,
            screen, front, prizes, timer, blinks, shield, rod, facing, picked_up, spawns, high, holds, thrown, cape, sits, moved, up, drawn_at, flashes, stopped, stoned, party_act;
    };
    const Known known_;
    const SwitchRing low_walls_;
    const ArcadeScenes& games_;           // on the screens of the arcade
    int link_ = -1, sword_ = -1, cane_ = -1, hookshot_ = -1, boomerang_ = -1, camera_ = -1, renderer_ = -1, intro_ = -1, fairy_queen_ = -1, death_ = -1, talk_ = -1, ring_ = -1, roller_ = -1, torch_ = -1, cart_ = -1,
        house_door_ = -1, turn_ = -1, pot_ = -1, floor_switch_ = -1, waterfall_ = -1, charger_ = -1;
    int across_[2] = {}, forward_ = -1;   // the sprites of a cart that rolls to the left, to the right and to the front,
    int turns_[kCartTurns] = {};          // those of a cart at a switch,
    int poses_[kPosesOfDwarf] = {};       // and those that show the dwarf there
    int eye_ = -1, post_ = -1, rod_ = -1;  // of a statue, of the last gate and of a ring that fills rods
    std::vector<ThingType> types_;        // of every object
    int form_objects_[kForms] = {};
    static constexpr int kShadows = 6, kRipples = 4;
    int shadows_[kShadows] = {};          // sprites
    int ripples_[kRipples] = {};
    int hung_[kWallPictures] = {};        // and those of what hangs on walls
    int chests_[kChestKinds] = {};
    static constexpr int kPieces = 6;
    int floor_[kPieces] = {};             // of belts, buttons and warps
    static constexpr int kWays = 4;
    struct Pusher {
        int sprite = -1;
        double middle = 0, foot = 0;
    } pushers_[kWays];                    // of carts
    const ThingType guest_type_ = {};
    ThingType gear_types_[3];             // the player's shield and bow, his lantern, and its flame
    std::vector<int> gear_;               // the sprites of the first,
    int lantern_ = -1, flame_ = -1;       // and of the others
    std::deque<PotForm> pots_;            // of this floor, as many as have been seen
    std::deque<Form> pieces_;             // of rings and rollers in this picture, and with a price
    const Layer* levels_[kLevels] = {};
    const Layer* floors_[2] = {};         // of what lies on the lower and the upper floor,
    const Layer* doors_[2] = {};          // and of what is in its doors
    // What does not jump: the height of what moves over both floors, the stone of statues, and the lids of chests.
    struct Gliding {
        int instance;
        Slow what;
        double value;
        bool seen;  // in this picture
    };
    std::vector<Gliding> gliding_;
    double off_ = 0;
    HeroSprites hero_sprites_;
    bool follows_hero_ = false, is_lit_ = false;
    double on_stair_ = 0;
    struct Ring {
        int instance;
        SwitchWall::Rising rising;
        bool seen;
    };
    std::vector<Ring> rings_;
    int passed_ = 1;  // steps since the last picture
    int held_up_ = 0;
    double beats_ = 0;
    Value hidden_[2];                     // between unhide() and hide()
};

}  // namespace beyond
