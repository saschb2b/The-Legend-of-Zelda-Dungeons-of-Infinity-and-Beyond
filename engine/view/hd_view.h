// The HD-2D view: the room becomes a raised model under a tilted camera, and its sprites stand upright in the light of its lamps
// (docs/VIEW.md).
//
// The game draws as always. While its layers are drawn, this view collects the flat pictures of the floors and what every single
// thing draws. After the last layer it makes its own picture of all that, in place of the flat one. So the scripts run exactly as
// often and in the same order as without it.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "core/stopwatch.h"
#include "draw/drawing.h"
#include "script/names.h"
#include "view/between.h"
#include "view/broken_things.h"
#include "view/draughts.h"
#include "view/effects.h"
#include "view/feet.h"
#include "view/follower.h"
#include "view/fringe.h"
#include "view/hen.h"
#include "view/pool_game.h"
#include "view/ice_game.h"
#include "view/heroes.h"
#include "view/horizon.h"
#include "view/leaps.h"
#include "view/lens.h"
#include "view/lighting.h"
#include "view/quality_choice.h"
#include "view/remembered.h"
#include "view/rocking.h"
#include "view/rooms.h"
#include "view/scene.h"
#include "view/shader_set.h"
#include "view/sides.h"
#include "view/shown_part.h"
#include "view/signs.h"
#include "view/staging.h"
#include "view/strikes.h"
#include "view/stairwell.h"
#include "view/steady_time.h"
#include "view/storey_walker.h"
#include "view/things.h"
#include "view/tossing.h"
#include "view/wide_forest.h"
#include "view/window_picture.h"
#include "view/workshop.h"
#include "world/picture.h"

namespace beyond {

class FlatKinds;
class Miniature;
class Kinds;
class World;

class HdView {
public:
    // Takes its place in Picture::other. All of them have to stay as long as the view. A second one beside `first` in the same window draws with the shaders
    // of that one, which has to stay as well: the driver would take seconds to translate all of them once more.
    HdView(World& world, Drawing& drawing, Picture& picture, HdView* first = nullptr);
    ~HdView();
    HdView(const HdView&) = delete;
    HdView& operator=(const HdView&) = delete;

    void leave_game();  // no floor, lights or effects of the last game
    // A replacement may occur in a held room, in a reflection or in the chest cache.
    void reload_models() { if (on_) { rooms_.clear(); open(quality_); } }
    bool ready() const { return things_.complete(); }  // whether this game can be shown like that
    bool wants_rooms() const;  // the next picture opens a room, even before the first one has been drawn
    bool on() const { return on_; }                    // whether the present picture is
    bool shines() const { return on_ && is_full(quality_); }  // and whether what lies on a floor can have light of its own there
    // Whether it can also show rooms from behind the player here: that takes a graphics chip, depths, and larger flat pictures.
    bool follows() const {
        return graphics_.has_depths() && graphics_.largest_texture() >= Atlas::kColumns * Atlas::around(is_full(quality_)) && (choice.has_chip() || !choice.on());
    }

    // Whether that would be too much for sixty pictures a second in the light quality (1), and even for thirty (2), going by the last picture that was timed.
    // Nobody knows before.
    int strains() const;

    ShaderSet& shaders() { return shaders_; }          // for another view that draws in the same way
    bool shows_water() const { return on_ && shows_water_; }  // Where several draw with them, the beds wait for all of these (ShaderSet::lay_beds)
    const RoomModels& rooms() const { return rooms_; }
    const Water& water() const { return scene_.water; }

    // global.NovaHDQuality is the player's choice: 1 smallest, 2 light, 3 full, 4 best, 0 to leave it to this.
    QualityChoice choice;
    static const char* name_of(Quality quality);  // "High", in the words of the options
    int wanted_quality() const;  // -1 for flat, 0 for automatic, 1 to 4 for a choice
    std::string looks() const;   // "High, automatic"
    std::string report() const;  // what the last pictures were drawn with, for --time and the log
    Quality quality() const { return quality_; }         // of the present picture, if it is on,
    const Size& size() const { return fitting_.scene; }  // the pixels of its scene,
    int scale() const { return scale_; }                 // so many in a row for one of the game,
    int window_scale() const { return window_scale_; }   // and as many as the window could show
    // Whether the rooms are in the dark, as between two floors. Nobody sees what happens there, or how long it takes.
    bool is_black() const { return on_ && staging_.stage().is_black(); }
    // Whether the scene has one pixel for each of the game (fitting.h), and its size, if that is not the one of the last question.
    bool is_coarse() const { return quality_ == Quality::kSmallest && fitting_.scene.height <= Scene::kHeight; }
    // Every place that opens the rooms asks this. With another answer all of them are thrown away.
    Fineness fineness() const { return {is_full(quality_) || from_behind_, is_full(quality_), quality_ == Quality::kSmallest && !from_behind_}; }
    bool take_size(Size& scene);
    void go_on_at(int64_t time) { time_ = time; }  // where another view has got to with its wind and its rain
    // The first room of an adventure is the one that the title shows. So before there is a game this makes what its first picture there needs, a
    // portion each time. `known` is a scene that has painted a part of it already, and so large the game will show its room, with its corner there in the
    // window. Below 0 that is in the middle. A saved run goes on somewhere else: for that it does the same as soon as the game has made its floor. False if
    // there was nothing to do.
    bool expect(const KeptFloor& kept, const RoomModels& rooms, const Scene& scene, const Size& shown, int left, int top);
    // From the next picture on only what everything in it is (kinds.h), also in the flat view. For tools.
    void show_kinds(bool on);
    // Where rooms get ready ahead. It wants to know how long the program is busy with each picture.
    Workshop& workshop() { return workshop_; }
    const Workshop& workshop() const { return workshop_; }
    // What has come over the forest of the fireworks since the last question (fireworks.h), by the clock of the title's place or by the own one.
    bool hear(int64_t time, Fireworks::Sound& sound) { return ear_.hear({time, lighting_.since_new_year()}, sound); }
    bool hear(Fireworks::Sound& sound) { return on_ && lighting_.has_fireworks() && ear_.hear({time_, lighting_.since_new_year()}, sound, !lighting_.rain()); }
    // For a second one, beside `first` in the same window: drawn in the same quality, with the same time for wind, rain and fire, and as calm.
    void go_with(const HdView& first);
    void take_up_shaders() { shaders_.take_up(chosen_); }  // before it goes on after another one that draws with them
    // It has not been drawn for a while, so nothing eases over in its next picture. On the ground all is as in that one, which has been drawn in its place.
    void come_back(const HdView& last) {
        jumped_ = true;
        settle();
        scene_.take_fog(last.scene_);
        for (int hero = 0; hero < Heroes::kMost; hero++) take_ways(last, hero);
    }
    void take_ways(const HdView& other, int hero) {  // where this one has walked, and how wet he is
        scene_.take_ways(other.scene_, hero);
        effects_.take_player(other.effects_, hero);
    }
    // In place of a picture, while its hero is in that of `first`: everything gets ready for one of this size, a portion each time, and stays so. Then his own is
    // there at once when the window opens for him.
    void get_ready(const HdView& first, const Size& shown);
    // The game's picture is on its way to another place in the window, and gets larger or smaller there. It keeps its pixels, and the camera shows all the time
    // what it does at both ends, so that no other canvases are needed until it rests.
    struct Travel {
        Placing now, from, to;
        Size kept;  // so many pixels its picture has all the time
    };
    void travel(const std::optional<Travel>& travel);
    // Its window has another shape from the next picture on, and keeps that: nobody pulls at the edges. The scripts have said already how large the game's picture
    // is in this one.
    void settle() {
        is_settled_ = true;
        told_in_.reset();
    }
    void reserve(const TiltedCamera::Sides& more) { reserved_ = more; }  // So much it may show beside the game's picture in a moment, without another word
    // What has come to lie on the floors in the last picture of another one (remembered.h). `has_drawn`: this one has just drawn its own.
    void hear_from(const HdView& other, bool has_drawn) {
        if (other.on_) remembered_.hear(other.remembered_.news(), has_drawn && on_);
    }
    // Light that the scripts want in its rooms from the next picture on.
    void set_shines(const std::vector<Shine>& shines) { staging_.asked_for = shines; }
    // A piece of something broken that has just met the floor (broken_things.h)
    bool hear(BrokenThings::Clink& clink);
    Storm::Sound rain_sound() const;
    double heard_rain() const { return on_ ? static_cast<double>(lighting_.heard_rain()) : 0; }  // of a shower in the village (hours.h), from 0 to 1
    // Whether one hears the water that the storm brings into the sewers (storm_drain.h), and whether it has begun to come since the last question.
    bool hears_storm() const { return on_ && lighting_.hears_storm(); }
    bool roars() { return lighting_.take_roar(); }
    // For how long the program has to draw pictures without a step of the game.
    Linger& linger() { return staging_.linger; }
    const Linger& linger() const { return staging_.linger; }
    // What the last picture was made of, for tests (tests/view_owners.cpp).
    struct Parts {
        const std::vector<Stand>& stands;
        const RoomModels& rooms;
        const Lighting& lighting;
        const Scene& scene;
    };
    Parts parts() const { return {stands_, rooms_, lighting_, scene_}; }
    // Somebody wants to know how long a picture takes: the next one is drawn again and again for a moment, and all of these times go there. Nobody may be
    // looking.
    void time_next(SteadyTime& times) { asked_ = &times; }
    void driver_busy(bool busy) { driver_busy_ = busy; }  // leave the other context's first drawings out of the samples
    // So many seconds the last picture took longer to see how long one takes, for the log.
    double take_measuring() { return std::exchange(measuring_, 0); }

    // --- Pictures between two steps of the game (between.h) ----------------------------------------------------------
    // Before the first picture of a step
    void show_part(const ShownPart& part);
    void keep_still(bool still) { lighting_.keep_still(keeps_still_ = still); }  // whether the player has asked the system for less movement
    // Another one of the same step. What lies over the rooms is drawn as it was, so no script runs. False if there cannot be one now, and then the last
    // one stays.
    bool draw_again(double much);
    void work_ahead(double seconds);
    // Whether something glides in the present picture. Where something else than the rooms is to be seen there are none in between.
    bool can_glide() const { return part_.glides && shows_rooms(); }
    bool shows_rooms() const;  // whether the last picture had some
    // There is no time for all pictures that the display could show. The eye behind the player then does without the pixels that it has more than that.
    // False if it has none.
    bool draw_less();
    size_t between_memory() const { return between_.memory() + effects_.memory() + signs_.memory(); }  // that is kept for them, beside Graphics::rest_memory()

    // --- For the game's scripts, in pixels of the flat picture -------------------------------------------------------
    // For this picture: a page covers the rooms, or nobody sees it at all. So where nothing moves more of them can get ready.
    void rest(bool is_dark) { covered_ = is_dark ? Workshop::Sight::kNothing : Workshop::Sight::kPage; }
    // Where the picture shows a point of the floor.
    TiltedCamera::Point point(double x, double y) const;
    double dodges() const { return from_behind_ ? scene_.dodges() : 0; }  // Scene::dodges
    bool hides(double x, double y) const { return on_ && from_behind_ && scene_.is_behind_wall(x, y); }  // a wall or a house stands before that place
    // How much one sees of a place on the floor, from 0 to 1: in a dark room only what a light reaches.
    double shown_at(double x, double y) const { return on_ ? static_cast<double>(lighting_.shown_at(x, y)) : 1; }
    // Something comes at the player from there. If the eye behind him does not see it, its shadow or its light falls into the picture (strikes.h).
    void strike(int who, double x, double y, double near, bool shines);
    // How a flat picture beside a point of the room has to be scaled and then moved to appear where this view shows that point.
    TiltedCamera::Point follow(double x, double y) const;
    // The same for what is drawn in the coordinates of the room.
    Matrix shift(double x, double y) const;
    // Where the player's picture, moved like that, shows a point of the room.
    TiltedCamera::Point beside(double x, double y) const;
    // Around what is written beside something in the rooms, in this box of the window (signs.h).
    void tie(int whose, int which, const Signs::Box& box);
    void untie();
    // Gives a new surface for the finished picture as many pixels as that has in the window, and room for light that is brighter than white if that has
    // some. It would get them anyway before the next picture.
    void fit(int surface);
    // Around something that covers the whole picture. It lies over the finished one, so that it keeps the colour the game gave it.
    void cover();
    void uncover();
    // How far the player has walked on the stair between two floors (stairwell.h), below 0 if that leads down to the left. 0: he is not there.
    double stair() const;
    // How large the flame is in the lantern that this one of the players has at his belt, from 0 to 1 (NovaLantern.gml).
    double lantern(int hero) const { return on_ ? static_cast<double>((stair() != 0 ? stairwell_.lighting() : lighting_).lantern(hero)) : 0; }
    // How much of the light at the edges of the picture goes on beside it, or above and below it, from 0 to 1.
    double light_beside(bool is_beside) const;
    // So many quarters of a turn to the right of the north somebody at this place is seen (sides.h). 0 for the game's own eye.
    int quarter_of(int instance, double x, double y) { return on_ && from_behind_ ? sides_.quarter(instance, x, y, scene_.camera) : 0; }
    // From which side one hears somebody then: from the left (-1) to the right (1). 0 for whoever has no place around him.
    double side_of(const Instance& who) const;
    // What the window shows around the game's picture, for a rectangle that is the whole window. False if there is nothing.
    bool draw_around(const Rectangle& window);
    bool fills_window() const { return is_drawn_around_; }  // whether it has done so in this picture
    // Whether the window shows more of the world around the game's picture. Before the game begins: whether one with room for it would.
    bool goes_on() const { return on_ ? scene_.camera.sides() != TiltedCamera::Sides() : wants_hd() && wants_around(); }
    bool is_full_view() const { return global(extended_view_, 0) < 0.5; }  // the opening flight uses the same focus and edge light
    // Whether the computer has time for all that the present window could show there.
    bool has_time_around() const;

private:
    bool wants_hd() const;
    Picture::Other own_part();
    void open(Quality quality);
    void open_canvases(Quality quality, bool is_other_shape);
    void open_lens();
    void keep_old_view();
    void show_old_view(const Rectangle& to, float early);
    void drop_old_view();
    void close();
    void pass_time();
    bool begin_view();
    void begin_picture();
    void ask_around(Quality quality);
    void before(const Layer& layer);
    void after(const Layer& layer);
    bool take(Layer& layer, const Element& element);
    bool take_tiles(const Layer& layer, TileMapThing& tiles);
    bool take_instance(Layer& layer, const Element& element);
    bool leave_out(int sprite, double x, double y);
    bool draw_cutting();
    void lay_piece(Layer& layer, const Element& element, const FloorPiece& piece);
    void turn_to(Things::Piece piece, int sprite = -1, double x = 0, double y = 0);
    void end_piece();
    int join(Stand& stand) const;
    float staying(Instance& instance, const ThingType& type) const;
    bool is_on_stage(const Graphics::Recording& drawing) const;
    Graphics::Recording record(Layer& layer, const Element& element);
    void draw_curtain(Instance& intro);
    void darken(double much);  // the whole picture, black at 1
    Rectangle own_picture() const;
    void end();
    void find_heroes();
    void find_feet();
    void remember();
    void rock();
    void focus();
    void go_close(const Stage::Close& close);
    void show_side();
    void look_from_behind();
    void look_ahead(const Instance& link, const TiltedCamera& before);
    Rectangle laid_out() const;
    void draw_picture();
    float early() const;
    void draw_rooms(float early);
    void look_back(float early);
    void finish(int scene, const TiltedCamera& camera, const Lighting& lighting, const Stage& stage, const Rectangle& to, float early = 0, float light = 1);
    void play_games();
    double draw_timed();
    struct Step {
        Quality quality = Quality::kSmallest;
        int scale = 0;                  // pixels for one of the game that there is time for
    };
    Step next_step(const Size& shown);
    bool can_draw(Quality quality) const;
    Size shown_size() const;
    bool is_told() const;  // whether a script has said so for a window like this one
    Placing placing(const Size& shown) const;
    bool look_around(const TiltedCamera::Sides& more);
    TiltedCamera::Sides beside(const Size& shown);
    bool has_room_for(const TiltedCamera::Sides& more) const;
    void fit_scene(const Size& shown);
    void open_forest(int floor);
    RoomSlide door_slide() const;
    TiltedCamera::Point on_stage(double x, double y, double height) const;
    TiltedCamera::Point place_of_camera() const;
    bool fixed_rooms() const { return !from_behind_ && rooms_.level().floor() > 0 && global(motion_, 0) != 2; }
    void set_detail(Graphics::Detail detail);
    TiltedCamera::Point game_camera() const;
    double narrow() const { return static_cast<double>(Scene::kWidth) / scene_.camera.width(); }  // The scripts measure every picture as if it was the game's.
    TiltedCamera::Point ahead() const;  // how far this view's is ahead of it, between two rooms
    bool is_low(double x, double y) const;
    double global(Name name, double otherwise) const;
    bool wants_around() const { return global(around_, 1) > 0.5 && global(extended_view_, 0) < 1.5 && has_time_around(); }

    World& world_;
    Drawing& drawing_;
    Graphics& graphics_;
    Picture& picture_;
    const std::unique_ptr<ShaderSet> own_shaders_;  // none for a second one
    ShaderSet& shaders_;
    RoomModels rooms_;
    ArcadeScenes games_;
    StoreyWalker walker_;
    Things things_;
#if defined(__3DS__)
    std::unique_ptr<Miniature> miniature_;
#endif
    Draughts draughts_;
    Lighting lighting_;
    Staging staging_;
    Stairwell stairwell_;
    Tossing tossing_;
    Leaps leaps_;
    Hen hen_;
    PoolGame pool_;
    IceGame ice_;
    Effects effects_;
    Scene scene_;
    Workshop workshop_;
    Remembered remembered_;
    std::vector<Feet> feet_;  // of all who walk on this floor of the game
    BrokenThings broken_;
    Rocking rocking_;
    Lens lens_;
    Fringe fringe_;
    TiltedCamera game_view_;            // the game's, whichever is shown,
    Follower follower_;                 // and the other one, behind the player,
    Strikes strikes_;                   // with who comes from where it does not look
    Sides sides_;                       // which shows everybody from another side
    Horizon horizon_;                   // and sees what lies around the rooms
    bool goes_around_ = false;          // whether somebody has chosen the eye behind the player,
    bool from_behind_ = false;          // whether that is shown,
    int old_view_ = 0;                  // the room through the other lens, only while the eye changes
    int64_t changed_view_ = 0;
    Size behind_size_;                  // the whole picture before the room returns to the stage
    bool keep_sides_ = false;           // the former view fills the window for one more step
    double flown_ = 1;                  // how far the eye has come on its way there, from 0 to 1,
    bool is_fine_ = true;               // with more pixels than the largest screens have,
    double aspect_ = 16.0 / 9;          // in a picture so much wider than high
    const Name wanted_, wanted_quality_, wanted_eye_, motion_, blur_, room_, camera_x_, camera_y_, passes_, end_x_, end_y_, speed_, frame_, shown_width_, shown_height_, shown_left_, shown_top_, around_, extended_view_, leaves_, curtain_, width_, height_, palette_,
        third_, third_turn_, third_down_, third_away_, third_high_, third_view_, third_flight_, third_x_, third_y_, third_through_, third_door_, third_holds_, third_side_, third_talks_, third_off_, third_shoulder_;
    const int pond_;                    // the object of water that is not made of tiles, or -1
    bool on_ = false;
    bool is_expecting_ = false;         // Everything is open for a game that has not begun yet,
    Placing expected_;                  // which will be shown there,
    int learnt_ = 0;                    // and so many of two parts are taken over from the scene that has painted them.
    bool is_hidden_ = false;            // Its first picture lies below one of ours (NovaFlight.gml), so its layers are laid and the rest is left out
    double left_ = 0, top_ = 0;         // the corner of what the game's camera shows, where the finished picture has its place
    double stood_x_ = 0, stood_y_ = 0;  // where the player was when the eye behind him found its last place
    double place_x_ = 0, place_y_ = 0;  // The same for what this view shows, which is ahead of it between two rooms
    bool jumped_ = true;                // the game's camera is somewhere else than in the last picture, so nothing eases over
    Quality quality_ = Quality::kSmallest;
    int chosen_ = 0;                    // the shaders for that (ShaderSet::chosen)
    int scale_ = 0;                     // pixels for one of the game that there is time for,
    int window_scale_ = 0;              // and as many as the window could show
    int own_ = -1;                      // the player's choice that they come from
    Fitting fitting_;                   // what comes of that,
    WideForest forest_;                 // around the rooms of the first floor
    WindowPicture window_;              // what the window shows around the game's picture,
    bool shows_around_ = false;         // whether there is time for that,
    int extended_mode_ = -1;            // last NovaExtendedView mode seen, so changes in Options take effect at once
    bool is_drawn_around_ = false;      // whether a script has drawn it,
    Size window_size_;                  // and how large that is
    std::optional<Travel> travel_;      // where in it the game's picture is, if it moves,
    Placing all_the_way_;               // and one that shows as much as both ends of that way
    TiltedCamera::Sides reserved_;      // what it may show beside that in a moment
    bool is_settled_ = false;           // It keeps its shape from now on
    bool shows_water_ = false;          // whether there is some in the last picture
    std::optional<Picture::Whole> told_in_;  // as it was when a script has said where the game's picture lies in it
    int unchanged_ = 0;                 // the window, since so many pictures
    Size told_;                         // and the size of the scene that somebody has asked for last
    Graphics::Detail detail_;           // of the game's surfaces for the finished picture
    int64_t last_ = 0;                  // the view's clock at the last picture (Staging::now),
    int passed_ = 1;                    // and how far it went on since then (passed.h)
    int64_t time_ = 0;                  // of all that moves by itself, in steps
    Fireworks::Ear ear_;                // for one part of that
    bool driver_busy_ = false;
    int untimed_ = 0;                   // pictures since the last one that was timed,
    bool is_timed_behind_ = false;      // and whether that was one from behind him
    SteadyTime* asked_ = nullptr;       // whoever wants to know what this one takes
    Workshop::Sight covered_ = Workshop::Sight::kRooms;  // what lies over the next one,
    Workshop::Sight sight_ = Workshop::Sight::kRooms;    // and over this one
    Stopwatch watch_;
    double last_picture_ = 0;           // when it was drawn, in seconds
    double measuring_ = 0;
    Between between_;
    Signs signs_;
    ShownPart part_;                    // which one this picture shows,
    bool again_ = false;                // and whether another one of the same step was there before it,
    std::optional<Graphics::Settings> place_;  // which was drawn there,
    int rest_ = 0;                      // and the number of what lies over it (Graphics::keep_rest)
    // While the layers are drawn:
    int floor_ = 0;                     // the flat picture that they belong to, Atlas::kPlaces above the ceiling
    const Layer* floors_[4] = {};       // the layers with which the next one begins, and the last one
    bool inside_ = false;               // the Draw event of a single thing runs,
    int quarter_ = 0;                   // whose pictures are those for an eye that has turned by so many quarters
    Stand::Mark mark_;                  // and this shadow of the game's own was in it,
    struct Ripple {
        int sprite = -1;
        double y = 0;
    } ripple_;                          // or this ring around who stands in water.
    struct Drawn {
        Graphics::Recording drawing;
        Things::Piece piece = Things::kItself;
        int sprite = -1;                // of a link or a part,
        double x = 0, y = 0, below = 0;  // its place and the row of its shadow
    };
    int guest_ = -1;                    // The sprite of somebody else whom it shows, or -1,
    Things::Cutting cutting_;           // what is drawn before that or in its place,
    const ThingType* type_ = nullptr;   // what the thing is,
    Drawn piece_;                       // and which piece of it is being drawn
    bool sky_ = false;                  // the night sky is below the upper floor
    Heroes heroes_;                     // who walks in this picture,
    std::vector<Stand> stands_;         // and what stands there
    std::vector<Fall> falls_;
    std::vector<Graphics::Recording> over_;  // what is drawn above the ceiling and stands nowhere: it stays flat
    std::vector<uint32_t> covers_;      // the colours of what of that covers the whole picture
    std::vector<Drawn> pieces_;         // what a thing drew, before it began to cover the picture
    // Only there once somebody has asked what the pixels are:
    std::unique_ptr<Kinds> kinds_;
#if !defined(__3DS__)
    std::unique_ptr<FlatKinds> flat_kinds_;
#endif
    bool shows_kinds_ = false;
    bool keeps_still_ = false;
};

}  // namespace beyond
