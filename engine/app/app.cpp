#include "app/app.h"

#include <algorithm>

#include "app/setup.h"
#include "app/version.h"
#include "core/log.h"
#include "core/png.h"
#include "system/app_folder.h"
#include "system/own_program.h"
#include "system/platform.h"
#include "system/program.h"
#include "system/real_files.h"

namespace beyond {

static constexpr const char* kName = "Dungeons of Infinity and Beyond";

int App::start(int count, char** arguments) {
    find_console();
    std::string error;
    if (!read_options(count, arguments, options_, error)) {
        log_line("beyond: %s", error.c_str());
        return kCannotStart;
    }
    if (options_.help || options_.version) {
        print_line(options_.help ? kHelp : version());
        return kDone;
    }
    if (!options_.install.empty()) {
        if (install(options_.install, options_.folder.empty() ? find_app_folder(options_.data).path : options_.folder, error)) return kDone;
        log_line("beyond: %s", error.c_str());
        return kCannotStart;
    }

    // Without FOLDER a player has opened the app. Otherwise a test or a web page has put the game there.
    const bool by_player = options_.folder.empty();
    if (by_player) home_.open(options_);
    else if (options_.saves.empty()) options_.saves = find_app_folder({}).saves;
    pack_.open(options_);
    if (by_player && pack_.bytes().size == 0) error = pack_.missing();
    if (!error.empty() || !film_.start(error) || (!by_player && !files_.open(options_.folder, options_.saves, error)) ||
        !window_.open(window_settings(), error) || !screen_.start(window_, error)) {
        log_line("beyond: %s", error.c_str());
        stop();
        if (by_player && !options_.hidden) show_box(kName, "The game cannot begin. " + error);
        return kCannotStart;
    }
    if (options_.time) timings_.switch_on();
    if (options_.fast || options_.hidden) window_.set_waiting(false);
    if (options_.counted()) clock_.count_steps();
    if (kCalledByDisplay) clock_.set_called_by_display();
    if (options_.scripted) input_.controllers.add_script(options_.input);
    input_.start(!options_.hidden);
    input_.add_fingers(options_.fingers);
    if (options_.touched) input_.touch.show();
    arguments_ = arguments;
    start_updates(by_player);
    if (by_player) {
        open_page();
        return kGoesOn;
    }
    // The browser first has to read the saves from its database. frame() begins the game when they are there.
    if (files_.ready() && !begin()) {
        stop();
        return kCannotStart;
    }
    return kGoesOn;
}

WindowSettings App::window_settings() const {
    WindowSettings window;
    window.title = kName;
    window.hidden = options_.hidden;
    window.width = options_.width;
    window.height = options_.height;
    window.full_screen = !options_.window && options_.width == 0;
    window.fixed = options_.width > 0;
    window.pretends = options_.touched;
    window.touch = options_.touch;
    return window;
}

// The first page, and behind it the original game on its way here.
void App::open_page() {
    Arrival::Request request;
    request.folder = options_.folder;
    request.beside_program = program_folder();
    if (!options_.from.empty()) request.address = options_.from;
    request.fingers = input_.touch.shown();
    opening_.start(pack_.bytes(), request);
}

// With FOLDER nothing comes from the network, except in the browser, where there is always one. A test can name a server.
void App::start_updates(bool by_player) {
    Updates::Request request;
    request.version = version();
    request.program = program_file();
    const std::string address = environment("BEYOND_RELEASES");
    if (!address.empty()) request.address = can_be_loaded(address) ? address : std::string();
    else if (!by_player && !kCalledByDisplay) request.address.clear();
    updates_.start(request);
}

// Opens the game. False if the program has to end.
bool App::begin() {
    std::string error;
    const double before = Clock::now();
    clock_.start(before);
    take_events(window_, input_);  // the first room already asks how much of the window the game has
    if ((!opening_.goes_on() || files_.open(options_.folder, options_.saves, error)) && play_.start(program_, error)) {
        begun_ = true;
        first_ = steps_;
        exit_code_ = kDone;
        opening_.end();
        timings_.set_start(Clock::now() - before);
        return true;
    }
    log_line("beyond: %s", error.c_str());
    exit_code_ = kCannotStart;
    play_.stop();
    if (opening_.goes_on()) opening_.failed(error);
    return opening_.goes_on();
}

bool App::frame() {
    if (!begun_ && !opening_.goes_on()) return !files_.ready() || begin();
    take_events(window_, input_);
    if (window_.closing()) return false;
    constexpr double kPart = 0.006;  // of a picture's time, for what is loading
    if (!begun_) opening_.work(kPart);
    const int steps = steps_due();
    const auto goes_on = [this] { return (!begun_ || !play_.ended()) && steps_ != options_.steps; };
    if (!begun_) return steps == 0 || (show_page() && goes_on());
    for (int i = 0; i < steps && goes_on(); i++) {
        if (i > 0) take_events(window_, input_);
        step();
    }
    updates_.work(play_.about(), kPart);  // after the steps: a script that wants the new version to begin ends the game at once
    if (steps > 0 && steps_ > first_) show();
    return goes_on();
}

// How many steps have to be taken now. After 0 it has waited a moment.
int App::steps_due() {
    if (!window_.visible()) {
        Clock::sleep(0.05);
        return 0;
    }
    if (window_.take_change()) clock_.set_display(window_.refresh_rate());
    const int steps = options_.fast ? 1 : clock_.steps(Clock::now());
    if (steps == 0) {
        // The last picture was not kept if the window or its display just changed. Then it stays a little longer by itself.
        if (clock_.rest() > 0) Clock::sleep(clock_.rest());
        else if (!screen_.show_again()) Clock::sleep(0.005);
        return 0;
    }
    // In a test every step has its picture, so that all runs are the same.
    return options_.counted() || !options_.shots.empty() || !options_.film.file.empty() ? 1 : steps;
}

// A step of the first page. False if the program has to end.
bool App::show_page() {
    input_.begin_step(steps_++);
    if (!opening_.step(input_)) return false;
    screen_.begin();
    opening_.draw(window_, seconds());
    save_picture(steps_ - 1);
    screen_.show(clock_.repeats() && !options_.fast);
    return !opening_.ready() || begin();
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
    if (drawn && opening_.covers()) {
        screen_.begin();
        opening_.cover(window_, seconds(), steps_ - 1 - first_);
    }
    timings_.add(Timings::kDrawing, Clock::now() - begin);
    save_picture(steps_ - 1);
    if (drawn) screen_.show(clock_.repeats() && !options_.fast);
    constexpr int kBlack = 6;  // The title begins black, and one of its first steps takes long. Until then the browser's page may stay.
    if (drawn && !told_ && steps_ - first_ >= kBlack) {
        told_ = true;
        tell_opened();
    }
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
    const auto save = [&](const char* name, const Pixels& pixels) {
        const std::vector<uint8_t> file = write_png(pixels, Packing::kQuick);
        const std::string path = options_.shots_to + "/" + name + std::to_string(step) + ".png";
        std::string error;
        if (!write_quickly(path, {file.data(), file.size()}, error)) log_line("beyond: %s cannot be written: %s", path.c_str(), error.c_str());
    };
    save("shot_", picture);
    if (!options_.kinds || !begun_) return;
    screen_.begin();
    play_.draw_kinds();
    save("kinds_", screen_.read());
}

int App::stop() {
    timings_.print();
    film_.stop();
    play_.stop();
    if (exit_code_ == kDone) exit_code_ = play_.exit_code();
    begun_ = false;
    opening_.stop();
    touch_picture_.stop();
    screen_.stop();
    input_.stop();
    window_.close();
    updates_.stop();
    if (updates_.restarts()) updates_.take_place(arguments_);
    return exit_code_;
}

}  // namespace beyond
