// What lights a picture: the moods of the rooms that it shows, the game's own lamps in them, Link's lamp and lightning.
#pragma once

#include <cstdint>
#include <vector>

#include "script/names.h"
#include "view/cells.h"
#include "view/lamps.h"
#include "view/mood.h"
#include "view/night.h"
#include "view/openings.h"
#include "view/tones.h"
#include "view/torches.h"

namespace beyond {

class RoomModels;
class World;
struct RoomModel;
struct Stage;

class Lighting {
public:
    // The main light: the way to it, 1 long, the way to where one sees it in what shines, and how far its shadows fall to the right and
    // down for every pixel of height.
    struct Sun {
        float from[3], shine[3];
        float across, down;
    };
    // By day these two do not fit together: the shadows of the flat pictures fall to the south, and the walls that the camera sees must
    // not be dark.
    static constexpr Sun kDay{{-0.55f, 0.22f, 0.806f}, {-0.55f, 0.22f, 0.806f}, static_cast<float>(kShadowAcross), static_cast<float>(kShadowDown)};
    // The village lies in a low sun from the west. The shadows are long, and the walls that the camera sees have some of its light.
    static constexpr Sun kEvening{{-0.74f, 0.27f, 0.616f}, {-0.70f, -0.20f, 0.685f}, 1.05f, 0.28f};
    // Between walls it comes in over the one in the north.
    static constexpr Sun kInside{{-0.46f, 0.16f, 0.873f}, {-0.40f, -0.45f, 0.798f}, 0.30f, 0.48f};

    Lighting(World& world, const RoomModels& rooms);

    // Before a picture with its upper left corner here. `time` counts the pictures.
    void update(double x, double y, int64_t time, const Stage& stage);
    void clear();  // the next picture has nothing in common with this one
    // Instead of that for a place that is no room of the game: everything is as it is given here, and the first lamps are the strongest.
    // It is so `wet`, from 0 to 1, and while it is a few clouds travel over it.
    void set(const Mood& mood, float wet, const std::vector<Lamp>& lamps, int64_t time);
    // Lamps that are not the game's, like the flash of an explosion. Set them before every update, with names below -100.
    struct Guest {
        int name;
        Lamp lamp;
        float weight;
    };
    std::vector<Guest> guests;

    struct Room {
        int index = -1;
        float open = 1;   // 0 where the game itself keeps it dark: there its own light counts, which is in the flat pictures
        bool rain = false;
        Mood mood;        // as it is in this room now
        bool walls = false;               // it stands between walls,
        std::vector<Opening> openings;    // and that is how light falls in
        Tone tone;                        // the colours of its area
    };
    const Room& room(int index) const;       // that is shown
    const Room& room_at(double x, double y) const;
    const Mood& mood() const { return mood_; }  // of the whole picture, for what is in the air
    float open() const { return open_; }
    float between_walls() const { return walls_; }  // how much of the picture is
    bool rain() const { return rain_; }
    bool flash() const { return night_.strikes(); }  // of lightning
    const Lamps& lamps() const { return lamps_; }
    const Sun& sun() const { return sun_; }
    // The clouds and the lightning while it rains, how wet everything is, and how much of the main light comes through at a place.
    const Night& night() const { return night_; }
    float wet() const { return wet_; }
    float sky() const { return sky_; }
    float clouds() const { return clouds_; }  // how bright they are
    float moonlight(double x, double y) const;
    // How much of the main light does not reach who stands there: a wall is in the way, no window lets it in, or a tree stands before it.
    float shade_at(double x, double y, bool lower) const;
    const Torches& torches() const { return torches_; }

    Colour away_from_lamps(double x, double y) const;  // of rain and leaves, which are everywhere
    // How much of a place on the floor the game shows, from 0 to 1: in a dark room what its own light reaches. The rooms' light here leaves
    // that to the game's pictures, so what they do not have needs it as well.
    float shown_at(double x, double y) const;
    // The round light of one of its lamps. The shaders know that many, those first that reach furthest into the picture.
    struct Patch {
        double x, y, reach, bright;
        double light(double at_x, double at_y) const;
    };
    static constexpr int kPatches = 12;
    const std::vector<Patch>& patches() const { return patches_; }

private:
    const Value* global(Name name) const;
    void update_night(int64_t time);
    Mood kind_of_mood(int room, int floor) const;
    void update_room(const RoomModel& model, int floor, const Stage& stage);
    void mix_moods(double x, double y);
    void add_lamps(const Room& room, float present, double x, double y, int64_t time, const Stage& stage);
    void add_room_light(const Room& room, const RoomModel& model, double x, double y);
    void add_player_light(int64_t time);
    void sort_patches();
    void hang(double x, double y, Lamp& lamp) const;
    float floor_at(double x, double y) const;
    void add(int name, Lamp lamp, float weight, float present = 1);

    World& world_;
    const RoomModels& rooms_;
    const Name level_, rooms_name_, floor_, dark_, places_, colours_, last_, link_place_, link_colour_, game_light_, saves_, has_boss_, boss_room_, dies_;
    const int link_, intro_;
    std::vector<Room> shown_;
    const Room none_{-1, 1, false, mood_of(1), false, {}, plain_tone()};
    Lamps lamps_;
    std::vector<Patch> patches_;  // the light of dark rooms, as it is in the flat pictures
    Mood mood_;
    float open_ = 1, walls_ = 0;
    float dimmed_ = 1;    // the lamps, while something found is held up
    Sun sun_ = kDay;
    Night night_;
    Torches torches_;
    float sky_ = 0;       // how far the clouds are open,
    float clouds_ = 0;    // and how bright
    float wet_ = 0;
    float time_ = 0;      // as the shaders count it
    bool rain_ = false, fresh_ = true;
    int on_floor_ = -1;
    double x_ = 0, y_ = 0;
};

}  // namespace beyond
