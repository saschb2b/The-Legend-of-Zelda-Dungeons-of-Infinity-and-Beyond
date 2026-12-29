// What lights a picture: the moods of the rooms that it shows, the game's own lamps in them, Link's lamp and lightning.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include "script/names.h"
#include "view/arcade_spots.h"
#include "view/burning.h"
#include "view/cells.h"
#include "view/draught.h"
#include "view/draughts.h"
#include "view/fireworks.h"
#include "view/heroes.h"
#include "view/hours.h"
#include "view/lamps.h"
#include "view/light_shares.h"
#include "view/mood.h"
#include "view/night.h"
#include "view/over_roofs.h"
#include "view/passing_shade.h"
#include "view/rare.h"
#include "view/room_shade.h"
#include "view/rounds.h"
#include "view/screen_light.h"
#include "view/storey_glow.h"
#include "view/storey_moment.h"
#include "view/sunlight.h"
#include "view/tones.h"
#include "view/torches.h"
#include "view/watcher.h"

namespace beyond {

class RoomModels;
class World;
struct RoomFire;
class TiltedCamera;
struct RoomModel;
struct Stage;

class Lighting {
public:
    // The main light: the way to it, 1 long, the way to where one sees it in what shines, and how its shadows fall. It stands behind what the camera
    // sees, a little to the left, and everything throws its shadow towards us. What faces us has the light that ground and sky throw back
    // (`back`, a part of its own). Shadows are shorter than such a light would make them, so that nobody's lies on the next one. By day they are half as
    // long as a thing is high in its picture (kSolidRise), and in the low sun of the village and between the stars as long.
    struct Sun {
        float from[3], shine[3];
        Slant fall;
        float back;
    };
    // So bright a floor looks in the shade of it, beside the same floor in its light: everywhere the same, whatever the mood of the area is, and also beside
    // a lamp, so that one learns to read it.
    static constexpr float kShade = 0.54f, kShadeInside = 0.58f;
    static constexpr Sun kDay{{-0.47f, -0.36f, 0.806f}, {-0.55f, 0.22f, 0.806f}, {0.27f, 0.20f, 0.05f}, 0.24f};
    static constexpr Sun kEvening{{-0.446f, -0.257f, 0.857f}, {-0.40f, -0.45f, 0.798f}, {0.52f, 0.30f, 0.06f}, 0.34f};
    static constexpr Sun kDusk{{-0.470f, -0.360f, 0.806f}, {-0.50f, -0.40f, 0.768f}, {0.36f, 0.24f, 0.22f}, 0.36f};  // it has set, and shadows are soft
    static constexpr Sun kWinter{{-0.575f, -0.332f, 0.748f}, {-0.50f, -0.40f, 0.768f}, {0.77f, 0.44f, 0.07f}, 0.30f};  // lower, and from the same side
    // For an eye that goes around the player (AllAround) it stands really low, and in the south-west: so the fronts of the houses are in its light, and
    // whoever comes from there sees long shadows go before them.
    static constexpr Sun kLowEvening{{-0.733f, 0.342f, 0.588f}, {-0.733f, 0.342f, 0.588f}, {1.247f, -0.582f, 0.07f}, 0.30f};
    static constexpr Sun kLowWinter{{-0.766f, 0.357f, 0.535f}, {-0.766f, 0.357f, 0.535f}, {1.432f, -0.667f, 0.08f}, 0.30f};
    // Between walls light comes from everywhere above and has no side. So around everything it is only a little darker. In a room with windows its shadows
    // fall as the light does that comes in there (windows.h).
    static constexpr Sun kInside{{-0.40f, -0.28f, 0.873f}, {-0.40f, -0.45f, 0.798f}, {0, 0, 0.75f}, 0.17f};
    // How it falls in a room, as long as that is not dark and no storm goes over it. Between walls this does not change while the room stands.
    static Slant fall_in(const RoomModel& model, bool dark, const Hour& hour);
    static bool is_outdoors(const RoomModel& model);
    static bool has_hours(const RoomModel& model);         // the village itself, but for the last evening of the year,
    bool sees_hours(const RoomModel& model) const;         // and its houses, through their windows
    Colour daylight_in(const RoomModel& model, float part) const;  // so much of what falls into a house at its door
    static bool light_turns(const RoomModel& model);       // whether that makes shadows wander there
    const Hour& hour_in(const RoomModel& model) const;     // always noon elsewhere
    Sunlight sunlight_in(const RoomModel& model, float pool) const;  // through the windows that it stands behind now
    RoomWindows windows_in(const RoomModel& model) const;  // all of these
    Sunlight sunlight_at_its_best(const RoomModel& model, bool east, float pool) const;  // the same at noon, or in the morning
    float through_glass(const RoomModel& room, const RoomWindow& window) const;
    float stands_behind(const RoomModel& model, size_t window) const;  // how far the sun stands behind one of them, from 0 to 1
    static Sun sun_at(const Sun& noon, const Hour& hour);  // how the light of noon stands at another time

    // That of most rooms of a floor, or of its night in the rain.
    static Sun sun_on(int floor, bool night);

    // What goes through the air of a room (draughts.h) moves its flames, if somebody knows that.
    Lighting(World& world, const RoomModels& rooms, const Draughts* draughts = nullptr);

    // Before a picture with its upper left corner here. `time` counts the steps, and so many have passed since the last picture.
    void update(double x, double y, int64_t time, const Stage& stage, int passed = 1);
    void clear();  // the next picture has nothing in common with this one
    void look_at_sky(int64_t time, int passed) { update_night(time, passed); }  // the weather alone, for rooms that get ready before anybody sees them
    void look_back(float early) {  // to a picture between two steps
        lamps_.look_back(early);
        fireworks_.look_back(early);
        passing_shade.early = early;
        moment_.look_back(early);
        carry_light();
    }
    // Before that for a camera that sees the sky (TiltedCamera::low). There the moon and lightning stand behind the castle.
    void see_from(double low) { low_ = static_cast<float>(low); }
    void see_over(double rim) { rim_ = rim; }  // and for one that does not always look at the wall behind a room (TiltedCamera::rim),
    void turn_to(double turn) { turn_ = turn; }  // or that goes around the player (TiltedCamera::turn): it sees another side of him, and his light on that
    void find_watcher(const TiltedCamera& camera);  // After it, for whoever stands behind a window while it flashes far away (watcher.h)
    // Instead of an update for a place that is no room of the game: everything is as it is given here, and the first lamps are the strongest.
    // It is so `wet`, from 0 to 1, and while it is a few clouds travel over it. So strongly `burns` the player's lamp.
    void set(const Mood& mood, float wet, const std::vector<Lamp>& lamps, int64_t time, float burns);
    // Lamps that are not the game's, like the flash of an explosion. Set them before every update, with names below -100.
    struct Guest {
        int name;
        Lamp lamp;
        float weight;
        float instead = 0;  // of the light that the game itself has there it takes so much away, from 0 to 1
    };
    std::vector<Guest> guests;
    Heroes heroes;        // Who walks there. Set them before every update, too
    ScreenLight screens;  // and what falls out of those of the arcade. That is set after `update`
    ArcadeSpots spots;    // The lights that turn over it
    PassingShade passing_shade;  // what swims above the rooms, if that throws a shadow

    struct Room {
        int index = -1;
        float open = 1;   // 0 where the game itself keeps it dark: there its own light counts, which is in the flat pictures
        bool rain = false;
        Mood mood;        // as it is in this room now
        bool walls = false;               // it stands between walls,
        Sunlight sunlight;                // and that is how light falls in through its windows
        Tone tone;                        // the colours of its area
        Colour sun = {};                  // that light where it falls on a floor
        // Below the openings of a storey the windows that the game has drawn keep the light that is usual in their area.
        struct Below {
            Sunlight sunlight;
            Colour sun = {}, beams = {};  // where it falls on a floor, and in the air
            float beam_strength = 0;
            // The lighter qualities have two hues of it, as sun_of has (window_shaders.h): the warm one, and a cold one that is so much of the light beside it.
            Colour warm() const;
            float cold(const Colour& beside) const;
        } below = {};
        Room light_below() const;         // the same room with only that one
        float glass = 0;                  // how bright the sky is behind the windows
        Sun main = kDay;                  // the main light, how its shadows fall,
        float takes = 0.94f, shady = 0;   // how much of it they take, and with all of that of the light from everywhere,
        float darker = 0.38f;             // and so much darker does a floor look there, whatever else lights it
        bool dark = false;                // Lighting::is_dark
        bool is_arcade = false;           // the hall in the village, where every machine paints the floor before it
        bool is_settled = false;          // RoomModel::is_settled, and Settled in window_shaders.h
        bool snows = false;               // snow lies there (RoomModel::snows)
        bool through_door = false;        // BehindDoors needs the source alone. What the house throws back stays inside.
        float soaked = 0, drops = 0;      // how wet the ground is there without a storm, and how hard it rains there (hours.h),
        float dusk = 0, awake = 0;        // how dark it is outside, and how many windows are lit
        float overcast = 0;               // so much of the main light clouds keep from what stands there, too, where one passes
        float low = 0, golden = 0;        // how low the sun stands there, and how much of its red light is golden on the ground
        float grey = 0;                   // how much of the sky is one cloud (grey_of in hours.h)
        float moved = 0;                  // and whether the light has left its place of noon. 1 from a quarter of an hour before or after that
        bool east = false;                // in a house: the sun stands behind the windows at the right (hour_rooms.h),
        float sunny = 1;                  // and so much of it comes through them, beside noon
        bool closed = false;              // it stands between walls and has no sky over it
        // So much of the light from everywhere comes from the fires in it, by way of its walls (light_up in shaders.h), and so much of its main light. Around the light of its windows less
        // of both is theirs (light_shares.h).
        float from_fires() const { return closed ? 0.35f + 0.35f * open : 0; }
        float main_from_fires() const { return closed ? 0.5f * open : 0; }
        SunOnFloor sun_on(float floor) const;  // where that light lies on a floor of this height
    };
    void shade_openings(int index, float through);  // after update, when dust cuts off a little of the sun
    const Room& room(int index) const;       // that is shown
    Room light_in(const RoomModel& model, bool through_door = false) const;  // as it will be there once somebody comes, without its lamps
    std::vector<Lamp> lamps_in(const RoomModel& model, const Room& light) const;  // and those, as far as the room itself has them
    std::vector<Lamp> lamps_in(const RoomModel& model) const { return lamps_in(model, light_in(model)); }
    const Room& room_at(double x, double y) const;
    const Mood& mood() const { return mood_; }  // of the whole picture, for what is in the air
    float open() const { return open_; }
    float between_walls() const { return walls_; }  // how much of the picture is
    bool rain() const { return rain_; }
    bool rains() const;  // whether it does so in the game by now
    bool snows() const;  // whether snow lies on this floor, wherever that is open,
    Season season() const;  // or what the time of the year is there otherwise,
    bool is_last_evening() const;  // and whether the year ends there (lanterns.h)
    const Hour& hour() const { return hour_; }  // what time it is in the village, and what weather
    bool has_hours() const { return has_hours_; }  // whether one sees anything of that in this picture
    bool is_wet() const { return has_hours_ && hour_.wet > 0; }
    float needs_lamps() const { return snows() ? 1 : has_hours_ ? hour_.dark : 0; }  // so much, from 0 to 1, do people burn them behind their doors. With snow outside they always do
    float mist() const { return has_hours_ ? hour_.mist : 0; }
    OnThings on_things(bool grown) const;  // on whatever one looks for in the village, more than on all that is around it
    float heard_rain() const;  // that of a shower, also under a roof
    float shower() const { return has_hours_ && !hour_.winter ? hour_.rain : 0; }  // how hard it rains there
    bool is_dark(int index) const;  // whether the game keeps a room dark
    bool is_lair(int room) const;   // of the boss
    bool is_camp() const;           // the whole level is a place to rest
    float lift() const;  // brighten the visible shadows in dark rooms only
    float flashes() const;  // strength chosen on this device, including on the title
    bool stands_still() const { return burning_.steady() || flashes() <= 0; }  // whoever has chosen none, or fires that do not flicker, wants no lights that turn or run either
    bool flash() const { return night_.strikes() && night_.flash() > 0; }  // of lightning
    float far_flash() const { return far_flash_; }   // that far away, as one sees it from inside a hall (Night::far)
    float surge() const { return surge_; }           // how much harder the water comes that it brings into the sewers (storm_drain.h)
    const Watcher& watcher() const { return watcher_; }
    bool hears_storm() const { return hears_storm_; }  // whether one hears that where he is
    bool take_roar() { return std::exchange(roars_, false); }  // Since the last question it has begun.
    const StoreyMoment& moment() const { return moment_; }  // what goes by over the walls of one
    const StoreyGlow& glow() const { return glow_; }        // and how that beats which glows there
    const Lamps& lamps() const { return lamps_; }
    const Rounds& rounds(int index) const;  // the light of whoever goes by there in that room, if it falls in through its openings
    // How the fires burn, and the number of the flame at a place: that of the lamp which is there, so that both burn alike. A lamp on a wall has two of them.
    const Burning& burning() const { return burning_; }
    float time() const { return time_; }  // as the shaders count it
    Burning::Moment fire(Burning::Kind kind, int own) const { return burning_.at(kind, own, time_); }  // as it burns in this picture
    int own_of_flame(double x, double y, int which = 0) const;
    // So much brighter than usual burns each of the lamps behind the windows of the village, and not at all while nobody needs one.
    const float (&homes() const)[Burning::kHomes] { return homes_; }
    // The live system preference takes precedence without changing the player's setting.
    void keep_still(bool still) { keep_still_ = still; }
    const Sun& sun() const { return sun_; }
    static Sun moon(bool is_behind);  // the one of the night in the rain, or as who sees the sky sees it, behind the castle
    Sun next_stroke() const;          // and the light of the lightning that comes next there
    // The clouds and the lightning while it rains, how wet everything is, and how much of the main light comes through at a place.
    const Night& night() const { return night_; }
    // Over the castle, while it rains there, and over the village, where each has a place of its own: on the days of the scripts
    const Fireworks& fireworks() const { return fireworks_; }
    const OverRoofs& over_roofs() const { return over_roofs_; }
    bool has_fireworks() const;
    int64_t since_new_year() const;  // in steps, see Fireworks::Clock
    Colour burst() const { return fireworks_.light() * (1 - night_.flash()); }  // the light of those. Beside lightning nobody sees it
    Colour in_puddles() const;                                                  // and what it adds to the sky that water shows
    float wet() const { return wet_; }
    float sky() const { return sky_; }
    float clouds() const { return clouds_; }  // how bright they are
    float moonlight(double x, double y) const;
    // How much of the moon's light does not reach a place, from 0 to 1, because a wall or a tree is in the way. In all other light shade_maps.h knows it.
    float shade_at(double x, double y, bool lower) const;
    // For figures, whose shader does not know how light falls in between walls: how much of the main light one lacks if `kept` of it does not reach him. In the
    // light of a window it is below 0.
    static constexpr float kChest = 7, kShoulders = 14;  // so high over the floor
    float shade_of_figure(double x, double y, bool lower, float kept, float comes_in = 1) const;
    // What of the light of a tall window lies on the head and the shoulders of somebody whose feet are there: that window is behind him (window_light.h).
    Colour behind_figure(double x, double y, double z, float comes_in = 1) const;
    const Torches& torches() const { return torches_; }
    // The lamp of this player. So strongly does it burn at this moment, beside how it does in still air: a gust presses on its flame. 0 while it gives no
    // light.
    float player_burns(int hero = 0) const { return worn_[static_cast<size_t>(std::max(hero, 0))].burns; }
    // And so large is that flame, from 0 to 1: it grows with the light that the game fades in at a door.
    float lantern(int hero = 0) const { return worn_[static_cast<size_t>(std::max(hero, 0))].flame; }

    Colour away_from_lamps(double x, double y) const;  // of rain and leaves, which are everywhere
    // How much of a place on the floor the game shows, from 0 to 1: in a dark room what its own light reaches. The rooms' light here leaves
    // that to the game's pictures, so what they do not have needs it as well.
    float shown_at(double x, double y) const;
    float there_at(double x, double y) const;  // less than 1 of all that is there while its room comes or goes
    // The round light of one of its lamps. The shaders know that many, those first that reach furthest into the picture.
    struct Patch {
        double x, y, reach, bright;
        Colour hue{1, 1, 1};  // the brightest part of it is 1
        // For one whose lamp hangs before a wall: so far from there it is to the south, or 1000 and so far to the east. The flat picture has it in the middle of that wall.
        double hangs = 0;
        double light(double at_x, double at_y) const;
    };
    static constexpr int kPatches = 12;
    const std::vector<Patch>& patches() const { return patches_; }
    // Besides that every lamp lights its whole room a little. In one with many of them that is a third of what one sees.
    Colour everywhere() const { return everywhere_; }

private:
    const Value* global(Name name) const;
    bool is_new_year() const;
    bool is_in_village() const;  // under its sky
    void update_night(int64_t time, int passed);
    void turn_spots(int64_t time);
    void follow_storm(int floor, int passed);
    Mood kind_of_mood(int room, int floor) const;
    void let_go_by(int floor, int passed);
    void carry_light();
    void throw_from_above(const RoomModel* here, const StoreyMoment::Habit& habit);
    void update_room(const RoomModel& model, int floor, const Stage& stage, int passed);
    void find_light(Room& room, const RoomModel& model, int floor, const Stage& stage) const;
    void mix_moods(double x, double y);
    Sun sun_of(const RoomModel& model, const Room& light) const;
    static Slant fall_through(const RoomWindows& windows, float across, float down);
    static Slant fall_in_house(const RoomModel& model, const Hour& hour);
    Sunlight sunlight_through(const RoomWindows& windows, const RoomModel& model, float pool) const;
    static const Sun* sky_over(const RoomModel& model);
    void find_shade(Room& room) const;
    // Each gets its name, its weight, and how much of it is there. The picture begins at x and y.
    using Put = std::function<void(int name, const Lamp& lamp, float weight, float present)>;
    void each_lamp(const Room& room, const RoomModel& model, double x, double y, const Stage& stage, const Burning* burning, const Put& put) const;  // calm without `burning`
    void put_known(const Room& room, const RoomModel& model, double x, double y, const Stage& stage, const Burning* burning, const Put& put) const;
    void put_room_light(const Room& room, const RoomModel& model, double x, double y, const Put& put) const;
    void put_fires(const Room& room, const RoomModel& model, const Stage& stage, const Burning* burning, const Put& put) const;
    struct Known;
    template <typename Work> void each_known(const Room& room, const Stage& stage, Work&& work) const;
    void add_patches(const Room& room, const RoomModel& model, double x, double y, const Stage& stage);
    void add_player_light(int passed, int hero, float draught);
    void hang_on_player(Instance& player, int passed, Lamp& lamp, int hero);
    void tell_time(Room& room, const RoomModel& model) const;
    float light_window(const RoomFire& fire, Lamp& lamp) const;  // gives how much that one counts at this hour. 0: there is none
    void light_at_night(Lamp& lamp) const;                       // in a house, where nothing else is left then
    Colour night_lamp() const;                                   // that he carries through the village then
    void place_fireworks();
    void light_up(Mood& mood) const;
    void add_fireworks();
    void sort_patches();
    void light_bowls();
    void push_flames(const Draught& draught);
    bool hang(double x, double y, Lamp& lamp) const;  // whether that is a wall
    double hangs_from(double x, double y) const;
    void burn(const Burning& burning, Lamp& lamp, Burning::Kind kind, int own, float open) const;
    void light_fires();
    void find_flying();
    void raise(double x, double y, Lamp& lamp) const;
    void hang_at_flames(const RoomModel& model, double x, double y, Lamp& lamp) const;
    float taken_away(double x, double y) const;
    float floor_at(double x, double y) const;
    void add(int name, Lamp lamp, float weight, float present = 1);

    World& world_;
    const RoomModels& rooms_;
    const int explosion_;
    const Name level_, rooms_name_, floor_, dark_, places_, colours_, last_, link_place_, link_colour_, lantern_place_, game_light_, saves_, has_boss_, boss_room_, dies_, arcade_, hung_, new_year_, midnight_, room_index_, light_index_, flashes_, flicker_, dark_rooms_;
    const int link_, intro_, bowl_, flies_[2];
    std::vector<Room> shown_;
    const Room none_{-1, 1, false, mood_of(1), false, {}, plain_tone()};
    Lamps lamps_;
    struct Fire {
        int name;
        Lamp lamp;
        float weight, present;
    };
    std::vector<Fire> fires_;  // the lamps of this picture that burn, while they are collected
    Burning burning_;
    bool keep_still_ = false;
    std::vector<int> flying_;  // the names of the lamps that fly
    float homes_[Burning::kHomes] = {};
    const Draughts* draughts_;
    std::vector<Patch> patches_;  // the light of dark rooms, as it is in the flat pictures,
    Colour everywhere_{0, 0, 0};  // and what all of them together give to every place there
    Mood mood_;
    float open_ = 1, walls_ = 0;
    float used_to_ = 1;   // as open_, what the eyes are used to
    float dimmed_ = 1;    // the lamps, while something found is held up
    struct Way {
        float across = 0, down = 0, up = 0;
    };
    struct Worn {                // the lamp of a player
        float burns = 0, flame = 0;
        Way way;                 // from him to its light,
        bool has_way = false;    // if there was one in the last picture
    };
    std::array<Worn, Heroes::kMost> worn_;
    Sun sun_ = kDay;
    Night night_;
    Rare storm_;           // The lightning far away
    float far_flash_ = 0, surge_ = 0;
    Watcher watcher_;
    bool hears_storm_ = false, roars_ = false;
    Fireworks fireworks_;
    OverRoofs over_roofs_;
    StoreyMoment moment_;
    StoreyGlow glow_;
    Rounds rounds_;
    Torches torches_;
    float sky_ = 0;       // how far the clouds are open,
    float clouds_ = 0;    // and how bright
    float wet_ = 0;
    Hour hour_ = hour_at(12);
    bool has_hours_ = false;
    float time_ = 0;      // as the shaders count it
    float low_ = 0;       // see_from()
    double rim_ = 1;      // see_over()
    double turn_ = 0;     // turn_to()
    bool rain_ = false, fresh_ = true;
    int on_floor_ = -1;
    double x_ = 0, y_ = 0;
};

}  // namespace beyond
