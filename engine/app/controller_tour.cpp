#include "app/controller_tour.h"

#include <iterator>
#include <utility>

#include "app/app.h"
#include "app/first_page.h"
#include "app/version.h"
#include "core/log.h"
#include "system/controller_report.h"
#include "system/program.h"
#include "system/real_files.h"

namespace beyond {

namespace {

struct Question {
    const char* text;
    int presses;         // so many answers it wants
    double quiet = 0.6;  // seconds after the last one. A thumb that slides says nothing
};

// Steam's sign is not among them, because Steam opens itself then.
constexpr Question kQuestions[] = {
    {"Press the four buttons, one after the other: below, right, left, above.", 4},
    {"The cross: up, right, down, left.", 4},
    {"The shoulder buttons: upper left, upper right, lower left, lower right.", 4},
    {"Press the left stick in, then the right one.", 2},
    {"The small buttons in the middle: left, right, three dots.", 3},
    {"On the back: upper left, lower left, upper right, lower right.", 4},
    {"Turn the left stick around once, all the way out.", 1, 1.5},
    {"The same with the right stick.", 1, 1.5},
    {"Slide over the left pad, then press it.", 1, 1.5},
    {"Slide over the right pad, then press it.", 1, 1.5},
    {"Does it shake? The lower button for yes, the right one for no.", 1},
};
constexpr int kCount = static_cast<int>(std::size(kQuestions));

}  // namespace

bool ControllerTour::is_over() const { return number_ >= kCount; }
bool ControllerTour::shakes() const { return number_ == kCount - 1; }
const char* ControllerTour::question() const { return is_over() ? "That was all, thank you." : kQuestions[number_].text; }

FirstStart::Page ControllerTour::page() const {
    FirstStart::Page page;
    page.line = question();
    page.progress = static_cast<double>(number_) / kCount;
    page.stands = is_over();
    page.detail = std::to_string(number_ + 1) + " of " + std::to_string(kCount) + ". What it does not have: N on the keyboard, or wait for ten seconds.";
    if (number_ == 0) page.detail = "Then " + std::to_string(kCount - 1) + " more, each comes by itself. On the keyboard N leaves one out, and E ends it.";
    if (is_over()) page.detail = "It is all in " + file_ + ", and so is whatever you still try, like turning it off and on again. E on the keyboard ends it.";
    return page;
}

bool ControllerTour::update(double now, bool pressed, bool leaves_out) {
    constexpr double kApart = 0.3, kMissing = 4, kLong = 10;  // seconds. What comes of one press comes sooner one after the other
    if (is_over()) return false;
    if (pressed) {
        presses_ += now >= last_ + kApart;
        last_ = now;
    }
    const Question& asked = kQuestions[number_];
    const bool is_done = presses_ > 0 && now >= last_ + (presses_ >= asked.presses ? asked.quiet : kMissing);
    const bool has_waited = presses_ == 0 && number_ > 0 && now >= begin_ + kLong;  // before the first there is time to take the controller
    if (!(leaves_out || is_done || has_waited)) return false;
    number_++;
    presses_ = 0;
    begin_ = now;
    return true;
}

// --- With a window ---------------------------------------------------------------------------------------------------

namespace {

// What the game has in this step, in the words of its scripts. A key that is only typed by the controller does not get so far.
void note_game(const Input& input, ControllerReport& report) {
    constexpr const char* kNames[] = {"gp_face1",  "gp_face2",  "gp_face3",  "gp_face4",  "gp_shoulderl", "gp_shoulderr", "gp_shoulderlb", "gp_shoulderrb",
                                      "gp_select", "gp_start",  "gp_stickl", "gp_stickr", "gp_padu",      "gp_padd",      "gp_padl",       "gp_padr"};
    constexpr int kFirst = Controllers::kFirstButton;
    static_assert(std::size(kNames) == Controllers::kLastButton - kFirst + 1);
    const Controllers& all = input.controllers;
    for (int slot = 0; slot < Controllers::kSlots; slot++) {
        const std::string of = " of controller " + std::to_string(slot);
        bool any = false;
        for (int button = kFirst; button <= Controllers::kLastExtra; button++) {
            if (!all.pressed(slot, button)) continue;
            any = true;
            report.hear(ControllerReport::kPress, "the game: " + (button <= Controllers::kLastButton ? kNames[button - kFirst] : std::to_string(button)) + of);
        }
        if (!any && all.begun(slot)) report.hear(ControllerReport::kPress, "the game: a stick, or a button that has no name there," + of);
    }
    if (input.keyboard.pressed(Keyboard::kAnyKey)) report.hear(ControllerReport::kPress, "the game: a key");
}

std::string question_for_report(const ControllerTour& tour, const Input& input) {
    const int slot = input.controller_in_hand();
    std::string text = std::string("--- ") + tour.question();
    if (slot >= 0) text += "   (" + input.controllers.about(slot) + ", shown as " + name_of(input.controllers.kind(slot)) + ")";
    return text;
}

}  // namespace

int App::ask_about_controllers() {
    constexpr double kEach = 1;  // seconds, after which the file is written again
    std::string error;
    ControllerReport report;
    ControllerTour tour(options_.controllers);
    FirstPage page;
    const auto write = [&] {
        const std::string text = report.text();
        return write_quickly(options_.controllers, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error);
    };
    begin_program();
    pack_.open(options_);
    if (pack_.bytes().size == 0) error = pack_.missing();
    report.say(std::string("Dungeons of Infinity and Beyond ") + version());
    if (!error.empty() || !write() || !window_.open(window_settings(), error) || !screen_.start(window_, error) || !page.start(pack_.bytes(), error)) {
        log_line("beyond: %s", error.c_str());
        exit_code_ = kCannotStart;
    } else {
        if (options_.scripted) input_.controllers.add_script(options_.input, options_.controller, options_.is_small_controller);
        input_.start(!options_.scripted);
        if (input_.controllers.reads_ourselves()) input_.controllers.read_ourselves(report.listen_to(raw_devices()));
        report.listen();
        report.say(question_for_report(tour, input_));
        page.show(tour.page());
    }
    double written = 0;
    for (; exit_code_ == kDone && !window_.closing() && !input_.keyboard.pressed('E') && steps_ != options_.steps; steps_++) {
        const double now = options_.counted() ? seconds() : Clock::now();
        take_events(window_, input_);
        input_.begin_step(steps_);
        report.update();
        note_game(input_, report);
        if (tour.update(now, report.take_press(), input_.keyboard.pressed('N'))) {
            report.say(question_for_report(tour, input_));
            page.show(tour.page());
        }
        if (tour.shakes()) input_.controllers.rumble(input_.controller_in_hand(), 0.7, 0.7, 0.2);
        if (now >= written + kEach) written = now, write();
        const TouchScreen& screen = window_.touch_screen();
        const Size size = {window_.whole_width(), window_.whole_height()};
        screen_.begin();
        page.draw(size, {screen.left, screen.top, size.width - screen.left - screen.right, size.height - screen.top - screen.bottom}, seconds());
        save_picture(steps_);
        screen_.show(false);
        if (!options_.counted()) Clock::sleep(window_.visible() ? 0.004 : 0.05);  // not every display makes the program wait
        else if (!options_.scripted) Clock::sleep(1.0 / 60);                       // a controller needs the time
    }
    input_.controllers.read_ourselves(nullptr);  // before the report, to which it still says something
    if (exit_code_ == kDone && !write()) exit_code_ = kCannotStart, log_line("beyond: %s", error.c_str());
    page.stop();
    stop();
    return exit_code_;
}

}  // namespace beyond
