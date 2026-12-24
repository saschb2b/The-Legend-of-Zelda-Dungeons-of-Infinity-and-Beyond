// The game itself: reads it, makes the Engine with everything in it, starts it, lets it take a step and has it draw.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "app/pack.h"
#include "app/soundtrack.h"
#include "app/timings.h"
#include "draw/drawing.h"
#include "library/options.h"
#include "library/program.h"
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
        const Pack& pack;
        const NativeCode* scripts;  // the game's scripts as C++ code, nullptr to interpret those in the game file
        std::function<void()> meanwhile;  // called as often as possible while start() runs, so that something can go on
    };

    Play();
    ~Play();

    // Reads the game file, runs its start codes and opens the first room. False with a reason if the game cannot begin. The window
    // with its OpenGL context is there, the framebuffer that stands for it is bound, and the clock has begun. `chip` is the name of what draws.
    bool start(const Program& program, const std::string& chip, std::string& error);
    // The end of the game, also when it could not begin.
    void stop();
    // For Program::meanwhile, which may use OpenGL only between these two.
    void suspend();
    void resume();

    // There is a new OpenGL context in place of one that was lost. False with a reason if something cannot be made again.
    bool renew(std::string& error);
    // After that, before the next step: goes on with the shaders of the last pictures. False if none is missing any more.
    bool prepare_again();
    // As long as there is a context: reads what the scripts have painted there and will not paint once more.
    void save_pictures();

    // Before the first step, again and again until it gives false: goes on with what the game needs there and what takes long, its shaders and
    // its large files.
    bool prepare();
    // One step of the game: its events and scripts in GameMaker's order, but not the drawing. `number` counts from 0. The input
    // and the game's time were taken right before. Options::changes and the voices' time come at the end of it.
    void step(int64_t number);
    // The picture that belongs to the last step, into the framebuffer that is bound, into the part window.game() of the window.
    // It runs the scripts of the drawing events. Afterwards others may use OpenGL until the next step. False if there is no such
    // picture, because the room changed in the middle of the step. Then the picture before stays.
    bool draw();
    // The same once more, but only what everything in it is (view/kinds.h), for --kinds.
    void draw_kinds();

    // For the scripts, as long as the game runs.
    AboutProgram& about();
    // The names of the shaders that a picture had to wait for (Graphics::late_shaders).
    const std::vector<std::string_view>& late_shaders() const { return drawing_.graphics.late_shaders(); }
    // Writes into the log what library/device_report.h knows, under a line that says when.
    void log_report(const char* when) const;

    // Whether the game ended itself, and the program's exit code for that: 3 after a script error with --strict, otherwise 0.
    bool ended() const;
    int exit_code() const { return exit_code_; }

private:
    static bool add_pack(const Program& program, Game& game, std::string& error);
    void recall_shaders();
    bool work_on_shaders();
    void tell_shaders() const;
    void change_variables(int64_t step);
    void tidy_memory();

    const Program* program_ = nullptr;
    Mixer mixer_;
    Soundtrack track_;  // for a film
    Drawing drawing_;
    std::unique_ptr<Engine> engine_;
    bool begun_ = false;  // the scripts run
    bool whole_ = false;  // the last step, so that it has a picture
    int room_ = -1;       // that was open at the last step
    size_t unsettled_ = 0;  // so many things nobody had looked at then
    int pictures_ = 0;
    Graphics::Keeping keeping_ = Graphics::Keeping::kNowhere;  // who keeps translated shaders for the next start,
    bool has_shaders_ = false;                                 // and whether all were there once that the game is drawn with
    int exit_code_ = 0;
};

}  // namespace beyond
