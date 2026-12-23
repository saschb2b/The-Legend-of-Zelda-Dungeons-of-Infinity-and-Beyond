// The game itself. This is the one place where the program starts it, lets it take a step, and has it draw.
//
// TODO: the scripts, the world and the drawing are not there yet. Until then this shows a square that the first controller, the
// arrow keys and the pointer move, on a colour that changes with the time.
#pragma once

#include <cstdint>
#include <string>

#include "app/options.h"
#include "app/timings.h"
#include "draw/gl.h"
#include "sound/mixer.h"
#include "system/clock.h"
#include "system/files.h"
#include "system/input.h"
#include "system/sound_device.h"
#include "system/window.h"

namespace beyond {

class Play {
public:
    // What the program hands over. All of it stays until stop() is through.
    struct Program {
        const Options& options;
        Files& files;
        Window& window;
        Input& input;
        Clock& clock;
        SoundDevice& sound;
        Timings& timings;
    };

    // Reads the game file and everything else. False with a reason if the game cannot begin. The window with its OpenGL context
    // is there, and the framebuffer that stands for it is bound.
    bool start(const Program& program, std::string& error);
    void stop();

    // One step of the game: its events and scripts in GameMaker's order, but not the drawing. `number` counts from 0. The input
    // and the game's time were taken right before. Options::changes and the voices' time come at the end of it.
    void step(int64_t number);
    // The picture that belongs to the last step, into the framebuffer that is bound, window.width() times window.height() pixels.
    // A step whose picture nobody would see is not drawn.
    void draw();

    // Whether the game ended itself, and the program's exit code for that: 3 after a script error with --strict, otherwise 0.
    bool ended() const { return ended_; }
    int exit_code() const { return 0; }

private:
    const Program* program_ = nullptr;
    Mixer mixer_;
    OpenGL gl_;
    double x_ = 0.5, y_ = 0.5;  // parts of the window
    double shade_ = 0;
    bool ended_ = false;
};

}  // namespace beyond
