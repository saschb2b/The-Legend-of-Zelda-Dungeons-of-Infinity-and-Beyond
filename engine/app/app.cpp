#include "app/app.h"

#include <algorithm>

#include "app/setup.h"
#include "core/log.h"
#include "core/png.h"
#include "system/app_folder.h"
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
    if (!options_.install.empty()) {
        if (install(options_.install, options_.folder, error)) return kDone;
        log_line("beyond: %s", error.c_str());
        return kCannotStart;
    }

    const std::string saves = options_.saves.empty() ? find_app_folder(options_.data).saves : options_.saves;
    WindowSettings window;
    window.title = "beyond";
    window.hidden = options_.hidden;
    window.width = options_.width;
    window.height = options_.height;
    window.full_screen = !options_.window && options_.width == 0;
    window.fixed = options_.width > 0;
    window.pretends = options_.touched;
    window.touch = options_.touch;
    if (!film_.start(error) || !files_.open(options_.folder, saves, error) || !window_.open(window, error)) {
        log_line("beyond: %s", error.c_str());
        stop();
        return kCannotStart;
    }
    pack_.open(options_);
    if (options_.time) timings_.switch_on();
    if (options_.fast || options_.hidden) window_.set_waiting(false);
    if (options_.counted()) clock_.count_steps();
    if (kCalledByDisplay) clock_.set_called_by_display();
    if (options_.scripted) input_.controllers.add_script(options_.input);
    input_.start(!options_.hidden);
    input_.add_fingers(options_.fingers);
    if (options_.touched) input_.touch.show();
    // The browser first has to read the saves from its database. frame() begins the game when they are there.
    if (files_.ready() && !begin()) {
        stop();
        return kCannotStart;
    }
    return kGoesOn;
}

bool App::begin() {
    std::string error;
    const double before = Clock::now();
    clock_.start(before);
    take_events(window_, input_);  // the first room already asks how much of the window the game has
    if (!screen_.start(window_, error) || !play_.start(program_, error)) {
        log_line("beyond: %s", error.c_str());
        exit_code_ = kCannotStart;
        return false;
    }
    begun_ = true;
    timings_.set_start(Clock::now() - before);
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
    if (options_.counted() || !options_.shots.empty() || !options_.film.file.empty()) steps = 1;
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
    const bool drawn = play_.draw();
    if (drawn) draw_touch();
    timings_.add(Timings::kDrawing, Clock::now() - begin);
    save_picture(steps_ - 1);
    if (drawn) screen_.show(clock_.repeats() && !options_.fast);
    if (timings_.on() && options_.fast) {
        // The program would get far ahead of the graphics chip, and the next step that reads pixels back would wait for all of it.
        const double shown = Clock::now();
        screen_.wait();
        timings_.add(Timings::kGraphicsChip, Clock::now() - shown);
    }
}

// The buttons on a touch screen, and what is around the game's picture then.
void App::draw_touch() {
    if (!input_.touch.shown()) return touch_picture_.stop();
    if (!touch_picture_.started()) {
        std::vector<uint8_t> file;
        std::string error;
        files_.read("touch/controls.png", file);
        if (!touch_picture_.start({file.data(), file.size()}, error)) log_line("beyond: the buttons cannot be drawn: %s", error.c_str());
    }
    screen_.begin();
    touch_picture_.draw(input_.touch, window_, static_cast<double>(clock_.microseconds()) / 1e6);
}

// For --shots and --film.
void App::save_picture(int64_t step) {
    const bool shot = std::find(options_.shots.begin(), options_.shots.end(), step) != options_.shots.end();
    if (!shot && !film_.wants(step)) return;
    const Pixels picture = screen_.read();
    if (film_.wants(step)) film_.add(picture);
    if (!shot) return;
    const std::vector<uint8_t> file = write_png(picture, Packing::kQuick);
    const std::string path = options_.shots_to + "/shot_" + std::to_string(step) + ".png";
    std::string error;
    if (!write_quickly(path, {file.data(), file.size()}, error)) log_line("beyond: %s cannot be written: %s", path.c_str(), error.c_str());
}

int App::stop() {
    timings_.print();
    film_.stop();
    play_.stop();
    if (exit_code_ == kDone) exit_code_ = play_.exit_code();
    begun_ = false;
    touch_picture_.stop();
    screen_.stop();
    input_.stop();
    window_.close();
    return exit_code_;
}

}  // namespace beyond
