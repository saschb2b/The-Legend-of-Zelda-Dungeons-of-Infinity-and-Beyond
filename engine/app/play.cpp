#include "app/play.h"

#include <algorithm>
#include <cmath>

namespace beyond {

bool Play::start(const Program& program, std::string& error) {
    program_ = &program;
    // The library of the game that reads controllers knows the button numbers of many devices as Windows counts them. SDL counts
    // others, so it would take one button for another. Without its list it uses GameMaker's own numbers, which are right here.
    program.files.set_stand_in("data/controller_db/sdl2.txt", "# Controllers: the program knows them by itself.\n");
    if (!program.files.exists(program.options.game_file)) {
        error = "there is no " + program.options.game_file + " in " + program.files.game_folder();
        return false;
    }
    if (const char* missing = gl_.load(Window::find_function)) {
        error = std::string("OpenGL has no ") + missing;
        return false;
    }
    if (!program.options.silent()) program.sound.open(mixer_);
    return true;
}

void Play::stop() {
    program_->sound.close();  // before the mixer goes
    program_ = nullptr;
}

void Play::step(int64_t) {
    const Input& input = program_->input;
    const Controllers& controllers = input.controllers;
    const int across = controllers.down(0, 32784) - controllers.down(0, 32783) + input.keyboard.down(39) - input.keyboard.down(37);
    const int down = controllers.down(0, 32782) - controllers.down(0, 32781) + input.keyboard.down(40) - input.keyboard.down(38);
    x_ = std::clamp(x_ + 0.01 * (across + controllers.axis(0, 32785)), 0.0, 1.0);
    y_ = std::clamp(y_ + 0.01 * (down + controllers.axis(0, 32786)), 0.0, 1.0);
    if (input.pointers.down(0, Pointers::kLeft)) {
        x_ = static_cast<double>(input.pointers.x(0)) / program_->window.width();
        y_ = static_cast<double>(input.pointers.y(0)) / program_->window.height();
    }
    if (controllers.pressed(0, 32769)) program_->input.controllers.rumble(0, 0.3, 0.6, 0.15);
    shade_ = static_cast<double>(program_->clock.microseconds()) / 1e6;
    ended_ = input.keyboard.pressed(27);
    if (!program_->sound.update()) mixer_.advance(1 / program_->clock.speed());
}

void Play::draw() {
    const int width = program_->window.width(), height = program_->window.height();
    const auto wave = [&](double speed) { return static_cast<float>(0.3 + 0.2 * std::sin(shade_ * speed)); };
    gl_.Disable(gl::kScissorTest);
    gl_.ClearColor(wave(0.5), wave(0.7), wave(1.1), 1);
    gl_.Clear(gl::kColourBuffer);
    const int side = std::max(1, height / 10);
    gl_.Enable(gl::kScissorTest);
    gl_.Scissor(static_cast<int>(x_ * width) - side / 2, height - static_cast<int>(y_ * height) - side / 2, side, side);
    gl_.ClearColor(1, 1, 1, 1);
    gl_.Clear(gl::kColourBuffer);
    gl_.Disable(gl::kScissorTest);
}

}  // namespace beyond
