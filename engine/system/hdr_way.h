// The way of a finished picture to a display with HDR, where a colour can be brighter than white. There is one for Steam's Game Mode (hdr_screen.h), one for
// Windows (hdr_windows.h) and one for phones (hdr_phone.h).
//
// OpenGL draws the picture into a texture that belongs to the way, its upper row first. What the numbers in it have to mean is written there. If something
// is missing open() gives the reason, and the picture goes to the window in the ordinary way as before (app/screen.h).
#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "system/hdr_display.h"

struct SDL_Window;

namespace beyond {

class HdrWay {
public:
    virtual ~HdrWay() = default;

    // Everything here needs the window's OpenGL context and leaves its bound texture changed. False with a reason if this window cannot do it.
    virtual bool open(SDL_Window* window, std::string& reason) = 0;
    // Afterwards the window shows again what OpenGL gave it last. So that has to be a picture of now, or an old one flashes up. It takes so many pictures
    // that went to the window until one of them is surely there.
    virtual void close() = 0;
    virtual int pictures_until_closed() const { return 1; }
    // The same before the OpenGL context goes: also what it has kept for the next time.
    virtual void let_go() { close(); }
    virtual bool is_open() const = 0;
    // Whether the window has another size by now or is another one, and this way does not follow it. Then it has to be closed and opened again.
    virtual bool is_outdated() const { return false; }

    // The texture to draw the next picture into. 0 if there is no way any more, then reason() says why.
    virtual uint32_t begin() = 0;
    virtual int width() const = 0;
    virtual int height() const = 0;
    virtual int turn() const { return 0; }  // so many degrees clockwise the picture has to be turned while it is drawn there
    // Shows what was drawn there with the display's next refresh, and waits like Window::swap(): until the picture before this one is on the display.
    // False if that is not possible any more.
    virtual bool show() = 0;
    // The same picture once more, for a display that is faster than the game.
    virtual bool show_again() = 0;
    // A number for what the display got last, another one for every other picture. 0 for a black one, and where nobody can look. It takes some milliseconds.
    virtual uint32_t look_back() { return 0; }

    // How bright the brightest spot of the pictures is from now on, and all of one at most, both in the measure of the display (HdrDisplay).
    virtual void announce(const HdrDisplay& display, float brightest, float whole) = 0;
    // On a phone: so many times white is the brightest that its display can show at this moment, or that a picture needs. The system is asked for it.
    virtual float headroom() { return 1; }

    virtual const std::string& reason() const = 0;
    // For the log: what the display gets, and in what steps.
    virtual std::string description() const = 0;
};

// Whether there can be such a way here, now or later, as far as the system and OpenGL are concerned. Also needs the window's context.
bool is_hdr_possible();
// Whether this context can have it. If not, one of an ordinary OpenGL can (Window::lose_context).
bool fits_hdr_context();
std::unique_ptr<HdrWay> make_hdr_way();

}  // namespace beyond
