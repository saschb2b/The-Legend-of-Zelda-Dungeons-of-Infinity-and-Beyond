// What controllers say, word for word, for players whose controller does not work, and for us (app/controller_tour.h). First everything that is plugged
// in, then with its time whatever comes of it, and also of the keys and the mouse. Nothing in it tells whose device it is: no serial number, no address.
//
//   ControllerReport report;
//   report.listen();                                         when SDL has joysticks
//   controllers.read_ourselves(report.listen_to(…));         to hear those as well that are read here
//   report.update();                                         now and then
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "system/raw_devices.h"

struct SDL_mutex;
union SDL_Event;

namespace beyond {

class ControllerReport {
public:
    ControllerReport();
    ~ControllerReport();
    ControllerReport(const ControllerReport&) = delete;
    ControllerReport& operator=(const ControllerReport&) = delete;

    void listen();
    // The same devices, but what they send and are told gets into the report. They must not live longer than it.
    std::unique_ptr<RawDevices> listen_to(std::unique_ptr<RawDevices> devices);
    // Looks again what is plugged in if anything has come or gone.
    void update();

    // A line, with the time in front.
    void say(const std::string& line);
    // The same for something that the player has done.
    enum What { kPress, kChange };
    void hear(What what, const std::string& line);

    // Whether the player has pressed something or pushed it far since the last call.
    bool take_press();
    std::string text() const;

private:
    class Heard;
    class HeardDevices;
    enum Way { kStays, kReturns, kLeaves };

    static int watch(void* self, SDL_Event* event);
    void take(const SDL_Event& event);
    void take(const uint8_t* bytes, size_t count);
    void describe();
    Way move(int64_t what, int value);

    SDL_mutex* const lock_;  // for everything that follows, because devices are read in threads of their own
    const double begin_;
    std::string text_;
    int lines_ = 0;
    bool listens_ = false, has_changed_ = false;  // the second: what is plugged in
    bool was_pressed_ = false;
    std::map<int64_t, int> places_;       // of everything that moves, when a line was last written about it
    std::map<int, std::string> reports_;  // what the last one with this number said
    std::map<int, int> counts_;           // and how many there were
    int moves_ = 0;                       // of the mouse
};

}  // namespace beyond
