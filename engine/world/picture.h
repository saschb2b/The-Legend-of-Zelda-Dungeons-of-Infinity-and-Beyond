// How a whole frame is drawn: the room through its views, then the application surface, then the GUI (docs/PICTURE.md, "From the
// room to the display"). It runs the drawing events and changes nothing in the world except through their scripts.
//
//     Picture picture(world, scripts, drawing);
//     picture.start(width, height);            once, after Drawing::start and before the world opens the first room
//     picture.set_window(width, height);       whenever the window has another size
//     picture.draw(microseconds);              after a step, into the framebuffer that is bound
//
// Of the world it uses the layers with their elements (world/layers.h), the room's views (world/room.h) and cameras, and it asks
// World to run the events, so that errors and lists are treated as in all other events. A room that changes in one of them
// (oInit does so in Post-Draw) changes when that kind of event is over, and the rest of the frame is left out.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "draw/drawing.h"
#include "script/instance.h"
#include "world/layers.h"
#include "world/picture_shapes.h"

namespace beyond {

class Scripts;
class World;

class Picture {
public:
    Picture(World& world, Scripts& scripts, Drawing& drawing);

    void start(int window_width, int window_height);  // in pixels
    void stop();                                      // before Drawing::stop
    void set_window(int width, int height);
    void set_bright(bool is_bright) { is_bright_ = is_bright; }  // whether what is drawn can be brighter than white (Graphics::set_bright)
    int window_width() const { return window_width_; }
    int window_height() const { return window_height_; }
    // With buttons on a touch screen that is only a part of the window (system/touch_controls.h). How large all of it is then, and where that part lies: the
    // HD-2D view goes on there. To be told after each set_window(), which takes it back.
    struct Whole {
        int width = 1, height = 1, left = 0, top = 0;
    };
    void set_whole(const Whole& whole) { whole_ = whole; }
    const Whole& whole() const { return whole_; }

    // The picture of the last step, from Pre-Draw to Draw GUI End. `time` is the game's, in microseconds. It moves animated tiles
    // and the effects that move by themselves: they start anew with the first picture of every room. At the end everything was
    // handed to OpenGL.
    void draw(int64_t time);
    // For another picture of the same step, which somebody else puts together: the window is empty again.
    void begin_again();

    // --- The application surface -------------------------------------------------------------------------------------
    // The views are drawn on it. A number as in Graphics. It has the size of the window until the game changes that.
    int application_surface() const { return application_surface_; }
    // Whether it is copied to the window before the GUI (application_surface_draw_enable).
    bool shows_application_surface = true;
    // Where that copy lies in the window: as large as possible without changing its shape.
    Rectangle application_position() const;

    // --- The GUI -----------------------------------------------------------------------------------------------------
    // display_set_gui_maximise: the GUI covers the whole window, one unit of it is so many pixels, and 0, 0 is moved by x, y. Without
    // it, or with a scale of -1, the GUI is as large as the application surface and lies where that lies.
    void maximise_gui(double across, double down, double x, double y);
    double gui_width() const;
    double gui_height() const;
    // For a script that draws it: where that lands. With `all` it goes on over the whole window, behind the buttons of a touch screen (Whole), and every place
    // keeps its coordinates.
    void view_gui(bool all = false);

    // --- For the pointer: what lies at a place of the window, given in pixels --------------------------------------------
    struct Place {
        double x = 0, y = 0;
    };
    Place window_to_gui(double x, double y) const;   // device_mouse_x_to_gui
    Place window_to_room(double x, double y) const;  // mouse_x, through the view that is seen there

    // The shapes of the sprites that scripts make.
    MadeShapes shapes;

    // The effects that fx_create has made. A script names one by its place here, and shares it with the layers that have it.
    std::vector<std::shared_ptr<Effect>> effects;

    // --- Single things -----------------------------------------------------------------------------------------------
    // draw_self, and what an instance without a Draw event does.
    void draw_self(const Instance& instance);

    // Another part of the program can draw the room in its own way, as the HD-2D view does (view/hd_view.h). It is asked at the
    // beginning of every view, room.current_view, with the target and the view set. If it wants to have a part in this one, the
    // other functions are called while the layers are drawn. Otherwise a layer costs one comparison.
    struct Other {
        void* self = nullptr;
        bool (*begin)(void* self) = nullptr;
        void (*before)(void* self, Layer& layer) = nullptr;  // of each visible layer, before its scripts run
        void (*after)(void* self, Layer& layer) = nullptr;   // when they are done
        void (*end)(void* self) = nullptr;                   // after the last layer
        // Right before a visible thing would be drawn, with the shader and everything else set. `true`: the other part has seen to
        // that. An element of the kind kInstance is an instance with its Draw event. One whose event is run by the Draw event of
        // another instance is asked about, too.
        bool (*element)(void* self, Layer& layer, const Element& element) = nullptr;
    };
    Other other;

    // For that part: what the picture does itself.
    void draw_element(Layer& layer, const Element& element);  // without asking anybody
    // For event_perform with Draw: whether the other part has seen to it.
    bool take_inner(Instance& instance);
    void run_script(const Value& script);                     // of a layer. Nothing for undefined
    int64_t time() const { return time_; }                    // since the first picture of this room, in microseconds

private:
    friend struct WholeState;
    struct GuiPlace {
        double x = 0, y = 0, across = 1, down = 1;  // the place of 0, 0 in the window, and pixels for one unit
    };
    GuiPlace gui_place() const;

    // Those that give a bool say false if the frame ends here, because the room has changed or the game has ended.
    void add_application_surface();
    void draw_frame();
    void view_window();
    void copy_application_surface();
    bool run_events(int number);  // for all instances from the farthest to the nearest
    bool end_events(int targets);
    bool draw_views();
    bool draw_layers();
    void draw_layer(Layer& layer);
    void visit_element(Layer& layer, const Element& element);
    void draw_background(const Layer& layer, const BackgroundThing& background);
    void draw_sprite(const Layer& layer, const SpriteThing& sprite);
    void draw_sequence(const Layer& layer, const SequenceThing& sequence);

    World& world_;
    Scripts& scripts_;
    Drawing& drawing_;
    int64_t began_ = 0;               // when the first picture of this room was drawn
    int64_t time_ = 0;                // since then
    bool has_began_ = false;          // whether began_ is anchored to this process's clock
    int window_width_ = 1, window_height_ = 1;
    Whole whole_;
    bool is_bright_ = false;
    int application_surface_ = 0;
    bool gui_is_maximised_ = false;
    GuiPlace maximised_;
    std::vector<int> objects_[8];     // that have Draw, Draw GUI, and the events from Draw Begin to Post-Draw
    std::vector<bool> draws_itself_;  // for each object: whether it has a Draw event
    bool watched_ = false;            // whether `other` has a part in the present view
    Layer* layer_ = nullptr;          // that is being drawn
    std::vector<Layer*> order_;       // the layers that are being drawn
    std::vector<Element> elements_;   // of one of them
};

}  // namespace beyond
