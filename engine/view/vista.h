// The place of the title, which stays behind the main menu: our own view of a scene that is no room of the game (clearing.h). It has a camera
// of its own, lower than the game's, so that one sees the front of the castle, and a sky (backdrop.h).
//
// The scripts say in every step how it looks. What stands in it is drawn by them, too.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "draw/drawing.h"
#include "world/picture.h"
#include "view/backdrop.h"
#include "view/castle.h"
#include "view/clearing.h"
#include "view/effects.h"
#include "view/fitting.h"
#include "view/lens.h"
#include "view/lighting.h"
#include "view/quality_choice.h"
#include "view/rooms.h"
#include "view/scene.h"
#include "view/shader_set.h"
#include "view/stage.h"
#include "view/weather.h"

namespace beyond {

class World;

class Vista {
public:
    // All of them have to stay as long as the place. It shares the shaders and the choice of a quality with the view of the rooms.
    Vista(World& world, Drawing& drawing, Picture& picture, ShaderSet& shaders, QualityChoice& choice);
    ~Vista();
    Vista(const Vista&) = delete;
    Vista& operator=(const Vista&) = delete;

    struct View {
        double x = 352, y = 50, z = 38;       // the point in the middle of the picture
        double tilt = 61, away = 1000;        // as in TiltedCamera::Shot
        double width = 400, height = 300;     // so much of the place it shows, in pixels of the game
        double storm = 0;                     // from 0 to 1
        double open = 1;                      // how far the clouds are away from the moon
        double moon = 0;                      // and how far that is beside its place
        double flash = 0;                     // of lightning,
        double bolt = 0, bolt_at = 0;         // how bright that is itself, how far beside the middle,
        double strike = 0;                    // and which one
        double lamps = 1;                     // how bright the fires and the hero's lamp are
        double first = 0.30, last = 1;        // the rows that are sharp
        double blur = 0.5;                    // how much the others are not
        double time = 0;                      // in steps
    };

    // Before every picture, with the size of the window and the player's own choice of a quality, 0 for none. The first time it makes
    // everything, and again in another window. What the program finds out about the computer counts only while `unseen`. False if there is nothing
    // to see yet: the shaders are translated between the pictures until then, and a computer that nobody knows is measured. Nobody waits long for a
    // better quality. It comes later, behind a page of the menu.
    bool open(const Size& window, int own, bool unseen);
    void close();
    // The canvas for such a window: as many pixels as it has if there is time for them (`steps` as in fitting.h), fewer in the lighter
    // qualities, more in the best one.
    static Size canvas_for(const Size& window, Quality quality, int steps);
    static double unit_of(const Size& window) { return std::min(window.width / 400.0, window.height / 300.0); }  // its pixels for one of the game
    bool is_open() const { return is_open_; }

    // Between these two the hero is drawn as in a flat picture, with his feet at this place. His lamp is `aside` of that and so high.
    void begin_hero();
    void end_hero(double feet_x, double feet_y, double lamp_aside, double lamp_high);

    // Draws the scene on its canvas. Not while a surface is being drawn that is shown in this picture.
    void draw(const View& view);
    // Brings it to a part of what is being drawn now.
    void show(const Rectangle& to);

private:
    void ask_for_shaders(Quality best, bool is_wanted);
    std::vector<int> own_shaders(Quality quality);
    void fit(const Size& window, Quality quality);
    void measure();
    void wait();
    void draw_scene();
    void lay_board();
    void fill_moat();
    void look(const View& view);
    void light(const View& view);
    void add_fire(double x, double y, double z);
    void draw_behind();
    void draw_gleams();

    Drawing& drawing_;
    Graphics& graphics_;
    Picture& picture_;
    ShaderSet& shaders_;
    QualityChoice& choice_;
    RoomModels rooms_;
    Lighting lighting_;
    Stage stage_;
    Effects effects_;
    Weather weather_;
    Scene scene_;
    Lens lens_;
    Backdrop backdrop_;
    const std::vector<Torch> torches_;
    const std::vector<LitWindow> windows_;
    const int ground_sprite_, sky_sprite_;
    int gleam_ = -1;
    bool is_open_ = false, has_board_ = false;
    bool waits_ = false;                // the title does not go on until this is there
    bool is_unsettled_ = false;         // nobody knows yet which quality suits this computer, or that one is not open yet
    Quality quality_ = Quality::kSmallest;
    int own_ = 0;                       // the player's choice
    Size window_, size_;                // and that of the canvas
    double begun_ = 0, last_ = 0;       // when a picture began whose time is taken, and when the last one was shown
    double measured_ = 0;               // seconds, before anything was known about the computer
    int pictures_ = 0;
    View view_;
    TiltedCamera home_;
    int canvas_ = 0;                    // of the last picture
    std::vector<Stand> stands_;
    const std::vector<Fall> falls_;
    Stand hero_;
    double lamp_x_ = 0, lamp_y_ = 0, lamp_z_ = 0;
    ThingType figure_, fire_;
};

}  // namespace beyond
