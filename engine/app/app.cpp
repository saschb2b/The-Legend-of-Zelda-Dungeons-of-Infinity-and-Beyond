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
#include "language/keys.h"
#include "net/epic.h"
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
    if (options_.lacks_folder() && environment("BEYOND_AS_PLAYER").empty()) {
        log_line("beyond: %s is for tests, and this one does not say where it may write. Name FOLDER or --data DIR, otherwise it is the folder of whoever plays here",
                 options_.of_test.c_str());
        return kLacksFolder;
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
    if (by_player) wait_for_previous_program();
    begin_program();
    if (by_player && !home_.open(options_)) {
        choose_language();
        const Sentence open_already = {text::start_open_already, {{value::game, kName}}};
        log_line("%s", Texts::english(open_already).c_str());
        if (show_box(kName, languages_.texts.say(open_already), false)) return kCannotStart;
        home_.open(options_, true);  // most likely nobody plays there, and it hangs
    }
    if (options_.saves.empty()) options_.saves = find_app_folder({}).saves;
#ifdef __APPLE__
    if (!by_player) Home::read_driver(options_);
#endif
    if (options_.tries_hdr) hdr_trial_.start(options_.folder);
    if (by_player && !options_.hidden && !options_.benchmark) display_trial_.start(options_.folder, options_.saves);
    const std::string away = options_.hidden ? environment("BEYOND_TEST_HDR_AWAY") : std::string();
    if (std::sscanf(away.c_str(), "%d:%d", &hdr_away_from_, &hdr_away_until_) != 2) hdr_away_until_ = 0;
    pack_.open(options_);
    choose_language();
    if (by_player && pack_.bytes().size == 0) error = pack_.missing();
    if (by_player && error.empty() && !prelude_.start(options_, home_, window_settings(), pack_, languages_.texts)) {
        prelude_.stop();
        log_line("%s", kProgramEnds);
        home_.close();
        end_program();
        return kDone;
    }
    app_list_.open(AppList::request_of(options_));
    waits_for_page_ = !by_player && page_is_loading();
    if (!error.empty() || !film_.start(error) || (!by_player && !waits_for_page_ && !files_.open(options_.folder, options_.saves, error)) ||
        !window_.open(window_settings(), error) || !screen_.start(window_, error)) {
        log_line("beyond: %s", error.c_str());
        exit_code_ = kCannotStart;
        stop();
        if (by_player && !options_.hidden) show_box(kName, languages_.texts.say(text::start_cannot_begin) + " " + error);
        return exit_code_;
    }
    hdr_trial_.know(screen_.chip());
    if (options_.reports()) tell_graphics();
    if (options_.hdr_white > 0) pretend_hdr();
    if (options_.hidden) {
        const auto test = environment("BEYOND_TEST_MINIMIZE");
        if (std::sscanf(test.c_str(), "%d:%d", &minimize_at_, &minimize_seconds_) != 2 || minimize_seconds_ <= 0) minimize_at_ = -1;
    }
    if (options_.time) timings_.switch_on();
    if (options_.fast || options_.hidden) window_.set_waiting(false);
    if (options_.counted()) clock_.count_steps();
    display_.set_rate(options_.display);
    window_.limit = options_.limit;
    if (kCalledByDisplay) clock_.set_called_by_display();
    if (options_.scripted) input_.controllers.add_script(options_.input, options_.controller, options_.is_small_controller);
    if (!options_.sticks.empty()) input_.controllers.push_sticks(options_.sticks);
    if (!options_.second.empty()) input_.controllers.add_script(options_.second, ControllerKind::kPlayStation5, false, 1);
    if (!options_.second_sticks.empty()) input_.controllers.push_sticks(options_.second_sticks, 1);
    if (!options_.third.empty()) input_.controllers.add_script(options_.third, ControllerKind::kNintendo, false, 2);
    if (!options_.fourth.empty()) input_.controllers.add_script(options_.fourth, ControllerKind::kXbox, false, 3);
    input_.start(!options_.hidden);
    // A hidden scene can photograph either display. Its scripted fingers belong to the lower one alone.
    if (options_.hidden && !environment("BEYOND_TEST_COMPANION").empty()) {
        window_.companion.width = window_.whole_width();
        window_.companion.height = window_.whole_height();
    } else input_.add_fingers(options_.fingers);
    input_.add_keys(options_.keys);
    input_.add_mouse(options_.mouse);
    if (options_.touched) input_.touch.show();
    arguments_ = arguments;
#if !defined(BEYOND_XBOX) && !defined(BEYOND_OFFLINE)
    start_updates(by_player);
    program_.can_replace = updates_.can_replace();
    start_statistics();
#endif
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

// As soon as there is something to say. Without FOLDER that is the first page, or that the game is open already, otherwise the game itself.
void App::choose_language() {
    languages_.open(pack_.bytes().size > 0 ? pack_.bytes() : own_pack(), options_.saves);
    languages_.begin(options_.language, !options_.counted());
}

WindowSettings App::window_settings() {
    WindowSettings window;
    window.title = kName;
    window.hidden = options_.hidden;
#if defined(__WIIU__)
    // One window for both displays. GX2 scales from the size of the GamePad to the TV.
    window.width = 854;
    window.height = 480;
    window.fixed = true;
    window.full_screen = false;
#else
    window.width = options_.width;
    window.height = options_.height;
    window.full_screen = !options_.window && options_.width == 0;
    window.fixed = options_.width > 0;
#endif
    window.hdr = options_.hdr;
    window.hdr.is_away = is_hdr_away();
    window.hdr.is_black = options_.hidden && environment("BEYOND_TEST_HDR_BLACK") == "1";
    window.before_hdr = [this] { hdr_trial_.begin(); };
    window.pretends = options_.touched;
    window.touch = options_.touch;
    window.changes = !options_.turns.empty() || !options_.pulls.empty();
    window.loses = !options_.losses.empty();
    window.leaves = [this] {
        head_start_.rest();
        play_.leave();
        screen_.rest();
        if (begun_ && !files_.guest()) statistics_.rest(play_.about(), now());
        settle();  // Nobody may do so any more: a phone ends the program where it is.
    };
    return window;
}

// The first page, and behind it the original game on its way here.
void App::open_page() {
    Arrival::Request request;
    request.folder = options_.folder;
#if defined(BEYOND_OFFLINE)
    request.address.clear();
#elif defined(BEYOND_XBOX)
    request.second = Arrival::kSecond;
#else
    request.beside_program = program_folder();
    if (!options_.from.empty()) request.address = options_.from;
    else request.second = Arrival::kSecond;
#endif
    request.fingers = input_.touch.shown();
    opening_.start(pack_.bytes(), languages_.texts, request, window_.can_lose_context());
    if (has_little_memory()) opening_.refuse(text::start_too_little_memory, text::start_too_little_memory_help);
#ifdef __APPLE__
    if (options_.driver.needs_picture() || (options_.driver.slow() && options_.driver.flat())) return;
#endif
    if (!options_.crashed && !options_.counted()) start_head();
}

#ifdef __APPLE__
// A driver can spend minutes inside a single draw. Let the waiting page move between the small ones. Count only the work on the shader itself.
void App::try_driver() {
    DriverTrial& driver = options_.driver;
    const bool drew = head_start_.try_one(pack_.bytes(), driver);
    if (driver.needs_picture()) return;
    log_line("First drawings: %d shader%s, %.3f seconds of work in %.3f seconds, limit %.1f seconds of work. %s%s",
             driver.count(), driver.count() == 1 ? "" : "s", driver.work(), driver.elapsed(), DriverTrial::kLimit,
             driver.flat() ? "Flat view" : "HD-2D", drew ? "" : " (drawing failed)");
    if (driver.slow()) head_start_.end_trial();
    else if (!options_.crashed && !options_.counted()) start_head();
}
#endif

void App::start_head() {
#if defined(BEYOND_SDL_FLAT)
    return;  // no shader compilation or measurement
#endif
    HeadStart::Request request;
    request.pack = pack_.bytes();
    request.version = "2";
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
    if (by_launcher()) {
        request.platform.way = UpdateSteps::Way::kLauncher;
        request.address.clear();
        updates_.start(request);
        return;
    }
    request.program = program_file();
    const std::string address = environment("BEYOND_RELEASES");
    if (!address.empty()) request.address = can_be_loaded(address) ? address : std::string();
    else if (!by_player && !kCalledByDisplay) request.address.clear();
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
    if (!opening_.goes_on()) choose_language();  // now the browser has the settings, too
    page_took_ = 0;
    wait_for_own_pages();  // from here on there is something to lose
    if (game_there_ == 0) game_there_ = before;
    if (opening_.goes_on()) leave_out_of_backups(options_.folder + "/" + Files::kPackage);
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
#ifdef __APPLE__
        Home::keep_driver(options_.driver, files_);
        head_start_.end_trial(&play_.graphics());
#endif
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
        if (options_.hidden && environment("BEYOND_TEST_ONLINE_PAGES") == "1") {
            if (!test_epic_pages(false)) {
                log_line("Could not load online pages.");
                exit_code_ = kCannotStart;
                return false;
            }
            log_line("Online pages ready.");
        }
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
    const double passed = Clock::now() - went_on_;
    if (options_.counted() || kCalledByDisplay || !opening_.goes_on() || passed < std::max(kBetween, 2 * page_took_)) return;
    take_events(window_, input_);
    while (!window_.may_load() && !window_.closing()) {
        Clock::sleep(0.05);
        take_events(window_, input_);
    }
    if (!window_.visible() || waits_for_context()) return play_.resume(), standstill_.interrupt();
    went_on_ += passed;
    steps_ += std::lround(passed * 60);
    const double begin = Clock::now();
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
    if (prelude_.closed()) return false;
    if (waits_for_page_) return wait_for_page();
    if (!begun_ && !opening_.goes_on()) return !files_.ready() || begin();
    if (minimize_at_ >= 0 && steps_ >= minimize_at_) pretend_minimized();
    take_events(window_, input_);
    if (window_.closing() && !asks_before_end()) return false;
    const auto is_due = [this](int64_t step) { return step <= steps_; };
    if (const auto loss = std::find_if(options_.losses.begin(), options_.losses.end(), is_due); loss != options_.losses.end()) {
        options_.losses.erase(loss);
        window_.lose_context();
    }
    window_.hdr.is_away = is_hdr_away();
    // The player has just switched HDR on, or the window has come to a display that has it. The last picture says already that this takes a moment.
    if (std::exchange(window_.hdr.needs_context, false)) {
        is_for_hdr_ = true;
        window_.lose_context();
    }
    if (waits_for_context()) return true;
    constexpr double kPart = 0.006;  // of a picture's time, for what is loading
    if (!begun_) bring_original(kPart);
    const int steps = steps_due();
    const auto goes_on = [this] { return (!begun_ || !play_.ended()) && steps_ != options_.steps; };
    if (!begun_) return steps == 0 || (show_page(steps) && goes_on());
    if (steps > 0 && prepares_) return play_.keep_line(), prepare(steps), goes_on();
    const double stepped = Clock::now();
    const bool holds = window_.visible() && play_.holds();
    waits_ = window_.visible() && !holds && steps > 0 && linger(steps);
    const bool catch_up = !options_.counted() && steps > 0 && play_.behind();
    // Keep serving the window between short runs of steps that the host has already taken.
    for (int i = 0; (i < steps + (catch_up ? 1 : 0) || (i > 0 && i < 32 && play_.catching_up())) && !holds && !waits_ && goes_on(); i++) {
        if (i > 0) {
            take_events(window_, input_);
            if (!window_.visible()) break;
        }
        if (!play_.before_input(steps_)) {
            if (i == 0) {
                if (!window_.visible()) return goes_on();
                if (play_.tells_silence()) {
                    begin_picture();
                    play_.tell_silence(screen_.framebuffer());
                    screen_.show();
                } else if (!show_again()) Clock::sleep(0.001);
                return goes_on();
            }
            break;
        }
        step();
    }
    play_.flush_online();
    settle();  // before the picture that says that something is saved
    judge_hdr();
    updates_.work(play_.about(), kPart);  // after the steps: a script that wants the new version to begin ends the game at once
    app_list_.work(play_.about().app_list, options_.counted());
    const double begin = Clock::now();
    if (!files_.guest()) statistics_.work(play_.about(), play_.looks(), now());
    const double took = Clock::now() - begin;
    spent_.add(TimeSpent::kSteps, took);
    spent_.add(TimeSpent::kSteps, "statistics", took);
    if (steps > 0) {
        // A single long one is no reason for fewer pictures.
        const double long_one = std::min(Clock::now() - stepped, 2 * step_takes_ + 0.001);
        step_takes_ += (long_one - step_takes_) * (long_one > step_takes_ ? 0.2 : 0.05);
    }
    if (steps > 0 && steps_ > first_ && window_.visible() && !play_.catching_up()) show();
    if (steps > 0 && (holds || waits_)) play_.keep_line();
    if (steps > 0 && holds) interrupt();
    return goes_on();
}

// How many steps have to be taken now. After 0 it has waited a moment.
int App::steps_due() {
    if (!window_.visible()) {
        interrupt();
        if (!begun_ || !play_.meeting()) {
            Clock::sleep(0.05);
            return 0;
        }
        // The player may have gone to tell a friend the code. No pictures, but both games still need their steps.
        spent_.clear();
        const double now = Clock::now();
        if (now < next_hidden_step_) {
            if (!options_.together_test) play_.keep_line();
            Clock::sleep(std::min(next_hidden_step_ - now, 0.002));
            return 0;
        }
        const double step = 1 / clock_.speed();
        next_hidden_step_ = std::max(now, next_hidden_step_ + step);
        return 1;
    }
    next_hidden_step_ = 0;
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
        const bool pump = begun_ && play_.meeting() && !options_.together_test;
        if (pump) play_.keep_line();
        // The last picture was not kept if the window or its display just changed. Then it stays a little longer by itself.
        if (clock_.rest() > 0) Clock::sleep(pump ? std::min(clock_.rest(), 0.002) : clock_.rest());
        else if (!show_between() && !show_again()) Clock::sleep(pump ? 0.002 : 0.005);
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
    if (!window_.visible()) passage_.interrupt(), inside_.interrupt();  // count driver stalls even while the game waits on the stairs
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
#ifdef __APPLE__
    if (options_.driver.needs_picture()) {
        try_driver();
        return true;
    }
#endif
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
    const double now = Clock::now();
    clock_.stand_still(now);
    timings_.wait();
    const bool sample = options_.hidden && options_.film.file.empty() &&
                        std::find(options_.shots.begin(), options_.shots.end(), steps_ - 1) == options_.shots.end() && files_.exists("nova-stage.txt");
    play_.linger(steps, options_.counted() || options_.saves_pictures() ? -1 : now - last_game_picture_, sample);
    return true;
}

void App::step() {
    change_window();
    if (options_.hidden && window_.companion.width > 0) {
        for (const auto& tap : options_.fingers) {
            if (tap.end != steps_) continue;
            window_.companion.x = tap.x;
            window_.companion.y = tap.y;
        }
    }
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
    play_.settle();
    const double took = Clock::now() - begin;
    timings_.add(Timings::kSteps, took);
    spent_.add(TimeSpent::kSteps, took);
    spent_.add(TimeSpent::kSteps, "saving", took);
}

// It need not be kept where every refresh has a picture of its own.
void App::begin_picture() {
    screen_.keep(!options_.fast && (play_.online() || (clock_.repeats() && !(clock_.is_full() && play_.glides()))));
    screen_.begin();
}

// Draws the picture that belongs to the last step and shows it.
void App::show() {
    const double begin = Clock::now();
    if (!waits_) last_game_picture_ = begin;
    begin_picture();
    const int count = options_.counted() ? options_.between + 1 : 1;  // of pictures for this step
    play_.set_canvas(screen_.framebuffer(), screen_.is_bright());
    const ShownPart part = shown_part();
    const bool is_saved = is_shot(steps_ - 1) || film_.wants(steps_ - 1);
    const bool tells_texts = options_.texts && is_shot(steps_ - 1);
    play_.show_to(seen_pictures_.next(steps_ - 1, is_saved));
    if (tells_texts) play_.note_texts();
    const bool drawn = play_.draw(part);
    if (!drawn && is_saved) play_.draw_last();
    if (tells_texts) play_.tell_texts(steps_ - 1);
    shows_ = static_cast<double>(steps_) - 1 + (play_.glides() ? part.much : 1);
    if (drawn) input_.pointers.end_picture();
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
        display_trial_.shown(!play_.about().pace.shows_page() && !play_.makes_shaders(), files_);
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
    prelude_.first_picture();
    if (display_.rate() > 0) {
        screen_.wait();
        display_.show(shows_);
    }
    spent_.add(TimeSpent::kShowing, Clock::now() - begin);
    if (renewed_ == 0) return;
    note_silence();
    log_line("There is a new OpenGL context, %s. The first picture in it came after %.0f ms, and until then the window answered at least every %.0f ms",
             screen_.driver().c_str(), (Clock::now() - renewed_) * 1000, longest_silence_ * 1000);
    renewed_ = longest_silence_ = asked_ = 0;
    sound_.pause(false);
}

// One has come to the display. So many seconds since the last one were spare, for rooms that nobody sees yet.
void App::note_picture(double ahead) {
    own_work_.add(steps_, spent_.work() - ahead, spent_.on("rooms"));
    const double now = Clock::now();
    standstill_.shown(now, spent_);
    if (begun_ && !told_passage_ && options_.reports() && (play_.about().pace.latest() || play_.has_rooms())) {
        passage_.shown(now, spent_, play_.graphics().first_drawings());
        const int room = play_.visible_room();
        inside_.shown(now, spent_, play_.graphics().first_drawings(), room >= 0);
        if (entrance_ < 0) entrance_ = room;
        else if (room >= 0 && room != entrance_) tell_passage();
    }
    play_.graphics().clear_first_drawings();
    spent_.clear();
}

// The buttons on a touch screen, and what is around the game's picture then.
void App::draw_touch(bool is_new) {
    if (!input_.touch.shown()) return touch_picture_.stop();
    const std::string labels = "touch/" + languages_.texts.language() + "/glass";
    if (touch_picture_.started() && touch_picture_.language() != languages_.texts.language() &&
        (files_.pack().find(labels) || files_.pack().find("touch/" + touch_picture_.language() + "/glass"))) touch_picture_.stop();
    if (!touch_picture_.started()) {
        std::vector<uint8_t> file;
        std::string error;
        files_.read("touch/controls.png", file);
        std::vector<uint8_t> extra;
        if (const auto* entry = files_.pack().find(labels)) files_.pack().read(*entry, extra, error);
        if (!touch_picture_.start({file.data(), file.size()}, error, extra)) log_line("beyond: the buttons cannot be drawn: %s", error.c_str());
    }
    if (touch_picture_.language() != languages_.texts.language()) {
        std::vector<uint8_t> letters;
        files_.read("touch/letters.txt", letters);
        touch_picture_.name(input_.touch, languages_.texts, {reinterpret_cast<const char*>(letters.data()), letters.size()});
    }
    screen_.begin();
    touch_picture_.draw(input_.touch, input_.editor, play_.graphics(), window_, options_.counted() ? seconds() : Clock::now(), play_.fills_window(), is_new);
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
    prelude_.stop();
    wait_for_own_pages();
    if (begun_ && options_.hidden && environment("BEYOND_TEST_ONLINE_PAGES") == "1") {
        if (test_epic_pages(true)) log_line("Online pages read.");
        else exit_code_ = kCannotStart;
    }
    // First of all, because Android ends an app that the player has wiped away in the middle of the rest.
    if (exit_code_ == kDone && !options_.log.empty()) log_line("%s", kProgramEnds);
    if (begun_ && play_.ended() && !was_asked_) hdr_trial_.leave();
    if (updates_.restarts()) updates_.take_place();  // here already, or a player whose device hangs at the end would have to load it again
    if (begun_) tell_standstill();
    if (begun_ && (play_.about().pace.latest() || entrance_ >= 0)) tell_passage();
    if (begun_ && !options_.log.empty()) play_.log_report("At the end");
    timings_.print(clock_.late_after());
    tell_between();
    film_.stop();
    if (begun_ && !files_.guest()) statistics_.end(play_.about(), now());
    play_.stop();
    files_.try_again();
    settle();
    home_.leave_saves();  // the last of them are on the disk, and some devices hang in the rest
    if (!play_.finish_helper()) {
        log_line("The shader helper has not left the driver in ten seconds. The saves are on disk. Ending the program now.");
        home_.close();
        end_without_driver();
    }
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
