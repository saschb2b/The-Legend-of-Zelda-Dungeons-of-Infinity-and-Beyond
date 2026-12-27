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
#include "view/draughts.h"
#include "view/effects.h"
#include "view/fringe.h"
#include "view/lens.h"
#include "view/lighting.h"
#include "view/quality_choice.h"
#include "view/rooms.h"
#include "view/scene.h"
#include "view/shader_set.h"
#include "view/shown_part.h"
#include "view/signs.h"
#include "view/staging.h"
#include "view/stairwell.h"
#include "view/steady_time.h"
#include "view/things.h"
#include "view/tossing.h"
#include "view/wide_forest.h"
#include "view/window_picture.h"
#include "view/workshop.h"
#include "world/picture.h"

namespace beyond {

class FlatKinds;
class Kinds;
class World;

class HdView {
public:
    // Takes its place in Picture::other. All of them have to stay as long as the view.
    HdView(World& world, Drawing& drawing, Picture& picture);
    ~HdView();
    HdView(const HdView&) = delete;
    HdView& operator=(const HdView&) = delete;

    bool ready() const { return things_.complete(); }  // whether this game can be shown like that
    bool on() const { return on_; }                    // whether the present picture is
    bool shines() const { return on_ && is_full(quality_); }  // and whether what lies on a floor can have light of its own there

    ShaderSet& shaders() { return shaders_; }          // for another view that draws in the same way

    // global.NovaHDQuality is the player's choice: 1 smallest, 2 light, 3 full, 4 best, 0 to leave it to this.
    QualityChoice choice;
    static const char* name_of(Quality quality);  // "High", in the words of the options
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
    // What has come over the forest of the fireworks since the last question (fireworks.h), by the clock of the title's place or by the own one.
    bool hear(int64_t time, Fireworks::Sound& sound) { return ear_.hear({time, lighting_.since_new_year()}, sound); }
    bool hear(Fireworks::Sound& sound) { return on_ && lighting_.has_fireworks() && ear_.hear({time_, lighting_.since_new_year()}, sound, !lighting_.rain()); }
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
    // So many seconds the last picture took longer to see how long one takes, for the log.
    double take_measuring() { return std::exchange(measuring_, 0); }

    // --- Pictures between two steps of the game (between.h) ----------------------------------------------------------
    // Before the first picture of a step
    void show_part(const ShownPart& part);
    void keep_still(bool still) { lighting_.keep_still(still); }  // whether the player has asked the system for less movement
    // Another one of the same step. What lies over the rooms is drawn as it was, so no script runs. False if there cannot be one now, and then the last
    // one stays.
    bool draw_again(double much);
    void work_ahead(double seconds);
    // Whether something glides in the present picture. Where something else than the rooms is to be seen there are none in between.
    bool can_glide() const;
    size_t between_memory() const { return between_.memory() + effects_.memory() + signs_.memory() + graphics_.rest_memory(); }  // that is kept for them

    // --- For the game's scripts, in pixels of the flat picture -------------------------------------------------------
    // For this picture: a page covers the rooms, or nobody sees it at all. So where nothing moves more of them can get ready.
    void rest(bool is_dark) { covered_ = is_dark ? Workshop::Sight::kNothing : Workshop::Sight::kPage; }
    // Where the picture shows a point of the floor.
    TiltedCamera::Point point(double x, double y) const;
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
    // How large the flame is in the lantern that he has at his belt, from 0 to 1 (NovaLantern.gml).
    double lantern() const { return on_ ? static_cast<double>((stair() != 0 ? stairwell_.lighting() : lighting_).lantern()) : 0; }
    // How much of the light at the edges of the picture goes on beside it, or above and below it, from 0 to 1.
    double light_beside(bool is_beside) const;
    // What the window shows around the game's picture, for a rectangle that is the whole window. False if there is nothing.
    bool draw_around(const Rectangle& window);
    bool fills_window() const { return is_drawn_around_; }  // whether it has done so in this picture
    // Whether the window shows more of the world around the game's picture. Before the game begins: whether one with room for it would.
    bool goes_on() const { return on_ ? scene_.camera.sides() != TiltedCamera::Sides() : global(wanted_, 0) > 0.5 && wants_around(); }
    // Whether the computer has time for all that the present window could show there.
    bool has_time_around() const;

private:
    Picture::Other own_part();
    void open(Quality quality);
    void close();
    bool begin_view();
    void begin_picture();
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
    void join(Stand& stand) const;
    float staying(Instance& instance, const ThingType& type) const;
    bool is_on_stage(const Graphics::Recording& drawing) const;
    Graphics::Recording record(Layer& layer, const Element& element);
    void draw_curtain(Instance& intro);
    void darken(double much);  // the whole picture, black at 1
    Rectangle own_picture() const;
    void end();
    void stir();
    void focus();
    Rectangle laid_out() const;
    void draw_picture();
    float early() const;
    void draw_rooms(float early);
    void look_back(float early);
    void finish(int scene, const TiltedCamera& camera, const Lighting& lighting, const Stage& stage, const Rectangle& to, float early = 0);
    void play_games();
    double draw_timed();
    struct Step {
        Quality quality = Quality::kSmallest;
        int scale = 0;                  // pixels for one of the game that there is time for
    };
    Step next_step(const Size& shown);
    bool can_draw(Quality quality) const;
    Size shown_size() const;
    Placing placing(const Size& shown) const;
    bool look_around(const TiltedCamera::Sides& more);
    TiltedCamera::Sides beside(const Size& shown);
    bool has_room_for(const TiltedCamera::Sides& more) const;
    void fit_scene(const Size& shown);
    void open_forest(int floor);
    TiltedCamera::Point place_of_camera() const;
    void set_detail(Graphics::Detail detail);
    TiltedCamera::Point game_camera() const;
    TiltedCamera::Point ahead() const;  // how far this view's is ahead of it, between two rooms
    bool is_low(double x, double y) const;
    double global(Name name, double otherwise) const;
    bool wants_around() const { return global(around_, 1) > 0.5 && has_time_around(); }

    World& world_;
    Drawing& drawing_;
    Graphics& graphics_;
    Picture& picture_;
    ShaderSet shaders_;
    RoomModels rooms_;
    ArcadeScenes games_;
    Things things_;
    Draughts draughts_;
    Lighting lighting_;
    Staging staging_;
    Stairwell stairwell_;
    Tossing tossing_;
    Effects effects_;
    Scene scene_;
    Workshop workshop_;
    Lens lens_;
    Fringe fringe_;
    const Name wanted_, wanted_quality_, blur_, room_, camera_x_, camera_y_, passes_, end_x_, end_y_, frame_, shown_width_, shown_height_, shown_left_, shown_top_, around_, leaves_, curtain_, width_, height_, palette_;
    const int pond_;                    // the object of water that is not made of tiles, or -1
    bool on_ = false;
    bool is_expecting_ = false;         // Everything is open for a game that has not begun yet,
    Placing expected_;                  // which will be shown there,
    int learnt_ = 0;                    // and so many of two parts are taken over from the scene that has painted them.
    bool is_hidden_ = false;            // Its first picture lies below one of ours (NovaFlight.gml), so its layers are laid and the rest is left out
    double left_ = 0, top_ = 0;         // the corner of what the game's camera shows, where the finished picture has its place
    double place_x_ = 0, place_y_ = 0;  // The same for what this view shows, which is ahead of it between two rooms
    bool jumped_ = true;                // the game's camera is somewhere else than in the last picture, so nothing eases over
    Quality quality_ = Quality::kSmallest;
    int scale_ = 0;                     // pixels for one of the game that there is time for,
    int window_scale_ = 0;              // and as many as the window could show
    int own_ = -1;                      // the player's choice that they come from
    Fitting fitting_;                   // what comes of that,
    WideForest forest_;                 // around the rooms of the first floor
    WindowPicture window_;              // what the window shows around the game's picture,
    bool shows_around_ = false;         // whether there is time for that,
    bool is_drawn_around_ = false;      // whether a script has drawn it,
    Size window_size_;                  // and how large that is
    std::optional<Picture::Whole> told_in_;  // as it was when a script has said where the game's picture lies in it
    int unchanged_ = 0;                 // since so many pictures
    Size told_;                         // and the size of the scene that somebody has asked for last
    Graphics::Detail detail_;           // of the game's surfaces for the finished picture
    int64_t last_ = 0;                  // the view's clock at the last picture (Staging::now),
    int passed_ = 1;                    // and how far it went on since then (passed.h)
    int64_t time_ = 0;                  // of all that moves by itself, in steps
    Fireworks::Ear ear_;                // for one part of that
    int untimed_ = 0;                   // pictures since the last one that was timed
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
    std::optional<Graphics::Settings> place_;  // which was drawn there
    // While the layers are drawn:
    int floor_ = 0;                     // the flat picture that they belong to, Atlas::kPlaces above the ceiling
    const Layer* floors_[4] = {};       // the layers with which the next one begins, and the last one
    bool inside_ = false;               // the Draw event of a single thing runs,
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
    std::vector<Stand> stands_;         // what stands in this picture
    std::vector<Fall> falls_;
    std::vector<Graphics::Recording> over_;  // what is drawn above the ceiling and stands nowhere: it stays flat
    std::vector<uint32_t> covers_;      // the colours of what of that covers the whole picture
    std::vector<Drawn> pieces_;         // what a thing drew, before it began to cover the picture
    // Only there once somebody has asked what the pixels are:
    std::unique_ptr<Kinds> kinds_;
    std::unique_ptr<FlatKinds> flat_kinds_;
    bool shows_kinds_ = false;
};

}  // namespace beyond
