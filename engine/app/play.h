// The game itself: reads it, makes the Engine with everything in it, starts it, lets it take a step and has it draw.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "app/pack.h"
#include "app/model_workshop.h"
#include "app/soundtrack.h"
#include "app/timings.h"
#include "draw/drawing.h"
#include "library/languages.h"
#include "library/options.h"
#include "library/program.h"
#include "library/time_spent.h"
#include "library/whole_state.h"
#include "sound/mixer.h"
#include "system/clock.h"
#include "system/files.h"
#include "system/input.h"
#include "system/sound_device.h"
#include "system/window.h"
#include "view/first_uses.h"
#include "view/shown_part.h"

namespace beyond {

class WarmDriver;

class Split;
struct Engine;
struct NativeCode;
class HeadStart;

class Play {
public:
    // What the program hands over. All of it stays until stop() is through.
    struct Program {
        const Options& options;
        Files& files;
        Window& window;
        Input& input;
        Clock& clock;
        Languages& languages;
        SoundDevice& sound;
        Timings& timings;
        TimeSpent& spent;
        const Pack& pack;
        const NativeCode* scripts;  // the game's scripts as C++ code, nullptr to interpret those in the game file
        std::function<void()> meanwhile;  // called as often as possible while start() runs, so that something can go on
        bool can_replace = false;  // the first room can ask before the first step
    };

    Play();
    ~Play();

    // Reads the game file, runs its start codes and opens the first room. False with a reason if the game cannot begin. The window
    // with its OpenGL context is there, the framebuffer that stands for it is bound, and the clock has begun. `chip` is the name of what draws.
    bool start(const Program& program, const std::string& chip, std::string& error);
    // The end of the game, also when it could not begin.
    void stop();
    bool finish_helper();  // at shutdown, after the last saves
    // For Program::meanwhile, which may use OpenGL only between these two.
    void suspend();
    void resume();

    // There is a new OpenGL context in place of one that was lost. False with a reason if something cannot be made again.
    bool renew(std::string& error);
    // Right after that, if the player has switched HDR on: whether colours can be brighter than white from now on, and on what it is drawn.
    void change_light(uint32_t framebuffer, bool is_bright);
    // After that, before the next step: goes on with the shaders of the last pictures, or with those for the other light and the first picture in it. False
    // if nothing is missing any more.
    bool prepare_again();
    double made() const;  // so much of that light is there, from 0 to 1. 0 if nobody waits for it
    // Somebody else covers the program, and it may never come back: reads what the scripts have painted in the context and will not paint once more, and
    // writes what has been found out about the computer.
    void leave();

    // Whether an earlier start has found out what this computer has time for, or nobody asks.
    bool knows_computer() const { return knows_computer_; }
    // Takes over what somebody has got ready for it while the original came. After start(), before the first prepare().
    void take(HeadStart& head);
    // Before the first step, again and again until it gives false: goes on with what the game needs there and what takes long, its shaders and
    // its large files.
    bool prepare();
    // Whether the game has to stand still: the player has chosen a quality that has not been drawn here yet, and nobody can act while shaders are
    // translated. It goes on being drawn, with a sign over it, and draw() translates them.
    bool holds() const;
    // Whether shaders are still on their way, here or beside the picture
    bool makes_shaders() const;
    // One step of the game: its events and scripts in GameMaker's order, but not the drawing. `number` counts from 0. The input
    // and the game's time were taken right before. Options::changes and the voices' time come at the end of it.
    bool meeting() const;  // already while the code is open
    bool behind() const;
    bool catching_up() const;
    bool online() const { return online_; }
    bool tells_silence() const { return tell_silence_; }
    void tell_silence(uint32_t canvas);
    bool before_input(int64_t number);  // false while the buttons from a friend are still on their way
    void flush_online();  // sends freshly finished buttons right after steps, before rendering and vsync
    void keep_line();  // instead of it, while the game stands still for anything else: a friend has to hear that somebody is there
    void step(int64_t number);
    // The picture that belongs to the last step, into the framebuffer that is bound, into the part window.game() of the window.
    // It runs the scripts of the drawing events. Afterwards others may use OpenGL until the next step. False if there is no such
    // picture, because the room changed in the middle of the step. Then the picture before stays.
    // For a display that is faster than the game it can lie between the last two steps, and others of the same step follow.
    bool draw(const ShownPart& part = {});
    // What the next pictures are for, if not all of them are drawn (app/seen_pictures.h). With this exit code the game ends if a picture needs one that nobody
    // can draw any more. Then all of them have to be drawn from the start.
    static constexpr int kNeedsEveryPicture = 4;
    void show_to(const std::optional<Graphics::Seen>& who) { seen_ = who; }
    void draw_last();  // somebody looks at the picture before after all, because it stays
    // One of those, which shows so much of the way. The scripts have drawn already. False if there is none, as where the HD-2D view is off. Then the
    // picture before stays.
    bool draw_again(double much);
    // Whether the HD-2D view shows rooms, whether something can glide there now, and how many seconds a picture of them should take, 0 if nobody knows.
    bool has_rooms() const;
    bool shows_title() const;
    bool fills_window() const;
    bool glides() const;
    bool draw_less();  // where there is no time for all pictures (HdView)
    double picture_takes() const;
    void work_ahead(double seconds);  // for the rooms that the player does not see yet
    size_t between_memory() const;  // bytes that are kept of the last steps
    // What is bound there from now on, and whether colours on it can be brighter than white (app/screen.h).
    void set_canvas(uint32_t framebuffer, bool is_bright);
    // Whether the HD-2D view shows this moment for longer than the game does (view/linger.h). Then the next picture comes without a step, so many
    // sixtieths of a second after the last one. The game stands still, and only what moves by itself in the view and what is heard goes on.
    bool lingers() const;
    void linger(int steps, double seconds, bool sample);
    void stop_lingering();
    // The same once more, but only what everything in it is (view/kinds.h), for --kinds.
    void draw_kinds();
    // For --texts: from now on it remembers every line of text that is drawn, until it says them.
    void note_texts() { drawing_.seen_lines = &seen_lines_; }
    void tell_texts(int64_t step);

    // For the scripts, as long as the game runs.
    AboutProgram& about();
    std::string looks() const;  // the quality of the view, in the words of the options
    Graphics& graphics() { return drawing_.graphics; }
    const Graphics& graphics() const { return drawing_.graphics; }  // for what they have painted
    int visible_room() const;  // -1 outside the dungeon or between rooms
    // The names of the shaders that a picture had to wait for (Graphics::late_shaders).
    const std::vector<std::string_view>& late_shaders() const { return drawing_.graphics.late_shaders(); }
    // Writes into the log what library/device_report.h knows, under a line that says when.
    void log_report(const char* when) const;
    std::string memory() const;  // how much the game has taken, in words

    // Somebody has closed the window. Whether the game stays and asks first (NovaClose.gml).
    bool asks_before_end();
    // After Files::settle(): what may reach the disk later, on its own way (system/quiet_files.h).
    void settle();
    // Whether the game ended itself, and the program's exit code for that: 3 after a script error with --strict, otherwise 0.
    bool ended() const;
    int exit_code() const { return exit_code_; }

private:
    static bool add_pack(const Program& program, Game& game, std::string& error);
    void recall_shaders();
    struct BackgroundPrograms;
    void begin_programs(bool title);
    bool work_on_shaders();
    bool at_stairs() const;
    void draw_for_rooms(bool before_title = false);
    void rooms_before_title();
    void keep_shaders();
    void draw_rooms();
    void draw_sign(const char* name);  // The game stands still, and this script says over its picture why.
    bool draw_aside();
    void change_variables(int64_t step);
    void tidy_memory();
    void start_online(uint32_t rules);
    void bookmark();
    bool take_game(const std::vector<uint8_t>& game, bool away, std::string& error);
    void after_input();
    bool invited_ = false, online_ = false, silent_ = false, stands_ = false, tell_silence_ = false;
    double shared_at_ = 0;  // when the last step with a friend began
    int floor_ = -1, rooms_[4] = {-1, -1, -1, -1};
    std::string last_sum_;
    std::vector<uint8_t> own_game_;  // where the guest was before joining
    void note_works(TimeSpent::Part part);

    const Program* program_ = nullptr;
    Mixer mixer_;
    Soundtrack track_;  // for a film
    Drawing drawing_;
    std::vector<Drawing::SeenLine> seen_lines_;
    std::unique_ptr<Engine> engine_;
    WholeState::Packs own_packs_;  // belong to the memory of this engine
    ModelWorkshop workshop_;
    std::unique_ptr<Split> split_;  // the picture of several heroes
    bool begun_ = false;  // the scripts run
    bool whole_ = false;  // the last step, so that it has a picture
    ShownPart part_;                // what the last picture showed of its step
    std::optional<Graphics::Seen> seen_;
    bool waits_ = false;  // that picture has been drawn, and this is another one
    bool changes_light_ = false;  // Everything for HDR is being made,
    int aside_ = 0;               // and this is where its first picture goes, which nobody sees,
    size_t of_aside_ = 0;         // with so many drawings.
    uint32_t canvas_ = 0;  // stands for the window
    int room_ = -1;       // that was open at the last step
    size_t unsettled_ = 0;  // so many things nobody had looked at then
    int pictures_ = 0;
    double busy_ = 0;       // seconds of the steps since the last one
    Graphics::Keeping keeping_ = Graphics::Keeping::kNowhere;  // who keeps translated shaders for the next start,
    double waited_ = 0;                                        // and how long somebody had waited for them when all were there
    std::unique_ptr<BackgroundPrograms> programs_;
    std::unique_ptr<WarmDriver> warm_;
    int title_quality_ = -1;
    bool shared_title_ = false;
    double rooms_since_ = -1;
    FirstUses room_drawings_{drawing_.graphics};
    double stairs_since_ = -1;  // when the second black picture began
    int drawn_rooms_ = -1;  // quality and light of the last complete indoor set
    int drawn_around_ = -1;  // quality and light of the last complete Behind Link set
    bool has_head_start_ = false;                              // Some were made while the original came.
    bool knows_computer_ = false;
    uint32_t drawn_on_ = 0;  // the framebuffer of the last picture
    int exit_code_ = 0;
};

}  // namespace beyond
