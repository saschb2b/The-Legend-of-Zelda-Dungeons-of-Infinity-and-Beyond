// What lights a picture: the moods of the rooms that it shows, the game's own lamps in them, Link's lamp and lightning.
#pragma once

#include <cstdint>
#include <vector>

#include "script/names.h"
#include "view/lamps.h"
#include "view/mood.h"
#include "view/quality.h"

namespace beyond {

class Moment;
class RoomModels;
class World;
struct RoomModel;

class Lighting {
public:
    // The main light shines from here. It is not where the shadows say: those of the flat pictures fall to the south, and the walls
    // that the camera sees must not be dark.
    static constexpr float kKeyFrom[3] = {-0.55f, 0.22f, 0.806f};

    Lighting(World& world, const RoomModels& rooms);

    // Before a picture with its upper left corner here. `time` counts the pictures. In the smallest quality only the mood of the
    // finished picture is worked out.
    void update(double x, double y, int64_t time, const Moment& moment, Quality quality);
    void clear();  // the next picture has nothing in common with this one

    struct Room {
        int index = -1;
        float open = 1;   // 0 where the game itself keeps it dark: there its own light counts, which is in the flat pictures
        bool rain = false;
        Mood mood;        // as it is in this room now
    };
    const Room& room(int index) const;       // that is shown
    const Room& room_at(double x, double y) const;
    const Mood& mood() const { return mood_; }  // of the whole picture, for what is in the air
    float open() const { return open_; }
    bool rain() const { return rain_; }
    const Lamps& lamps() const { return lamps_; }

    // The light on something that stands: one for the whole figure and one for its edge on the side of the strongest lamp.
    struct Figure {
        Colour light, edge;
        float across = 0, down = 0;  // the way to that lamp in the picture, about 1 long
    };
    Figure figure(double x, double y, double z) const;
    Colour away_from_lamps(double x, double y) const;  // of rain and leaves, which are everywhere

private:
    const Value* global(Name name) const;
    Mood kind_of_mood(int room, int floor) const;
    Room& update_room(const RoomModel& model, int floor, float moment);
    void mix_moods(double x, double y);
    void add_lamps(const Room& room, double x, double y, int64_t time);
    void add_room_light(const Room& room, const RoomModel& model, double x, double y);
    void add_player_light();
    void add(int name, Lamp lamp, float weight);

    World& world_;
    const RoomModels& rooms_;
    const Name level_, rooms_name_, floor_, dark_, places_, colours_, last_, link_place_, link_colour_, game_light_, saves_, has_boss_, boss_room_;
    const int link_, intro_;
    std::vector<Room> shown_;
    const Room none_{-1, 1, false, mood_of(1)};
    Lamps lamps_;
    Mood mood_;
    float open_ = 1;
    float dimmed_ = 1;    // the lamps, while something found is held up
    bool rain_ = false, flash_ = false, fresh_ = true;
    int on_floor_ = -1;
    double x_ = 0, y_ = 0;
};

}  // namespace beyond
