// The window with its OpenGL context, and the display that it is on.
//
// All sizes and places are pixels of the picture as the player sees it. The system may count in larger units (on displays with
// small pixels) and the display may be built in turned, both is dealt with here. The game may have only a part of the window, when
// buttons for a touch screen need the rest. It does not know of that: width(), height() and the places of the pointers are its own.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "system/companion.h"
#include "system/hdr_display.h"
#include "system/touch_controls.h"
#include "system/window_curve.h"

struct SDL_Window;
union SDL_Event;

namespace beyond {

struct WindowSettings {
    std::string title;
    bool full_screen = true;
    int width = 0, height = 0;   // as a window. 0 for a size that suits the display
    bool fixed = false;          // nothing changes between window and full screen
    HdrChoice hdr;               // what the player has chosen at an earlier start
    bool hidden = false;         // for tests: nothing appears. SDL draws into memory where it can, without any window
    bool pretends = false;       // for tests: density and edges are those of `touch`, not the system's
    TouchScreen touch;
    bool changes = false;        // for tests: turn_phone() or pull() will be called
    bool loses = false;          // for tests: and lose_context()
    bool has_alpha = false;      // for tests: in any case. Elsewhere the driver decides: on a Radeon with Windows 11 it has one
    std::function<void()> leaves;  // called when the program is about to leave the display, as long as it still has its OpenGL context
    std::function<void()> before_hdr;  // and before anything is made for HDR, which some driver may not survive
};

// Whether there shall be more pictures than the game has steps, for a display that can show them (view/between.h). The player chooses (NovaSmooth.gml), and
// app/between_steps.cpp does it and says what came of it.
struct SmoothChoice {
    enum Wish { kAutomatic, kOn, kOff };         // the first is on while the device has a cable in it
    enum State { kNowhere, kPossible, kShown };  // the display is no faster than the game, it is, and there are such pictures wherever something glides

    Wish wish = kAutomatic;
    State state = kNowhere;
};

// The place of a display on the desktop.
struct Display {
    int x = 0, y = 0, width = 0, height = 0;
};

class Window {
public:
    // Starts SDL's video part, opens the window and makes its OpenGL context current: OpenGL ES 2 if there is one, otherwise a
    // normal OpenGL that has the same functions. False with a reason if that is not possible. With the environment variable
    // BEYOND_OPENGL=normal, or =old (draw/gl.h), it does not even try the first, for drivers that have errors there. With =hdr a normal one comes as soon as HDR
    // is wanted, as on Windows. With =srgb it asks for a window that bends
    // what is drawn (window_curve.h), as some drivers give one unasked.
    bool open(const WindowSettings& settings, std::string& error);
    // Has to be called at the end, nothing else does it. Afterwards open() may be called again.
    void close();

    SDL_Window* handle() const { return window_; }  // for who knows more of it than this (hdr_screen.h)
    // Of a display with HDR. The scripts choose, and app/hdr_picture.h does that before the next picture.
    HdrChoice hdr;
    SmoothChoice smooth;
    Companion companion;
    // So many pictures a second the player wants at most, 0 for as many as the display shows (NovaLimit.gml). app/between_steps.cpp keeps to it.
    int limit = 0;

    // Gives the address of an OpenGL function, nullptr if there is none.
    static void* find_function(const char* name);
    // Whether swap() waits until the display takes the picture. It does at the beginning. Some systems never do.
    void set_waiting(bool waits);
    // Shows the picture that was drawn into the window.
    void swap();

    // Phones and browsers may take the context away with everything that is in it, mostly while nobody sees the program, and give a new one later.
    // Then this number is another one, and whoever has made something in the old one makes it again.
    int context() const { return contexts_; }
    bool has_context() const { return has_context_; }
    bool can_lose_context() const;
    void lose_context();  // now, for tests, and when everything has to be made anew for another reason (HdrChoice::needs_context)
    bool changes_for_hdr() const { return may_change_; }  // HDR needs another one than that of the beginning.
    // Whether HDR goes a way here that few graphics chips have shown yet: on Windows, and with BEYOND_OPENGL=hdr. There whoever switches it on is asked whether
    // it can stay, and what comes by itself is on trial (app/hdr_trial.h).
    static bool has_new_hdr();
    void begin_hdr() const {
        if (settings_.before_hdr) settings_.before_hdr();
    }
    // Whether the numbers of our shaders stand in the window as they are, and what was done for that.
    const WindowCurve& curve() const { return curve_; }

    int width() const { return game_.width; }
    int height() const { return game_.height; }
    // The game's part of the window. It is all of it again when the window gets another size.
    const TouchControls::Part& game() const { return game_; }
    void show_game_in(const TouchControls::Part& part) { game_ = part; }
    int whole_width() const { return turned() ? pixel_height_ : pixel_width_; }
    int whole_height() const { return turned() ? pixel_width_ : pixel_height_; }
    // The whole window for the buttons on a touch screen. The covered edges are looked up again every half second, because nobody
    // says so when a phone was turned upside down.
    const TouchScreen& touch_screen();

    // Turns the phone of WindowSettings::touch: width and height change places, and its edges with them.
    void turn_phone();
    // As if somebody pulled the window to this size.
    void pull(int width, int height);

    // Handhelds may have a display that is built in on its side, and without a window system nobody turns the picture for the
    // program. Then OpenGL's window has pixel_width() times pixel_height(), and the picture has to be turned clockwise by
    // this many degrees while it is copied there: 0, 90, 180 or 270. The environment variable BEYOND_TURN overrides it.
    int turn() const { return turn_; }
    int pixel_width() const { return pixel_width_; }
    int pixel_height() const { return pixel_height_; }
    // Whether the picture must not be drawn right into the window: also where a window that nobody sees keeps the size of its first moment.
    bool takes_copies() const { return turn_ != 0 || settings_.changes; }

    // Whether the program has to end.
    bool closing() const { return closing_; }
    // Whether that is only so because the player has closed the window, by its cross or a key. Then the program may ask first, and stay() if it does: the
    // window comes to the front, also if it was closed while it was minimised. A system that shuts down does not wait for an answer.
    bool closed_by_player() const { return by_player_; }
    void stay();
    void click_cross();  // for tests
    // Whether keys and buttons are meant for this window. While a phone turns its picture they are meant for nobody, for a tenth of a second.
    // So there the window loses the focus only when the app leaves the display, or after half a second.
    bool focused() const;
    // False while the window is minimised or the app is in the background, and as long as there is no context. Then nothing should run or draw.
    bool visible() const { return visible_ && has_context_; }
    unsigned returns() const { return returns_; }  // one more each time the app comes back
    // Whether OpenGL may be used now to load something. iOS ends an app that does while nobody sees it.
    bool may_load() const;
    // Whether the size, the display or its rate may have changed since the last call.
    bool take_change();
    // The display's refreshes per second, 0 if unknown.
    double refresh_rate() const;

    void set_full_screen(bool on);
    // What was last asked for, also if the settings do not allow it, so that scripts do not ask again and again.
    bool full_screen() const { return full_screen_; }
    // F11 and Alt+Enter change between both, wherever the player is. True if this was one of them, then the game does not hear it.
    bool take_switch(const SDL_Event& event);
    // The place of the window on the desktop.
    int x() const;
    int y() const;
    // The display that the window is on.
    Display display() const;
    std::vector<Display> displays() const;

    void show_pointer(bool on);
    void catch_pointer(bool on);  // it stays where it is and is not to be seen, and only says how far it was moved
    // Moves the mouse to a place in the picture.
    void move_pointer(int x, int y);

    // show_message() and show_question(): the program waits until the player has answered. Without a window that somebody sees, or on
    // a system without such boxes, the text only goes into the log and the answer is no.
    void show_message(const std::string& text);
    bool ask(const std::string& question);

    // For the rest of system/.
    void handle(const SDL_Event& event);
    // Turns coordinates of SDL's events into places in the game's picture, the last one into places in the whole window. The mouse
    // counts in the window's own units, a finger in parts of the window, 0 to 1.
    void mouse_to_picture(float& x, float& y) const {
        to_window(x * scale_x_, y * scale_y_, x, y);
        window_to_picture(x, y);
    }
    void finger_to_picture(float& x, float& y) const {
        finger_to_window(x, y);
        window_to_picture(x, y);
    }
    void finger_to_window(float& x, float& y) const {
        to_window(x * static_cast<float>(pixel_width_), y * static_cast<float>(pixel_height_), x, y);
    }

private:
    bool turned() const { return turn_ == 90 || turn_ == 270; }
    bool open_with(int kind, unsigned flags, bool may_bend);
    void* make_context();
    bool needs_normal_one() const;
    void straighten();
    void watch_context(bool on);
    void take_context();
    static int watch(void* self, SDL_Event* event);
    void measure();
    void end(bool by_player);
    float density() const;
    void to_window(float across, float down, float& x, float& y) const;
    void window_to_picture(float& x, float& y) const {
        x -= static_cast<float>(game_.x);
        y -= static_cast<float>(game_.y);
    }
    int show_box(const std::string& text, int buttons);

#if defined(BEYOND_SDL_FLAT)
    unsigned long main_thread_ = 0;
#endif
    SDL_Window* window_ = nullptr;
    void* context_ = nullptr;
    bool has_context_ = true, waits_ = true;
    int contexts_ = 1, kind_ = 0;      // of OpenGL, that it has or falls back to
    bool may_change_ = false;          // to an ordinary OpenGL, for HDR on Windows
    WindowCurve curve_;
    WindowSettings settings_;
    int pixel_width_ = 0, pixel_height_ = 0;
    float scale_x_ = 1, scale_y_ = 1;  // pixels for each of SDL's units
    int turn_ = 0;
    TouchControls::Part game_;
    TouchScreen touch_screen_;
    uint32_t next_look_ = 0;           // at the edges, in SDL's milliseconds
    bool full_screen_ = false;
    unsigned returns_ = 0;
    bool closing_ = false, by_player_ = false, focused_ = true, visible_ = true, changed_ = true;
    uint32_t closed_ = 0;              // when the player did that, in SDL's milliseconds. 0 for never
    uint32_t lost_ = 0;                // when the focus went, in SDL's milliseconds
    int pointer_shown_ = -1;
    bool pointer_caught_ = false;
};

}  // namespace beyond
