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
#include "view/lens.h"
#include "view/lighting.h"
#include "view/moment.h"
#include "view/quality_choice.h"
#include "view/rooms.h"
#include "view/scene.h"
#include "view/shader_set.h"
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

    // global.NovaHDQuality is the player's choice: 1 smallest, 2 light, 3 full, 0 to leave it to this.
    QualityChoice choice;
    std::string report() const;  // what the last pictures were drawn with, for --time

    // --- For the game's scripts, in pixels of the flat picture -------------------------------------------------------
    // Where the picture shows a point of the upper floor.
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
    void open(int scale, Quality quality);
    void close();
    bool begin_view();
    void begin_picture();
    void before(const Layer& layer);
    void after(const Layer& layer);
    bool take(Layer& layer, const Element& element);
    bool take_tiles(const Layer& layer, TileMapThing& tiles);
    bool take_instance(Layer& layer, const Element& element);
    bool find_open(const Instance& instance, Stand& stand) const;
    void find_ceiling(double top, Stand& stand) const;
    void join(Stand& stand) const;
    Graphics::Recording record(Layer& layer, const Element& element);
    void draw_curtain(Instance& intro);
    void end();
    void draw_picture();
    double draw_timed();
    Quality next_quality();
    int fitting_scale() const;
    void set_detail(float detail);
    TiltedCamera::Point game_camera() const;
    double global(Name name, double otherwise) const;

    World& world_;
    Graphics& graphics_;
    Picture& picture_;
    ShaderSet shaders_;
    RoomModels rooms_;
    Things things_;
    Lighting lighting_;
    Moment moment_;
    Scene scene_;
    Lens lens_;
    const Name wanted_, wanted_quality_, blur_, room_, camera_x_, camera_y_, frame_, curtain_;
    bool on_ = false;
    bool jumped_ = true;                // the game's camera is somewhere else than in the last picture, so nothing eases over
    Quality quality_ = Quality::kSmallest;
    int scale_ = 0;                     // pixels of the scene for one of the game
    int64_t pictures_ = 0;
    int place_ = -1;                    // the room of the last picture, on whatever floor
    bool tested_ = false;               // the last picture was drawn a few times to see how long that takes
    Stopwatch watch_;
    double last_picture_ = 0;           // when it was drawn, in seconds
    // While the layers are drawn:
    int floor_ = 0;                     // the flat picture that they belong to, Atlas::kPlaces above the ceiling
    const Layer* floors_[4] = {};       // the layers with which the next one begins, and the last one
    const Layer* wet_[4] = {};          // the layers that can have water: two floors and their pools
    bool inside_ = false;               // the Draw event of a single thing runs
    std::vector<Stand> stands_;         // what stands in this picture
    std::vector<Graphics::Recording> over_;  // what is drawn above the ceiling and stands nowhere: it stays flat
    std::vector<Graphics::Recording> uncovered_;  // what a thing drew before it began to cover the picture
};

}  // namespace beyond
