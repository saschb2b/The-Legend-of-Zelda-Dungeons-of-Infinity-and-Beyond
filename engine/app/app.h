// The program around the game: start, one turn of the loop, and the end.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "app/app_list.h"
#include "app/display_trial.h"
#include "app/extra_pictures.h"
#include "app/film.h"
#include "app/hdr_trial.h"
#include "app/head_start.h"
#include "app/home.h"
#include "app/opening.h"
#include "app/options.h"
#include "app/pack.h"
#include "app/play.h"
#include "app/prelude.h"
#include "app/pretended_display.h"
#include "app/screen.h"
#include "app/standstill.h"
#include "app/statistics.h"
#include "app/seen_pictures.h"
#include "app/timings.h"
#include "app/touch_picture.h"
#include "app/updates.h"
#include "app/waiting_light.h"
#include "library/languages.h"
#include "library/time_spent.h"
#include "system/clock.h"
#include "system/files.h"
#include "system/input.h"
#include "system/sound_device.h"
#include "system/window.h"

namespace beyond {

class App {
public:
    enum ExitCode { kGoesOn = -1, kDone = 0, kCannotStart = 1, kScriptError = 3, kNeedsEveryPicture = Play::kNeedsEveryPicture, kLacksFolder = 5 };

    // `scripts` are the game's scripts as C++ code. Without them those in the game file are interpreted.
    explicit App(const NativeCode* scripts = nullptr) : program_{options_, files_, window_, input_, clock_, languages_, sound_, timings_, spent_, pack_, scripts, [this] { go_on(); }} {}

    // Reads the command line and starts everything. Gives kGoesOn if frame() is to be called now, otherwise the exit code.
    int start(int count, char** arguments);
    // One turn: takes the steps that are due and shows their picture. False if the program has to end. Never waits in the browser.
    bool frame();
    // Gives the exit code.
    int stop();

private:
    int ask_about_controllers();  // app/controller_tour.cpp. Gives the exit code
    void choose_language();
    WindowSettings window_settings();
    void open_page();
    void start_head();
#ifdef __APPLE__
    void try_driver();
#endif
    void bring_original(double seconds);
    void work_ahead_of_game(HeadStart::Beside beside);
    void start_updates(bool by_player);
    void start_statistics();
    bool show_page(int steps);
    bool wait_for_page();
    bool begin();
    void go_on();
    // app/new_context.cpp
    bool waits_for_context();
    bool renew();
    void show_light();
    void note_silence();
    int steps_due();
    void prepare(int steps);
    void step();
    void settle();
    bool linger(int steps);
    void begin_picture();
    void show();
    void show_screen();
    void interrupt();
    void note_picture(double ahead = 0);
    // For the first page and everything else that has to go on when the game begins.
    double seconds() const { return static_cast<double>(steps_) / 60; }
    // For what counts how long something took. A test does not live by the clock.
    double now() const { return options_.counted() ? seconds() : Clock::now(); }
    // app/between_steps.cpp
    bool wants_between();
    void set_pace_between();
    void limit_pictures(int limit);
    ShownPart shown_part() const;
    bool show_between();
    bool show_again();
    void measure_between(double since, std::vector<double>& times);
    void tell_between();
    // app/app_window.cpp
    bool asks_before_end();
    void change_window();
    void pretend_minimized();
    void draw_touch(bool is_new = true);
    bool is_shot(int64_t step) const;
    void save_picture(int64_t step, bool is_last = true);
    void pretend_hdr();
    void judge_hdr();
    bool is_hdr_away() const { return steps_ >= hdr_away_from_ && steps_ < hdr_away_until_; }
    // app/app_log.cpp
    void tell_graphics();
    void tell_start();
    void tell_standstill();
    void tell_passage();
    void keep_pace();

    Options options_;
    Home home_;
    Prelude prelude_;
    Pack pack_;
    Files files_;
    Window window_;
    Input input_;
    Clock clock_;
    Languages languages_;
    SoundDevice sound_;
    Screen screen_;
    Opening opening_;  // only without FOLDER
    HeadStart head_start_;  // while that waits for the original
    TouchPicture touch_picture_;
    Film film_{options_};
    SeenPictures seen_pictures_{options_};
    Timings timings_;
    TimeSpent spent_;  // since the last picture
    Updates updates_;
    Statistics statistics_;
    AppList app_list_;
    Play play_;
    Play::Program program_;

    bool waits_for_page_ = false;  // in the browser, until the original game is there
    bool begun_ = false;    // the game runs
    bool prepares_ = false;  // but its first step has to wait
    bool told_ = false;     // the page in the browser knows that it does
    bool told_pace_ = false;  // the log knows how fast the game was in its first minute
    bool told_standstill_ = false;
    Standstill standstill_, passage_{0}, inside_{0};
    int entrance_ = -1;
    bool told_passage_ = false;
    PretendedDisplay display_;
    double shows_ = 0;        // this moment in steps
    ExtraPictures extra_;
    bool title_ = false;  // the title costs a different amount than the rooms
    bool on_battery_ = false;  // as far as anybody knows,
    double next_look_ = 0;    // and when that is asked again
    double step_takes_ = 0;   // seconds, as a rule
    OwnWork own_work_;
    struct {
        int64_t pictures = 0;
        double seconds = 0;                    // of the processor, for all of them
        std::vector<double> chip, first_chip;  // with --time: until the graphics chip was through with one, and with the first one of a step
        int missed = 0, changes = 0;
    } between_;               // for the log
    // The OpenGL context in which everything was made (Window::context), whether all of it could be made, and when it came in place of a lost one,
    // until there is a picture again.
    int context_ = 1;
    bool is_whole_ = true;
    double renewed_ = 0;
    bool is_for_hdr_ = false;     // The player has switched that on, and it needs one of another kind.
    HdrTrial hdr_trial_;
    DisplayTrial display_trial_;
    bool was_asked_ = false;      // Somebody has closed the window. The way out through the menu is another one.
    WaitingLight light_;          // Until that is ready it waits in the dark,
    double lit_ = 0;              // since its last picture,
    double asked_ = 0;            // and that is when it last asked the window what the player does,
    double longest_silence_ = 0;  // which has waited for so many seconds at most.
    // When the program began, and when it had come so far for the first time: Clock::now(), 0 before.
    double start_ = 0, page_shown_ = 0, game_there_ = 0, game_read_ = 0;
    double went_on_ = 0;    // when the last picture of the first page was drawn while the game is being opened
    double page_took_ = 0;  // seconds for that
    int page_pictures_ = 0;  // so many of them were shown until the original was there
    double brought_ = 0;    // when the last portion of the original had come, or when somebody else had looked for it
    bool is_unpacking_ = false;  // It comes so fast that it needs all of the time it gets.
    int64_t steps_ = 0;     // taken so far, also by the first page
    int minimize_at_ = -1, minimize_seconds_ = 0;  // for tests
    int hdr_away_from_ = 0, hdr_away_until_ = 0;   // steps
    double restore_at_ = 0;
    double next_hidden_step_ = 0;  // without the display to set the pace
    int64_t first_ = 0;     // step of the game
    double last_game_picture_ = 0;  // start of the picture that asked to linger
    bool waits_ = false;    // the game takes none in this turn, but there is a picture
    int exit_code_ = kDone;
    char** arguments_ = nullptr;  // as they came, to start again with them
};

}  // namespace beyond
