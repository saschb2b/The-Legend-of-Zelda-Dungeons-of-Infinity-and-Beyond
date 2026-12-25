// The Steam Controller of 2026. Windows, macOS and older Linux only know the keyboard and the mouse that it also is, and SDL 2 does not know it. A new
// Linux makes a gamepad of it, but nothing comes of that and the controller types. Going by Linux' source, it wakes up when the menu button is held for
// half a second, but we have not seen that yet. And Linux takes it back as soon as any program has the controller open, as Steam always has. So its
// reports are read here, whatever the system makes of it, and SDL gets a virtual controller that does the same. For everybody else that is one like all
// others. When it is closed the system's comes back.
// Only two gamepads are as good: that which Steam makes for a game that was started there, and that of a newer SDL with a driver for this controller.
// The one of 2015 loses its gamepad in the same way, but SDL has a driver for it. That is off until somebody wants it, so here it is switched on.
//
//   SteamPads pads(raw_devices());      as long as SDL has joysticks
//   pads.update();                      before SDL is asked what has happened
#pragma once

#include <memory>
#include <vector>

#include "system/raw_devices.h"

struct _SDL_Joystick;

namespace beyond {

class SteamPads {
public:
    explicit SteamPads(std::unique_ptr<RawDevices> devices);
    ~SteamPads();
    SteamPads(const SteamPads&) = delete;
    SteamPads& operator=(const SteamPads&) = delete;

    // Asks them what has happened. True if it has also looked for others, as once in a while.
    bool update();

    // Whether this joystick is the one that the system makes of a controller of 2026,
    bool is_of_system(int device) const;
    // and whether that is read here, or will be in a moment. Nothing comes of the system's then, so nobody should notice it.
    bool replaces(int device);
    // Somebody has a thumb on one of the pads that move the mouse.
    bool is_touched() const;
    // One has just come, and may type until it has been told not to.
    bool is_waking() const;
    // One is there that this program may not read, and not only for a moment. All that comes of it are keys, as if somebody typed them.
    bool is_locked() const { return locked_; }

private:
    class Reader;
    // Where one is, or a receiver that may find one.
    struct Pad {
        RawDevices::Place place;
        double free_at = 0;                 // from then on it may be opened,
        double opened_at = 0;               // and then it was,
        bool is_refused = false;            // but that did not work
        std::unique_ptr<Reader> reader;     // while it is open
        _SDL_Joystick* joystick = nullptr;  // while there is a controller
        bool is_touched = false;
    };

    void notice(double now);
    void look(double now);
    bool is_awaited(double now) const;
    void look_for_older(const std::vector<RawDevices::Place>& places);
    bool has_gamepad(bool (*is_it)(int device)) const;
    bool is_ours(int device) const;
    static bool is_free(const Pad& pad);
    int count(int product, bool only_free) const;
    void read(Pad& pad, double now);
    void show(Pad& pad);
    void hide(Pad& pad);

    std::unique_ptr<RawDevices> devices_;
    std::vector<Pad> pads_;
    bool has_looked_ = false, locked_ = false;
    int others_ = 0;                         // how many gamepads the system has made of them
    double came_at_ = -1e9, shown_at_ = -1e9;  // when one came for the last time, and when SDL got ours
    double open_at_ = 0;                     // when none was locked for the last time
    // The one of 2015: whether one is there without a gamepad, whether this program may not read it, and whether SDL's driver is on.
    bool older_is_missing_ = false, older_is_shut_ = false, older_is_known_ = false;
};

}  // namespace beyond
