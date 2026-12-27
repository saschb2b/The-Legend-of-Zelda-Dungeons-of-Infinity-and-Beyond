#include "app/app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>
#include <utility>

#include "app/setup.h"
#include "app/statistics_words.h"
#include "app/version.h"
#include "core/log.h"
#include "core/png.h"
#include "system/app_folder.h"
#include "system/device.h"
#include "system/own_pages.h"
#include "system/own_program.h"
#include "system/platform.h"
#include "system/program.h"
#include "system/real_files.h"
#include "view/quality_choice.h"

namespace beyond {

static constexpr const char* kName = "Dungeons of Infinity and Beyond";

int App::start(int count, char** arguments) {
    start_ = Clock::now();
    find_console();
    std::string error;
    if (!read_options(count, arguments, options_, error) ||
        (kArgumentsFile && !read_options_file(find_app_folder({}).path + "/" + kArgumentsFile, options_, error))) {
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

    if (!options_.controllers.empty() && !kCalledByDisplay) return ask_about_controllers();

    // Without FOLDER a player has opened the app. Otherwise a test or a web page has put the game there.
    const bool by_player = options_.folder.empty();
    if (by_player && goes_back()) return kDone;
    begin_program();
    if (by_player && !home_.open(options_)) {
        const std::string text = std::string(kName) + " is already open.";
        log_line("%s", text.c_str());
        if (show_box(kName, text, false)) return kCannotStart;
        home_.open(options_, true);  // most likely nobody plays there, and it hangs
    }
    if (options_.saves.empty()) options_.saves = find_app_folder({}).saves;
    pack_.open(options_);
    if (by_player && pack_.bytes().size == 0) error = pack_.missing();
    app_list_.open(AppList::request_of(options_));
    waits_for_page_ = !by_player && page_is_loading();
    if (!error.empty() || !film_.start(error) || (!by_player && !waits_for_page_ && !files_.open(options_.folder, options_.saves, error)) ||
        !window_.open(window_settings(), error) || !screen_.start(window_, error)) {
        log_line("beyond: %s", error.c_str());
        exit_code_ = kCannotStart;
        stop();
        if (by_player && !options_.hidden) show_box(kName, "The game cannot begin. " + error);
        return exit_code_;
    }
    if (options_.reports()) tell_graphics();
    if (options_.hdr_white > 0) pretend_hdr();
    if (options_.time) timings_.switch_on();
    if (options_.fast || options_.hidden) window_.set_waiting(false);
    if (options_.counted()) clock_.count_steps();
    display_.set_rate(options_.display);
    if (kCalledByDisplay) clock_.set_called_by_display();
    if (options_.scripted) input_.controllers.add_script(options_.input, options_.controller, options_.is_small_controller);
    if (!options_.second.empty()) input_.controllers.add_script(options_.second, ControllerKind::kPlayStation5, false, 1);
    input_.start(!options_.hidden);
    input_.add_fingers(options_.fingers);
    input_.add_keys(options_.keys);
    if (options_.touched) input_.touch.show();
    arguments_ = arguments;
    start_updates(by_player);
    start_statistics();
    if (by_player) {
        open_page();
        return kGoesOn;
    }
    if (waits_for_page_) {
        start_head();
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
    window.hdr = options_.hdr;
    window.pretends = options_.touched;
    window.touch = options_.touch;
    window.changes = !options_.turns.empty() || !options_.pulls.empty();
    window.loses = !options_.losses.empty();
    window.leaves = [this] {
        head_start_.rest();
        play_.leave();
        if (begun_) statistics_.rest(play_.about(), now());
        settle();  // Nobody may do so any more: a phone ends the program where it is.
    };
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
    if (has_little_memory()) {
        opening_.refuse("There is too little memory here.", "Hold R while you open any of your games, and start this one from the menu that comes.");
    }
    if (!options_.crashed && !options_.counted()) start_head();
}

void App::start_head() {
    HeadStart::Request request;
    request.pack = pack_.bytes();
    request.version = version();
    if (!options_.keep.empty()) request.mark = options_.keep + "/making-shaders";
    request.route = options_.head_start;
    request.has_chip = has_graphics_chip(screen_.chip());
    request.bright = window_.hdr.may_come;
    request.waits = opening_.waits_for_original();
    head_start_.start(request);
}

void App::work_ahead_of_game(HeadStart::Beside beside) {
    head_start_.work({window_.whole_width(), window_.whole_height()}, beside, page_took_);
}

// It must not come later because of what is done beside it. That may also hold up the driver in whatever the page asks of it. So the original gets as much
// time as everything else here takes longer than in an even picture. And if it comes so fast that it needs more, 30 pictures a second are enough for the page.
void App::bring_original(double seconds) {
    constexpr double kPicture = 1.0 / 60, kMuch = 0.020, kMost = 0.25;  // seconds. After more than that the page has to go on, too.
    const double begin = Clock::now();
    double part = seconds;
    if (!head_start_.is_over()) {
        const double others = brought_ > 0 ? begin - brought_ : 0;
        part = (is_unpacking_ ? kMuch : seconds) + std::clamp(others - (kPicture - seconds), 0.0, kMost);
    }
    opening_.work(part);
    brought_ = Clock::now();
    is_unpacking_ = brought_ - begin > 0.8 * part;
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
    if (by_player) tell_windows(version());
    updates_.start(request);
}

void App::start_statistics() {
    using End = StatisticsQueue::End;
    Statistics::Request request;
    request.address = Statistics::address_of(options_);
    if (request.address.empty()) return;
    if (!kCalledByDisplay) request.file = options_.saves + "/" + Statistics::kFile;  // the browser's files need more care, and it is rarely offline
    request.sender = this_sender(screen_.chip(), window_.whole_width(), window_.whole_height());
    request.before = options_.log_before.empty() ? End::kGood : options_.crashed ? End::kCrash : End::kCut;
    statistics_.start(request);
}

// Opens the game. False if the program has to end.
bool App::begin() {
    std::string error;
    const double before = went_on_ = Clock::now();
    page_took_ = 0;
    wait_for_own_pages();  // from here on there is something to lose
    if (game_there_ == 0) game_there_ = before;
    hurry(true);
    if (!options_.counted()) note_picture();
    clock_.start(before);
    if (!opening_.goes_on() && has_windows()) {  // Reading the game takes a moment, and nobody has drawn into the window yet.
        screen_.begin();
        screen_.clear();
        screen_.show();
    }
    take_events(window_, input_);  // the first room already asks how much of the window the game has
    if ((!opening_.goes_on() || files_.open(options_.folder, options_.saves, error)) && play_.start(program_, screen_.chip(), error)) {
        begun_ = true;
        first_ = steps_;
        exit_code_ = kDone;
        opening_.end();
        game_read_ = Clock::now();
        spent_.add(TimeSpent::kSteps, "reading the game", game_read_ - went_on_);
        timings_.set_start(game_read_ - before);
        play_.about().device = this_device();
        play_.about().title_stood = options_.title_stood || opening_.has_shown_title();
        play_.about().statistics.can = statistics_.can();
        if (opening_.story()) statistics_.add({"/title", "install", describe_arrival(*opening_.story())}, now());
        prepares_ = !options_.counted();
        return true;
    }
    log_line("beyond: %s", error.c_str());
    exit_code_ = kCannotStart;
    hurry(false);
    play_.stop();
    if (opening_.goes_on()) opening_.failed(error);
    return opening_.goes_on();
}

// Between two parts of that: if the last picture is a while ago, the first page gets another one. At least half of the time belongs to the reading, because a
// device without a graphics chip can need seconds for a picture, and something beside it may hold up the page. The browser would not show it, because there
// everything waits until frame() returns.
void App::go_on() {
    constexpr double kBetween = 1.0 / 30;
    const double begin = Clock::now(), passed = begin - went_on_;
    if (options_.counted() || kCalledByDisplay || !opening_.goes_on() || passed < std::max(kBetween, 2 * page_took_)) return;
    take_events(window_, input_);
    if (!window_.visible() || waits_for_context()) return play_.resume(), standstill_.interrupt();
    went_on_ += passed;
    steps_ += std::lround(passed * 60);
    play_.suspend();
    work_ahead_of_game(HeadStart::kGame);
    screen_.keep(false);
    screen_.begin();
    opening_.draw(window_, input_, screen_.framebuffer(), seconds());
    screen_.show();
    play_.resume();
    page_took_ = Clock::now() - begin;
    spent_.add(TimeSpent::kSteps, "reading the game", passed);
    note_picture();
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
    head_start_.lose();
    if (screen_.renew(error) && opening_.renew(error) && play_.renew(error)) return true;
    log_line("beyond: the new OpenGL context cannot be used: %s", error.c_str());
    return false;
}

// The page around the program in the browser loads the original game and says how far it is. The saves are only read after that, because until then
// somebody may play in another tab. False if there is something wrong with the folders.
bool App::wait_for_page() {
    take_events(window_, input_);
    if (brought_ > 0) page_took_ = Clock::now() - brought_;  // The browser draws it, and calls us once for each picture.
    if (!waits_for_context()) work_ahead_of_game(HeadStart::kNobody);
    brought_ = Clock::now();
    waits_for_page_ = page_is_loading();
    std::string error;
    if (waits_for_page_ || files_.open(options_.folder, options_.saves, error)) return true;
    log_line("beyond: %s", error.c_str());
    exit_code_ = kCannotStart;
    return false;
}

bool App::frame() {
    if (waits_for_page_) return wait_for_page();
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
    if (!begun_) bring_original(kPart);
    const int steps = steps_due();
    const auto goes_on = [this] { return (!begun_ || !play_.ended()) && steps_ != options_.steps; };
    if (!begun_) return steps == 0 || (show_page(steps) && goes_on());
    if (steps > 0 && prepares_) return prepare(steps), goes_on();
    const double stepped = Clock::now();
    const bool holds = begun_ && play_.holds();
    waits_ = !holds && steps > 0 && linger(steps);
    for (int i = 0; i < steps && !holds && !waits_ && goes_on(); i++) {
        if (i > 0) take_events(window_, input_);
        step();
    }
    settle();  // before the picture that says that something is saved
    updates_.work(play_.about(), kPart);  // after the steps: a script that wants the new version to begin ends the game at once
    app_list_.work(play_.about().app_list, options_.counted());
    const double begin = Clock::now();
    statistics_.work(play_.about(), play_.looks(), now());
    const double took = Clock::now() - begin;
    spent_.add(TimeSpent::kSteps, took);
    spent_.add(TimeSpent::kSteps, "statistics", took);
    if (steps > 0) {
        // A single long one is no reason for fewer pictures.
        const double long_one = std::min(Clock::now() - stepped, 2 * step_takes_ + 0.001);
        step_takes_ += (long_one - step_takes_) * (long_one > step_takes_ ? 0.2 : 0.05);
    }
    if (steps > 0 && steps_ > first_) show();
    if (steps > 0 && holds) interrupt();
    return goes_on();
}

// How many steps have to be taken now. After 0 it has waited a moment.
int App::steps_due() {
    if (!window_.visible()) {
        interrupt();
        Clock::sleep(0.05);
        return 0;
    }
    if (window_.take_change()) {
        const double before = clock_.refresh_rate();
        clock_.set_display(options_.display > 0 ? options_.display : window_.refresh_rate());
        if (clock_.refresh_rate() != before) extra_ = {};
        files_.try_again();  // whoever comes back to the game may have made room for it
    }
    set_pace_between();
    const int steps = options_.fast ? 1 : clock_.steps(Clock::now());
    if (clock_.missed() > 0 && play_.glides()) {
        if (!own_work_.was_long(steps_)) extra_.miss(Clock::now());
        between_.missed++;
    }
    if (steps == 0) {
        // The last picture was not kept if the window or its display just changed. Then it stays a little longer by itself.
        if (clock_.rest() > 0) Clock::sleep(clock_.rest());
        else if (!show_between() && !show_again()) Clock::sleep(0.005);
        return 0;
    }
    // In a test the pictures come after the same steps in every run.
    if (options_.counted()) return options_.every;
    return !options_.shots.empty() || !options_.film.file.empty() ? 1 : steps;
}

// Nobody counts the time from the last picture to the next one.
void App::interrupt() {
    clock_.interrupt();
    if (begun_) play_.about().pace.interrupt(), play_.about().frame_rate.interrupt(), play_.about().journey.benchmark.interrupt();
    timings_.interrupt();
    standstill_.interrupt();
}

// A picture of the first page. It goes by the clock, so that its light is no slower on a slow device. False if the program has to end.
bool App::show_page(int steps) {
    change_window();
    steps_ += steps;
    input_.begin_step(steps_ - 1);
    if (!opening_.step(input_)) return false;
    const double begin_drawing = Clock::now();
    begin_picture();
    opening_.draw(window_, input_, screen_.framebuffer(), seconds());
    save_picture(steps_ - 1);
    show_screen();
    page_took_ = Clock::now() - begin_drawing;
    page_pictures_++;
    if (page_shown_ == 0) page_shown_ = Clock::now();
    work_ahead_of_game(is_unpacking_ ? HeadStart::kOriginal : HeadStart::kNobody);
    return !opening_.ready() || begin();
}

// Before its first step the game needs some shaders and its large files. The first page goes on until they are there. Somebody may still have a few of the
// shaders in work, or measure the graphics chip.
void App::prepare(int steps) {
    begin_picture();
    if (opening_.covers()) opening_.cover(window_, input_, screen_.framebuffer(), seconds(), 0);
    else screen_.clear();
    show_screen();
    note_picture();
    const double begin = Clock::now();
    play_.set_canvas(screen_.framebuffer(), screen_.is_bright());
    if (head_start_.is_over()) prepares_ = play_.prepare();
    else if (head_start_.end({window_.whole_width(), window_.whole_height()}, play_.knows_computer())) play_.take(head_start_);
    spent_.add(TimeSpent::kDrawing, Clock::now() - begin);
    first_ = steps_ += steps;
}

// For tests: the phone is turned now, or the window pulled
void App::change_window() {
    const auto turn = std::find_if(options_.turns.begin(), options_.turns.end(), [this](int64_t step) { return step <= steps_; });
    const auto pull = std::find_if(options_.pulls.begin(), options_.pulls.end(), [this](const Options::Pull& one) { return one.step <= steps_; });
    if (turn != options_.turns.end()) {
        options_.turns.erase(turn);
        window_.turn_phone();
    } else if (pull != options_.pulls.end()) {
        window_.pull(pull->width, pull->height);
        options_.pulls.erase(pull);
    } else {
        return;
    }
    take_events(window_, input_);
}

// The HD-2D view shows this moment for longer than the game has time for. As long as it wants to there are pictures without a step: the game stands
// still, and so do its clock and its chance, so that everything goes on afterwards as if nothing had been. Whoever presses something has seen enough,
// or looks at another window. Nor does anybody see it before or after a film.
bool App::linger(int steps) {
    if (!play_.lingers()) return false;
    change_window();
    if (input_.take_press() || !film_.wait(steps_ - 1, steps)) {
        play_.stop_lingering();
        return false;
    }
    clock_.stand_still(Clock::now());
    timings_.wait();
    play_.linger(steps);
    return true;
}

void App::step() {
    change_window();
    input_.begin_step(steps_);
    timings_.begin_step();
    const double begin = Clock::now();
    clock_.begin_step(begin);
    play_.about().waited = opening_.covers() ? opening_.waited(seconds()) + 1 : 0;
    play_.step(steps_);
    const double took = Clock::now() - begin;
    timings_.add(Timings::kSteps, took);
    spent_.add(TimeSpent::kSteps, took);
    steps_++;
}

// What the game has written goes to the disk. That of a slow card takes its time.
void App::settle() {
    const double begin = Clock::now();
    std::string error;
    if (!files_.settle(error)) log_line("Not everything could be saved. %s", error.c_str());
    const double took = Clock::now() - begin;
    timings_.add(Timings::kSteps, took);
    spent_.add(TimeSpent::kSteps, took);
    spent_.add(TimeSpent::kSteps, "saving", took);
}

// It need not be kept where every refresh has a picture of its own.
void App::begin_picture() {
    screen_.keep(clock_.repeats() && !options_.fast && !(clock_.every() == 1 && play_.glides()));
    screen_.begin();
}

// Draws the picture that belongs to the last step and shows it.
void App::show() {
    const double begin = Clock::now();
    begin_picture();
    const int count = options_.counted() ? options_.between + 1 : 1;  // of pictures for this step
    play_.set_canvas(screen_.framebuffer(), screen_.is_bright());
    const ShownPart part = shown_part();
    const bool is_saved = is_shot(steps_ - 1) || film_.wants(steps_ - 1);
    play_.show_to(seen_pictures_.next(steps_ - 1, is_saved));
    const bool drawn = play_.draw(part);
    if (!drawn && is_saved) play_.draw_last();
    shows_ = static_cast<double>(steps_) - 1 + (play_.glides() ? part.much : 1);
    if (drawn) input_.pointers.forget_tap();
    if (drawn) draw_touch();
    if (drawn && opening_.covers()) {
        screen_.begin();
        opening_.cover(window_, input_, screen_.framebuffer(), seconds(), steps_ - 1 - first_);
    }
    const double took = Clock::now() - begin;
    timings_.add(Timings::kDrawing, took);
    spent_.add(TimeSpent::kDrawing, took);
    save_picture(steps_ - 1, count == 1);
    for (int i = 2; i <= count; i++) {
        if (drawn) show_screen();
        if (i == 2) measure_between(begin, between_.first_chip);
        const double again = Clock::now();
        screen_.begin();
        if (drawn && play_.draw_again(static_cast<double>(i) / count)) {
            draw_touch(false);
            between_.pictures++;
            between_.seconds += Clock::now() - again;
        }
        measure_between(again, between_.chip);
        save_picture(steps_ - 1, i == count);
    }
    if (drawn) {
        show_screen();
        keep_pace();
        note_picture();
        if (standstill_.is_over()) tell_standstill();
    }
    constexpr int kBlack = 6;  // The title begins black, and one of its first steps takes long. Until then the browser's page may stay.
    if (drawn && !told_ && steps_ - first_ >= kBlack) {
        told_ = true;
        hurry(false);
        tell_opened();
        tell_start();
        has_proved();
        app_list_.start();
    }
    if (timings_.on() && options_.fast) {
        // The program would get far ahead of the graphics chip, and the next step that reads pixels back would wait for all of it.
        const double shown = Clock::now();
        screen_.wait();
        timings_.add(Timings::kGraphicsChip, Clock::now() - shown);
    }
}

void App::show_screen() {
    const double begin = Clock::now();
    screen_.show();
    if (display_.rate() > 0) {
        screen_.wait();
        display_.show(shows_);
    }
    spent_.add(TimeSpent::kShowing, Clock::now() - begin);
    if (renewed_ == 0) return;
    log_line("There is a new OpenGL context. The first picture in it came after %.0f ms", (Clock::now() - renewed_) * 1000);
    renewed_ = 0;
    sound_.pause(false);
}

// One has come to the display. So many seconds since the last one were spare, for rooms that nobody sees yet.
void App::note_picture(double ahead) {
    own_work_.add(steps_, spent_.work() - ahead, spent_.on("rooms"));
    standstill_.shown(Clock::now(), spent_);
    spent_.clear();
}

// The buttons on a touch screen, and what is around the game's picture then.
void App::draw_touch(bool is_new) {
    if (!input_.touch.shown()) return touch_picture_.stop();
    if (!touch_picture_.started()) {
        std::vector<uint8_t> file;
        std::string error;
        files_.read("touch/controls.png", file);
        if (!touch_picture_.start({file.data(), file.size()}, error)) log_line("beyond: the buttons cannot be drawn: %s", error.c_str());
    }
    screen_.begin();
    touch_picture_.draw(input_.touch, window_, options_.counted() ? seconds() : Clock::now(), play_.fills_window(), is_new);
}

// --hdr
void App::pretend_hdr() {
    HdrDisplay display;
    display.on = display.measured = true;
    display.white = static_cast<float>(options_.hdr_white);
    display.brightest = display.whole = static_cast<float>(options_.hdr_brightest);
    screen_.pretend(display);
}

bool App::is_shot(int64_t step) const { return !waits_ && std::find(options_.shots.begin(), options_.shots.end(), step) != options_.shots.end(); }

// For --shots, which has one for each step, the last one of it, and --film.
void App::save_picture(int64_t step, bool is_last) {
    const bool shot = is_last && is_shot(step);
    if (!shot && !film_.wants(step)) return;
    const Pixels picture = screen_.read();
    if (film_.wants(step)) film_.add(picture);
    if (!shot) return;
    const auto save = [&](const char* name, const auto& pixels) {
        const std::vector<uint8_t> file = write_png(pixels, Packing::kQuick);
        const std::string path = options_.shots_to + "/" + name + std::to_string(step) + ".png";
        std::string error;
        if (!write_quickly(path, {file.data(), file.size()}, error)) log_line("beyond: %s cannot be written: %s", path.c_str(), error.c_str());
    };
    save("shot_", picture);
    if (options_.hdr_white > 0 && screen_.is_bright()) {
        save("hdr_", screen_.read_light());
        log_line("beyond: %d pixels of picture %d are no colour", screen_.count_wrong(), static_cast<int>(step));
    }
    if (!options_.kinds || !begun_) return;
    screen_.begin();
    play_.draw_kinds();
    save("kinds_", screen_.read());
}

int App::stop() {
    wait_for_own_pages();
    // First of all, because Android ends an app that the player has wiped away in the middle of the rest.
    if (exit_code_ == kDone && !options_.log.empty()) log_line("%s", kProgramEnds);
    if (updates_.restarts()) updates_.take_place();  // here already, or a player whose device hangs at the end would have to load it again
    if (begun_) tell_standstill();
    if (begun_ && !options_.log.empty()) play_.log_report("At the end");
    timings_.print(clock_.late_after());
    tell_between();
    film_.stop();
    if (begun_) statistics_.end(play_.about(), now());
    play_.stop();
    files_.try_again();
    settle();
    home_.leave_saves();  // the last of them are on the disk, and some devices hang in the rest
    if (exit_code_ == kDone) exit_code_ = play_.exit_code();
    head_start_.stop();
    if (!begun_) opening_.stop();
    if (!begun_ && opening_.story()) statistics_.add({"/title", "install", describe_arrival(*opening_.story())}, now());
    begun_ = false;
    opening_.stop();
    touch_picture_.stop();
    screen_.stop();
    input_.stop();
    window_.close();
    statistics_.stop();
    app_list_.stop();
    updates_.stop();
    home_.close();  // before the new version begins, which gives this log its other name
    if (updates_.restarts()) updates_.restart(arguments_);
    else if (exit_code_ == kDone) ends_well();
    end_program();
    return exit_code_;
}

}  // namespace beyond
