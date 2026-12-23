// The HD-2D view: the room becomes a raised model under a tilted camera, and its sprites stand upright in the light of its lamps
// (docs/VIEW.md).
//
// The game draws as always. While its layers are drawn, this view collects the flat pictures of the floors and what every single
// thing draws. After the last layer it makes its own picture of all that, in place of the flat one. So the scripts run exactly as
// often and in the same order as without it.
#pragma once

#include <cstdint>
#include <vector>

#include "core/stopwatch.h"
#include "draw/drawing.h"
#include "script/names.h"
#include "view/effects.h"
#include "view/lens.h"
#include "view/lighting.h"
#include "view/moment.h"
#include "view/quality_choice.h"
#include "view/rooms.h"
#include "view/scene.h"
#include "view/shader_set.h"
#include "view/staging.h"
#include "view/things.h"
#include "world/picture.h"

namespace beyond {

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

    ShaderSet& shaders() { return shaders_; }          // for another view that draws in the same way

    // global.NovaHDQuality is the player's choice: 1 smallest, 2 light, 3 full, 4 best, 0 to leave it to this.
    QualityChoice choice;
    std::string report() const;  // what the last pictures were drawn with, for --time

    // --- For the game's scripts, in pixels of the flat picture -------------------------------------------------------
    // Where the picture shows a point of the floor.
    TiltedCamera::Point point(double x, double y) const;
    // How a flat picture beside a point of the room has to be scaled and then moved to appear where this view shows that point.
    TiltedCamera::Point follow(double x, double y) const;
    // The same for what is drawn in the coordinates of the room.
    Matrix shift(double x, double y) const;
    // Where the player's picture, moved like that, shows a point of the room.
    TiltedCamera::Point beside(double x, double y) const;
    // Around something that covers the whole picture. It lies over the finished one, so that it keeps the colour the game gave it.
    void cover();
    void uncover();

private:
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
    void turn_to(Things::Piece piece, int sprite = -1, double x = 0, double y = 0);
    void end_piece();
    void join(Stand& stand) const;
    Graphics::Recording record(Layer& layer, const Element& element);
    void draw_curtain(Instance& intro);
    void end();
    void focus();
    void draw_picture();
    double draw_timed();
    struct Step {
        Quality quality = Quality::kSmallest;
        int scale = 0;                  // pixels for one of the game that there is time for
        bool operator!=(const Step& other) const { return quality != other.quality || scale != other.scale; }
    };
    Step next_step(const Size& shown);
    Size shown_size() const;
    void set_detail(Graphics::Detail detail);
    TiltedCamera::Point game_camera() const;
    bool is_low(double x, double y) const;
    double global(Name name, double otherwise) const;

    World& world_;
    Drawing& drawing_;
    Graphics& graphics_;
    Picture& picture_;
    ShaderSet shaders_;
    RoomModels rooms_;
    Things things_;
    Lighting lighting_;
    Moment moment_;
    Staging staging_;
    Effects effects_;
    Scene scene_;
    Lens lens_;
    const Name wanted_, wanted_quality_, blur_, room_, camera_x_, camera_y_, frame_, shown_width_, shown_height_, curtain_, width_, height_, palette_;
    const int pond_;                    // the object of water that is not made of tiles, or -1
    bool on_ = false;
    bool jumped_ = true;                // the game's camera is somewhere else than in the last picture, so nothing eases over
    Quality quality_ = Quality::kSmallest;
    int scale_ = 0;                     // pixels for one of the game that there is time for,
    int window_scale_ = 0;              // and as many as the window could show
    Fitting fitting_;                   // what comes of that
    int64_t pictures_ = 0;
    int place_ = -1;                    // the room of the last picture, on whatever floor
    bool tested_ = false;               // the last picture was drawn a few times to see how long that takes
    Stopwatch watch_;
    double last_picture_ = 0;           // when it was drawn, in seconds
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
        int sprite = -1;                // of a link,
        double x = 0, y = 0;            // and its place
    };
    int guest_ = -1;                    // The sprite of somebody else whom it shows, or -1,
    const ThingType* type_ = nullptr;   // what the thing is,
    Drawn piece_;                       // and which piece of it is being drawn
    bool sky_ = false;                  // the night sky is below the upper floor
    std::vector<Stand> stands_;         // what stands in this picture
    std::vector<Fall> falls_;
    std::vector<Graphics::Recording> over_;  // what is drawn above the ceiling and stands nowhere: it stays flat
    std::vector<Drawn> pieces_;         // what a thing drew, before it began to cover the picture
};

}  // namespace beyond
