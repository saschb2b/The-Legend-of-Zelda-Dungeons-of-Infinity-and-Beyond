// The program around the game: start, one turn of the loop, and the end.
#pragma once

#include <cstdint>
#include <string>

#include "app/film.h"
#include "app/options.h"
#include "app/pack.h"
#include "app/play.h"
#include "app/screen.h"
#include "app/timings.h"
#include "app/touch_picture.h"
#include "system/clock.h"
#include "system/files.h"
#include "system/input.h"
#include "system/sound_device.h"
#include "system/window.h"

namespace beyond {

class App {
public:
    enum ExitCode { kGoesOn = -1, kDone = 0, kCannotStart = 1, kScriptError = 3 };

    // `scripts` are the game's scripts as C++ code. Without them those in the game file are interpreted.
    explicit App(const NativeCode* scripts = nullptr) : program_{options_, files_, window_, input_, clock_, sound_, timings_, pack_, scripts} {}

    // Reads the command line and starts everything. Gives kGoesOn if frame() is to be called now, otherwise the exit code.
    int start(int count, char** arguments);
    // One turn: takes the steps that are due and shows their picture. False if the program has to end. Never waits in the browser.
    bool frame();
    // Gives the exit code.
    int stop();

private:
    bool begin();
    bool goes_on() const { return !play_.ended() && steps_ != options_.steps; }
    void step();
    void show();
    void draw_touch();
    void save_picture(int64_t step);

    Options options_;
    Pack pack_;
    Files files_;
    Window window_;
    Input input_;
    Clock clock_;
    SoundDevice sound_;
    Screen screen_;
    TouchPicture touch_picture_;
    Film film_{options_.film};
    Timings timings_;
    Play play_;
    Play::Program program_;

    bool begun_ = false;    // the game runs
    int64_t steps_ = 0;     // taken so far
    int exit_code_ = kDone;
};

}  // namespace beyond
