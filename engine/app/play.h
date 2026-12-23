// The game itself: reads it, makes the Engine with everything in it, starts it, lets it take a step and has it draw.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "app/timings.h"
#include "draw/drawing.h"
#include "library/options.h"
#include "sound/mixer.h"
#include "system/clock.h"
#include "system/files.h"
#include "system/input.h"
#include "system/sound_device.h"
#include "system/window.h"

namespace beyond {

struct Engine;
struct NativeCode;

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
        const NativeCode* scripts;  // the game's scripts as C++ code, nullptr to interpret those in the game file
    };

    Play();
    ~Play();

    // Reads the game file, runs its start codes and opens the first room. False with a reason if the game cannot begin. The window
    // with its OpenGL context is there, the framebuffer that stands for it is bound, and the clock has begun.
    bool start(const Program& program, std::string& error);
    // The end of the game, also when it could not begin.
    void stop();

    // One step of the game: its events and scripts in GameMaker's order, but not the drawing. `number` counts from 0. The input
    // and the game's time were taken right before. Options::changes and the voices' time come at the end of it.
    void step(int64_t number);
    // The picture that belongs to the last step, into the framebuffer that is bound, into the part window.game() of the window.
    // It runs the scripts of the drawing events. Afterwards others may use OpenGL until the next step. False if there is no such
    // picture, because the room changed in the middle of the step. Then the picture before stays.
    bool draw();

    // Reads one of the files that our additions have for the program itself. False if it is not there.
    bool read_added(std::string_view name, std::vector<uint8_t>& contents) const;

    // Whether the game ended itself, and the program's exit code for that: 3 after a script error with --strict, otherwise 0.
    bool ended() const;
    int exit_code() const { return exit_code_; }

private:
    static bool add_pack(const Program& program, Game& game, std::string& error);
    void change_variables(int64_t step);
    void tidy_memory();

    const Program* program_ = nullptr;
    Mixer mixer_;
    Drawing drawing_;
    std::unique_ptr<Engine> engine_;
    bool begun_ = false;  // the scripts run
    bool whole_ = false;  // the last step, so that it has a picture
    int room_ = -1;       // that was open at the last step
    int exit_code_ = 0;
};

}  // namespace beyond
