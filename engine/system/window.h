// The window with its OpenGL context, and the display that it is on.
//
// All sizes and places are pixels of the picture as the player sees it. The system may count in larger units (on displays with
// small pixels) and the display may be built in turned, both is dealt with here.
#pragma once

#include <string>
#include <vector>

struct SDL_Window;
union SDL_Event;

namespace beyond {

struct WindowSettings {
    std::string title;
    bool full_screen = true;
    int width = 0, height = 0;   // as a window. 0 for a size that suits the display
    bool fixed = false;          // the game's scripts cannot change between window and full screen
    bool hidden = false;         // for tests: SDL draws somewhere in memory, nothing appears
};

struct Rectangle {
    int x = 0, y = 0, width = 0, height = 0;
};

class Window {
public:
    // Starts SDL's video part, opens the window and makes its OpenGL context current: OpenGL ES 2 if there is one, otherwise a
    // normal OpenGL that has the same functions. False with a reason if that is not possible. With the environment variable
    // BEYOND_OPENGL=normal it does not even try the first, for drivers that have errors there.
    bool open(const WindowSettings& settings, std::string& error);
    // Has to be called at the end, nothing else does it. Afterwards open() may be called again.
    void close();

    // Gives the address of an OpenGL function, nullptr if there is none.
    static void* find_function(const char* name);
    // Whether swap() waits until the display takes the picture. It does at the beginning. Some systems never do.
    void set_waiting(bool waits);
    // Shows the picture that was drawn into the window.
    void swap();

    int width() const { return turned() ? pixel_height_ : pixel_width_; }
    int height() const { return turned() ? pixel_width_ : pixel_height_; }
    // Handhelds may have a display that is built in on its side, and without a window system nobody turns the picture for the
    // program. Then OpenGL's window has pixel_width() times pixel_height(), and the picture has to be turned clockwise by
    // this many degrees while it is copied there: 0, 90, 180 or 270. The environment variable BEYOND_TURN overrides it.
    int turn() const { return turn_; }
    int pixel_width() const { return pixel_width_; }
    int pixel_height() const { return pixel_height_; }

    // Whether the player wants to end the program.
    bool closing() const { return closing_; }
    // Whether keys and buttons are meant for this window.
    bool focused() const { return focused_; }
    // False while the window is minimised or the app is in the background. Then nothing should run or draw.
    bool visible() const { return visible_; }
    // Whether the size, the display or its rate may have changed since the last call.
    bool take_change();
    // The display's refreshes per second, 0 if unknown.
    double refresh_rate() const;

    void set_full_screen(bool on);
    // What was last asked for, also if the settings do not allow it, so that scripts do not ask again and again.
    bool full_screen() const { return full_screen_; }
    // The place of the window on the desktop.
    int x() const;
    int y() const;
    // The display that the window is on.
    Rectangle display() const;
    std::vector<Rectangle> displays() const;

    void show_pointer(bool on);
    // Moves the mouse to a place in the picture.
    void move_pointer(int x, int y);

    // show_message() and show_question(): the program waits until the player has answered. A hidden window or a system without
    // such boxes only puts the text into the log and answers no.
    void show_message(const std::string& text);
    bool ask(const std::string& question);

    // For the rest of system/.
    void handle(const SDL_Event& event);
    // Turns coordinates of SDL's events into places in the picture. The mouse counts in the window's own units, a finger in
    // parts of the window, 0 to 1.
    void mouse_to_picture(float& x, float& y) const { to_picture(x * scale_x_, y * scale_y_, x, y); }
    void finger_to_picture(float& x, float& y) const {
        to_picture(x * static_cast<float>(pixel_width_), y * static_cast<float>(pixel_height_), x, y);
    }

private:
    bool turned() const { return turn_ == 90 || turn_ == 270; }
    bool open_with(int kind, unsigned flags);
    void measure();
    void to_picture(float across, float down, float& x, float& y) const;
    int show_box(const std::string& text, int buttons);

    SDL_Window* window_ = nullptr;
    void* context_ = nullptr;
    WindowSettings settings_;
    int pixel_width_ = 0, pixel_height_ = 0;
    float scale_x_ = 1, scale_y_ = 1;  // pixels for each of SDL's units
    int turn_ = 0;
    bool full_screen_ = false;
    bool closing_ = false, focused_ = true, visible_ = true, changed_ = true;
    int pointer_shown_ = -1;
};

}  // namespace beyond
