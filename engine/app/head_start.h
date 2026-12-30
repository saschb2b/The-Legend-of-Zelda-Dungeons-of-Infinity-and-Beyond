// The first start waits for the original game, ten seconds or ten minutes. This uses that time while our page stands there: it measures the graphics chip with
// a small picture of our own (view/chip_test.h), and has the driver translate all shaders for the best quality that there should be time for. So the title
// can begin soon after the original has come, and in that quality.
//
// If the original comes too fast for that, or is there from the beginning, a computer that nobody knows is measured just before the game's first step. That
// takes about a second. Without it a driver that needs long for its shaders would make those of the smallest quality first, on the fastest chip as well.
//
// For the shaders there are two ways, and the driver says which one. Where it translates on the side while the program goes on (KHR_parallel_shader_compile)
// it does so in the window's own context, between two pictures of the page, and the game takes the programs over as they are. Anywhere else each of them would
// hold up the page. There a thread does it in an OpenGL context of its own (system/side_context.h), and only the bytes of the programs come over, which the
// game takes like those that it has kept from its last start.
//
// Some drivers only end their work on a shader when it draws for the first time, which can take seconds for all of them. In the window's own context they
// do that here as well, without anything to see (view/first_uses.h). What a driver has done for the thread's context it does again for the window's, so
// there it is no use.
//
// It is over before the game takes its first step. Whatever fails here has only taken time that nobody needed: what is missing the game does by itself, as in
// every other start. Nothing is tried twice: if the window loses its OpenGL context here, or the program ends in the middle of it, that may have been the
// reason. So the rest of this start goes without, or the next one.
//
//   head.start(request);
//   head.work(window, …);     in every turn of the program's loop while the page stands, and between two parts of reading the game
//   if (head.end()) …         before the game's first step, until it says yes. Then head.give(…)
//   head.stop();
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "app/page_pace.h"
#include "core/bytes.h"
#include "draw/graphics.h"
#include "view/chip_test.h"
#include "view/fitting.h"
#include "view/quality_choice.h"
#include "view/shader_set.h"

namespace beyond {

class EarlyShaders;
class DriverTrial;

class HeadStart {
public:
    struct Request {
        Bytes pack;            // our additions, with the shaders of our pages. They stay
        std::string version;   // of this program. Another one does not take its programs
        std::string mark;      // a file that is there while this works. Empty for none
        std::string route;     // Options::head_start
        bool has_chip = true;  // or the processor draws
        bool bright = false;   // whether the game will draw for HDR (Graphics::expect_bright)
        bool waits = true;     // for the original. Otherwise only end() has something to do
    };
    HeadStart();
    ~HeadStart();
    HeadStart(const HeadStart&) = delete;
    HeadStart& operator=(const HeadStart&) = delete;

#ifdef __APPLE__
    bool try_one(Bytes pack, DriverTrial& driver);
    void end_trial(Graphics* keep = nullptr);
#endif
    void start(const Request& request);
    // Who needs the program's time as well: nobody while the original is on its way, whoever puts it into its place as fast as it comes, or whoever reads the
    // game. Then the page only stands there for another moment, and there is no time to measure anything.
    enum Beside { kNobody, kOriginal, kGame };
    // A part of it, where others may use OpenGL. The last picture of the page took so many seconds.
    void work(const Size& window, Beside beside, double page);
    // The program leaves the display. If it ends there, that was the player.
    void rest();
    // The window has another OpenGL context, and all that was in the old one is gone.
    void lose();

    // The game is there. Begins no more shaders, and gives true as soon as nothing goes on here either, at the latest after a few seconds. `is_known`: whether
    // an earlier start has found out what this computer has time for.
    bool end(const Size& window, bool is_known);
    bool is_over() const { return state_ == kOff; }
    // After that: hands over what is there. The shaders and the choice are those of the game, before its first step. Gives a line for the log.
    std::string give(Graphics& graphics, ShaderSet& shaders, QualityChoice& choice);
    // Needs the window's context, like end() and give().
    void stop();

private:
    enum State { kOff, kWaits, kMeasures, kHere, kAside, kEnds };
    struct Work;
    struct Found {
        ShaderSet::Translated translated;
        std::vector<uint8_t> programs;    // of the other context,
        bool gives_none = false;          // and whether its driver does not hand them over
    };
    // What is done in the window's context, one after the other
    struct Part {
        enum Does { kMakes, kDrawsTitle, kDrawsRooms, kMakesAround, kDrawsAround } does;  // all shaders of this quality, or it lets them draw for the first time
        Quality quality;
    };
    static int run(void* argument);
    bool begin_test();
    bool measure(const Size& window, double portion);
    void begin_shaders();
    void begin_here();
    void begin_aside();
    void translate(Beside beside);
    bool is_wanted(const Part& part, Beside beside) const;
    bool work_on(const Part& part);
    void watch(double longest);
    bool is_busy() const;
    void mark(bool is_there);
    void end_test();

    State state_ = kOff;
    Request request_;
    bool is_marked_ = false, is_lost_ = false;
    double begins_ = 0, ends_ = 0;        // when, and when it has to be over
    double left_ = 0;                     // when a portion of the test in the dark was through
    Graphics graphics_;                   // for the test
    ChipTest test_;
    bool is_measured_ = false;
    Quality best_ = Quality::kSmallest;   // that there should be time for, after that
    std::vector<Quality> qualities_;      // whose shaders are made, one after the other
#ifdef __APPLE__
    std::unique_ptr<EarlyShaders> trial_;
#endif
    std::unique_ptr<EarlyShaders> here_;
    std::vector<Part> parts_;             // of its work,
    size_t done_ = 0;                     // and so many of them are done
    PagePace pace_;                       // of the page, before this begins and beside it
    double goes_on_ = 0;                  // Until then it rests, if somebody else needs the time.
    std::shared_ptr<Work> work_;          // while the thread is there, which also has it
    Found found_;
};

}  // namespace beyond
