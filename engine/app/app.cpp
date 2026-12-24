#include "app/app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>
#include <utility>

#include "app/setup.h"
#include "app/version.h"
#include "core/log.h"
#include "core/png.h"
#include "library/device_report.h"
#include "system/app_folder.h"
#include "system/own_program.h"
#include "system/platform.h"
#include "system/program.h"
#include "system/real_files.h"

namespace beyond {

static constexpr const char* kName = "Dungeons of Infinity and Beyond";

int App::start(int count, char** arguments) {
    start_ = Clock::now();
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
        exit_code_ = kCannotStart;
        stop();
        if (by_player && !options_.hidden) show_box(kName, "The game cannot begin. " + error);
        return exit_code_;
    }
    if (options_.reports()) tell_graphics();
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

WindowSettings App::window_settings() {
    WindowSettings window;
    window.title = kName;
    window.hidden = options_.hidden;
    window.width = options_.width;
    window.height = options_.height;
    window.full_screen = !options_.window && options_.width == 0;
    window.fixed = options_.width > 0;
    window.pretends = options_.touched;
    window.touch = options_.touch;
    window.turns = !options_.turns.empty();
    window.loses = !options_.losses.empty();
    window.leaves = [this] { play_.save_pictures(); };
    return window;
}

// The first page, and behind it the original game on its way here.
void App::open_page() {
    Arrival::Request request;
    request.folder = options_.folder;
    request.beside_program = program_folder();
    if (!options_.from.empty()) request.address = options_.from;
    request.fingers = input_.touch.shown();
    opening_.start(pack_.bytes(), request, window_.can_lose_context());
}

// With FOLDER nothing comes from the network, except in the browser, where there is always one. A test can name a server.
void App::start_updates(bool by_player) {
    Updates::Request request;
    request.version = version();
    request.program = program_file();
    const std::string address = environment("BEYOND_RELEASES");
    if (!address.empty()) request.address = can_be_loaded(address) ? address : std::string();
    else if (!by_player && !kCalledByDisplay) request.address.clear();
    if (!environment("RECOMPLAUNCHER").empty()) request.platform.way = UpdateSteps::Way::kLauncher;
    updates_.start(request);
}

// Opens the game. False if the program has to end.
bool App::begin() {
    std::string error;
    const double before = went_on_ = Clock::now();
    if (game_there_ == 0) game_there_ = before;
    if (!options_.counted()) standstill_.shown(before);
    clock_.start(before);
    take_events(window_, input_);  // the first room already asks how much of the window the game has
    if ((!opening_.goes_on() || files_.open(options_.folder, options_.saves, error)) && play_.start(program_, error)) {
        begun_ = true;
        first_ = steps_;
        exit_code_ = kDone;
        opening_.end();
        game_read_ = Clock::now();
        timings_.set_start(game_read_ - before);
        play_.about().device = this_device();
        play_.about().chip = screen_.chip();
        prepares_ = !options_.counted();
        return true;
    }
    log_line("beyond: %s", error.c_str());
    exit_code_ = kCannotStart;
    play_.stop();
    if (opening_.goes_on()) opening_.failed(error);
    return opening_.goes_on();
}

// Between two parts of that: if the last picture is a while ago, the first page gets another one. The browser would not show it, because
// there everything waits until frame() returns.
void App::go_on() {
    constexpr double kBetween = 1.0 / 30;
    const double passed = Clock::now() - went_on_;
    if (options_.counted() || kCalledByDisplay || !opening_.goes_on() || passed < kBetween) return;
    take_events(window_, input_);
    if (!window_.visible() || waits_for_context()) return play_.resume(), standstill_.interrupt();
    went_on_ += passed;
    steps_ += std::lround(passed * 60);
    play_.suspend();
    screen_.begin();
    opening_.draw(window_, seconds());
    screen_.show(false);
    play_.resume();
    standstill_.shown(Clock::now());
}

// Phones and browsers may take the OpenGL context away. Until there is a new one, and in it everything again that the last picture was drawn with, the
// game stands still, and so does its sound.
bool App::waits_for_context() {
    constexpr double kPart = 0.012;  // of a picture's time
    const bool is_there = window_.has_context(), is_new = window_.context() != context_;
    if (is_there && !is_new && renewed_ == 0) return false;
    sound_.pause(true);
    interrupt();
    if (!is_there) return true;
    const double begin = Clock::now();
    if (is_new) {
        context_ = window_.context();
        renewed_ = begin;
        is_whole_ = renew();
    }
    if (!is_whole_) return Clock::sleep(0.05), true;  // Another one may come and be better.
    while (play_.prepare_again()) {
        if (!options_.counted() && Clock::now() - begin > kPart) return true;
    }
    return false;
}

// Makes everything again.
bool App::renew() {
    std::string error;
    touch_picture_.forget();
    if (screen_.renew(error) && opening_.renew(error) && play_.renew(error)) return true;
    log_line("beyond: the new OpenGL context cannot be used: %s", error.c_str());
    return false;
}

bool App::frame() {
    if (!begun_ && !opening_.goes_on()) return !files_.ready() || begin();
    take_events(window_, input_);
    if (window_.closing()) return false;
    const auto is_due = [this](int64_t step) { return step <= steps_; };
    if (const auto loss = std::find_if(options_.losses.begin(), options_.losses.end(), is_due); loss != options_.losses.end()) {
        options_.losses.erase(loss);
        window_.lose_context();
    }
    if (waits_for_context()) return true;
    constexpr double kPart = 0.006;  // of a picture's time, for what is loading
    if (!begun_) opening_.work(kPart);
    const int steps = steps_due();
    const auto goes_on = [this] { return (!begun_ || !play_.ended()) && steps_ != options_.steps; };
    if (!begun_) return steps == 0 || (show_page(steps) && goes_on());
    if (steps > 0 && prepares_) return prepare(steps), goes_on();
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
        interrupt();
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

// Nobody counts the time from the last picture to the next one.
void App::interrupt() {
    clock_.interrupt();
    if (begun_) play_.about().pace.interrupt();
    timings_.interrupt();
    standstill_.interrupt();
}

// A picture of the first page. It goes by the clock, so that its light is no slower on a slow device. False if the program has to end.
bool App::show_page(int steps) {
    steps_ += steps;
    input_.begin_step(steps_ - 1);
    if (!opening_.step(input_)) return false;
    screen_.begin();
    opening_.draw(window_, seconds());
    save_picture(steps_ - 1);
    show_screen();
    if (page_shown_ == 0) page_shown_ = Clock::now();
    return !opening_.ready() || begin();
}

// Before its first step the game needs some shaders and its large files. The first page goes on until they are there.
void App::prepare(int steps) {
    screen_.begin();
    if (opening_.covers()) opening_.cover(window_, seconds(), 0);
    show_screen();
    standstill_.shown(Clock::now());
    prepares_ = play_.prepare();
    first_ = steps_ += steps;
}

void App::step() {
    if (std::find(options_.turns.begin(), options_.turns.end(), steps_) != options_.turns.end()) {
        window_.turn_phone();
        take_events(window_, input_);
    }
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
    if (drawn) {
        show_screen();
        keep_pace();
        standstill_.shown(Clock::now());
        if (standstill_.is_over()) tell_standstill();
    }
    constexpr int kBlack = 6;  // The title begins black, and one of its first steps takes long. Until then the browser's page may stay.
    if (drawn && !told_ && steps_ - first_ >= kBlack) {
        told_ = true;
        tell_opened();
        tell_start();
    }
    if (timings_.on() && options_.fast) {
        // The program would get far ahead of the graphics chip, and the next step that reads pixels back would wait for all of it.
        const double shown = Clock::now();
        screen_.wait();
        timings_.add(Timings::kGraphicsChip, Clock::now() - shown);
    }
}

void App::show_screen() {
    screen_.show(clock_.repeats() && !options_.fast);
    if (renewed_ == 0) return;
    log_line("There is a new OpenGL context. The first picture in it came after %.0f ms", (Clock::now() - renewed_) * 1000);
    renewed_ = 0;
    sound_.pause(false);
}

// "It is slow" can only be judged with this, and most devices are not here.
void App::tell_graphics() {
    log_line("Graphics: %s, %s, %s, shaders in %s, window of %d x %d pixels, density %.3g, display with %.0f Hz", screen_.maker().c_str(),
             screen_.chip().c_str(), screen_.driver().c_str(), screen_.language(), window_.whole_width(), window_.whole_height(),
             static_cast<double>(window_.touch_screen().density), window_.refresh_rate());
}

// The game shows itself. How long that took, for the log and for what a player sends us.
void App::tell_start() {
    std::string text;
    const auto add = [&](const char* what, double moment) {
        char part[80];
        std::snprintf(part, sizeof part, "%s%s after %.1f s", text.empty() ? "The start: " : ", ", what, moment - start_);
        if (moment > 0) text += part;
    };
    add("first page", page_shown_);
    add("original there", game_there_);
    add("game read", game_read_);
    add("its first picture", Clock::now());
    play_.about().start = text;
    if (!options_.log.empty()) log_line("%s", text.c_str());
}

// For how long the picture stood still, and which shaders it had to wait for because nobody had asked for them before.
void App::tell_standstill() {
    if (std::exchange(told_standstill_, true) || (options_.log.empty() && !options_.time)) return;
    std::string text = "The longest standstills in the first " + std::to_string(std::lround(Standstill::kFirst)) + " seconds: ";
    for (const Standstill::Still& still : standstill_.longest()) {
        char part[60];
        std::snprintf(part, sizeof part, "%s%.0f ms after %.1f s", &still == standstill_.longest() ? "" : ", ", still.length * 1000, still.at);
        text += part;
    }
    const char* between = ". Pictures waited for these shaders: ";
    for (const std::string_view name : play_.late_shaders()) (text += std::exchange(between, ", ")) += name;
    log_line("%s", text.c_str());
}

// The picture that is on the display now counts for the place that it shows. The log hears of every place that was left, because many
// handhelds end a program without telling it.
void App::keep_pace() {
    Pace& pace = play_.about().pace;
    const double now = options_.counted() ? seconds() : Clock::now();
    pace.shown(now);
    if (!options_.counted()) timings_.shown(now);
    if (options_.log.empty()) return;
    if (const Pace::Place* const left = pace.take_left(); left && left->seconds >= 1) log_line("%s", describe(*left).c_str());
    constexpr double kWhile = 60;
    if (told_pace_ || pace.played() < kWhile) return;
    told_pace_ = true;
    play_.log_report("After a minute of play");
    timings_.print(clock_.late_after());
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
    // First of all, because Android ends an app that the player has wiped away in the middle of the rest.
    if (exit_code_ == kDone && !options_.log.empty()) log_line("%s", kProgramEnds);
    if (begun_) tell_standstill();
    if (begun_ && !options_.log.empty()) play_.log_report("At the end");
    timings_.print(clock_.late_after());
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
    if (updates_.restarts()) updates_.take_place();
    home_.close();  // before the new version begins, which gives this log its other name
    if (updates_.restarts()) updates_.restart(arguments_);
    return exit_code_;
}

}  // namespace beyond
