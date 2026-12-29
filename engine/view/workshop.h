// Where the rooms get ready before the player comes to them: their models (room_builder.h), the pictures of the plants in them (plant_page.h), the
// shadows of what stands still (shade_maps.h), their floors (ground_work.h), what lies below their water (bed_pictures.h), what comes back of their light
// (returned_light.h) and the skins of everything (skins.h). It is the one place that knows how much time there is for all that, so whatever else has to be made
// for a room belongs here, too.
//
// Before every picture it does a small portion, in the order in which the player needs it: what is missing in a room that he sees, then the models and
// shadows of all rooms that he can come to, then their floors and skins, those behind the nearest door first (ways.h). Those that are ready stay as long as there
// is memory for them.
//
// In a test the portion is always the same, counted in what things take on a PC, so that a scene looks the same whenever it is played. For a player it
// is what the last pictures have left of a sixtieth of a second (spare_time.h). There is more time where nobody sees the rooms, and where something is
// missing that he sees or will see in a moment.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "draw/graphics.h"
#include "view/near_ground.h"
#include "view/plant_page.h"
#include "view/returned_light.h"
#include "view/rooms.h"
#include "view/shade_maps.h"
#include "view/shader_set.h"
#include "view/skins.h"
#include "view/spare_time.h"
#include "view/ways.h"

namespace beyond {

class Lighting;

class Workshop {
public:
    Workshop(ShaderSet& shaders, RoomModels& rooms, PlantPage& plants, ShadeMaps& shades, ReturnedLight& returned, Skins& skins, NearGround& near)
        : shaders_(shaders), rooms_(rooms), plants_(plants), shades_(shades), returned_(returned), skins_(skins), near_(near) {}

    // For a player, whose device is measured. In a test all computers do the same.
    void measure(bool on) { measures_ = on; }
    void keep(size_t bytes) { most_ = bytes; }  // so much memory may all rooms take that nobody sees
    void share_memory(int views) { views_ = views; }  // Each of so many views keeps rooms of its own. More than two of them keep no more than two together
    void stay(bool on) { stays_ = on; }         // he goes through no door from now on, so only the rooms in the picture have to be there
    void clear();                               // with the rooms

    // What the player sees of them: everything, or nothing because a page lies over them, or nothing at all for a moment, or nothing as long as his hero is in the
    // picture of another view (HdView::get_ready)
    enum class Sight { kRooms, kPage, kNothing, kElsewhere };
    // The rooms for a picture that begins with this corner of the engine's room. While something hides all of them none has to be there.
    // So many steps have passed since the last one.
    void begin(double x, double y, Sight sight, const Lighting& lighting, int passed = 1);
    // Then a portion of the work. The picture shows no more than this part of the engine's room.
    void work(const Rectangle& seen, Sight sight);
    // Where others come between two steps (between.h) that is only what he misses. All the rest has the time after the last picture of a step.
    void share(bool on) { shares_ = on; }
    void work_ahead(const Rectangle& seen, double seconds);
    // For a view beside `first`. Both have the same time before a picture, others have taken so many seconds of it already, and as long as something is missing in
    // the rooms of the first one this only takes what is left.
    void go_with(const Workshop& first, double taken);
    void add(Workshop& other);  // What another one has done and has to say belongs to this one
    bool is_done() const { return is_done_; }   // whether every room that he can come to is ready
    // All rooms that nobody sees. The nearest ones are always kept, whatever they take.
    static constexpr int kAlways = 2;
    struct Kept {
        int rooms;
        size_t bytes;
    };
    Kept kept() const;
    void start(double steps);  // before a picture: the steps since the last one took so many seconds
    void pass(double seconds);  // after it: so long was the program busy with it and with these steps
    double last_portion() const { return spent_; }  // seconds, before pass()

    std::vector<std::string> take_news();       // lines for the log: rooms that came late, and all of a floor when he leaves it
    std::string report() const;                 // on this floor

private:
    enum Need { kModel, kPlants, kShade, kPlan, kFloor, kBed, kReturned, kSkin, kBetterSkin, kNothing };  // the plan is what its floors will look like, and the bed that of its water
    struct Wanted {
        int index;               // the game's number of the room
        bool is_seen;
        double far;              // how many pixels he has to go to the door
        bool is_near = true;     // it lies behind one of the first doors
        Need need = kNothing;
    };
    // A room that is not ready yet, but for the better skin
    struct Begun {
        int floor, index;
        bool is_new;                 // or there was one before some of its tiles changed
        double when;                 // the work for it began,
        double seen = 0;             // it has been in front of the player for so long since then,
        double work[kNothing] = {};  // and so many seconds of work were for each of these
    };
    static constexpr int kFarthest = 6;           // doors
    static constexpr int kFewestTexels = 1000;    // of a floor at once
    static constexpr int kRanks = 6;

    void look_ahead();
    void keep_what_fits(size_t seen);
    size_t bytes_of(const RoomModel& room) const;
    bool has_model(int index) const {  // even if that is an old one, as long as it can be shown
        const RoomModel* const room = rooms_.find_ready(index);
        return room && room->leaves == rooms_.has_leaves();
    }
    Need need_of(const Wanted& room) const;
    static bool is_missing(const Wanted& room) { return room.is_seen && room.need < kBetterSkin; }  // something that the player should see
    static int rank_of(const Wanted& room);
    Wanted* choose();
    double time_for(const Wanted& next, Sight sight) const;
    float least_of(const Wanted& room);
    float advance(Wanted& room, const Rectangle& seen, float left, bool softly);
    float do_some(const Wanted& room, const Rectangle& seen, float time, bool softly);
    bool look_closer(double left);
    bool is_here_done() const;
    void look_further(double left);
    void follow_the_light();
    void count_what_is_late(Sight sight);
    void note(const Wanted& room, Need done, bool is_new, double seconds);
    void tell_floor();

    ShaderSet& shaders_;
    RoomModels& rooms_;
    PlantPage& plants_;
    ShadeMaps& shades_;
    ReturnedLight& returned_;
    Skins& skins_;
    NearGround& near_;
    const Lighting* lighting_ = nullptr;     // of the last picture
    bool measures_ = false, stays_ = false, is_done_ = false;
    size_t most_ = size_t{32} << 20;
    int views_ = 1;
    std::vector<Wanted> wanted_;             // the rooms in the picture, and then all others in the order in which he can come to them
    std::vector<Way> ways_;
    std::vector<Door> doors_;                // these when the ways were found
    int floor_ = -1, here_ = -1, next_ = -1;  // and the rest when the order was,
    uint32_t changes_ = 0, version_ = 0, olds_ = 0, falls_ = 0;  // of the rooms and their shadows,
    int pictures_ = 0;                       // so many pictures ago
    bool arrives_ = true;                    // nobody has seen the present room yet
    WorkPace paces_[kNothing], turning_;     // the last one for shadows that follow the light
    SpareTime spare_;
    bool shares_ = false;
    double steps_ = 0, spent_ = 0;           // seconds for these, and of work before this picture,
    double taken_ = 0;                       // and of that of others before it (go_with),
    bool waits_ = false;                     // who are not through with theirs,
    double begun_picture_ = 0;               // which began then
    // For the log:
    struct Count {
        int ready = 0, late = 0;             // so many rooms got ready, and so many of them in front of the player,
        double work = 0, longest_work = 0;   // in so many seconds of work, and the most for a single one.
        double longest_seen = 0;             // The longest time that somebody saw one that was not ready,
        int changed = 0;                     // and so many got ready once more in front of him because some of their tiles had changed,
        double longest_change = 0;           // the longest time for that
    } count_;
    double longest_ = 0, last_picture_ = 0;  // the longest portion, and when the last picture began
    std::vector<Begun> begun_;
    std::vector<std::string> news_;
};

}  // namespace beyond
