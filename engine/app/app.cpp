#include "app/app.h"

#include <algorithm>

#include "core/log.h"
#include "core/png.h"
#include "system/platform.h"
#include "system/program.h"

namespace beyond {

int App::start(int count, char** arguments) {
    std::string error;
    if (!read_options(count, arguments, options_, error)) {
        log_line("beyond: %s", error.c_str());
        return kCannotStart;
    }
    if (options_.help) {
        print_line(kHelp);
        return kDone;
    }

    const std::string saves = options_.saves.empty() ? Files::default_save_folder() : options_.saves;
    WindowSettings window;
    window.title = "beyond";
    window.hidden = options_.hidden;
    window.width = options_.width;
    window.height = options_.height;
    window.full_screen = !options_.window && options_.width == 0;
    window.fixed = !window.full_screen;
    if (!files_.open(options_.folder, saves, error) || !window_.open(window, error)) {
        log_line("beyond: %s", error.c_str());
        stop();
        return kCannotStart;
    }
    if (options_.time) timings_.switch_on();
    if (options_.fast || options_.hidden) window_.set_waiting(false);
    if (options_.counted()) clock_.count_steps();
    if (kCalledByDisplay) clock_.set_called_by_display();
    if (options_.scripted) input_.controllers.add_script(options_.input);
    input_.start(!options_.hidden);
    // The browser first has to read the saves from its database. frame() begins the game when they are there.
    if (files_.ready() && !begin()) {
        stop();
        return kCannotStart;
    }
    return kGoesOn;
}

bool App::begin() {
    std::string error;
    if (!screen_.start(window_, error) || !play_.start(program_, error)) {
        log_line("beyond: %s", error.c_str());
        exit_code_ = kCannotStart;
        return false;
    }
    clock_.start(Clock::now());
    begun_ = true;
    return true;
}

bool App::frame() {
    if (!begun_) return !files_.ready() || begin();
    take_events(window_, input_);
    if (window_.closing()) return false;
    if (!window_.visible()) {
        Clock::sleep(0.05);
        return true;
    }
    if (window_.take_change()) clock_.set_display(window_.refresh_rate());

    int steps = options_.fast ? 1 : clock_.steps(Clock::now());
    if (steps == 0) {
        // The last picture was not kept if the window or its display just changed. Then it stays a little longer by itself.
        if (clock_.rest() > 0) Clock::sleep(clock_.rest());
        else if (!screen_.show_again()) Clock::sleep(0.005);
        return true;
    }
    // In a test every step has its picture, so that all runs are the same.
    if (options_.counted() || !options_.shots.empty()) steps = 1;
    for (int i = 0; i < steps && goes_on(); i++) {
        if (i > 0) take_events(window_, input_);
        step();
    }
    if (steps_ > 0) show();
    return goes_on();
}

void App::step() {
    input_.begin_step(steps_);
    timings_.begin_step();
    const double begin = Clock::now();
    clock_.begin_step(begin);
    play_.step(steps_);
    timings_.add(Timings::kSteps, Clock::now() - begin);
    steps_++;
}

// Draws the picture that belongs to the last step and shows it.
void App::show() {
    const double begin = Clock::now();
    screen_.begin();
    play_.draw();
    timings_.add(Timings::kDrawing, Clock::now() - begin);
    const int64_t step = steps_ - 1;
    if (std::find(options_.shots.begin(), options_.shots.end(), step) != options_.shots.end()) save_shot(step);
    screen_.show(clock_.repeats() && !options_.fast);
}

void App::save_shot(int64_t step) {
    const std::vector<uint8_t> file = write_png(screen_.read());
    const std::string path = options_.shots_to + "/shot_" + std::to_string(step) + ".png";
    std::string error;
    if (!write_file(path, {file.data(), file.size()}, error)) log_line("beyond: %s cannot be written: %s", path.c_str(), error.c_str());
}

int App::stop() {
    timings_.print();
    if (begun_) {
        play_.stop();
        if (exit_code_ == kDone) exit_code_ = play_.exit_code();
        begun_ = false;
    }
    screen_.stop();
    input_.stop();
    window_.close();
    return exit_code_;
}

}  // namespace beyond
