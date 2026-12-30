#include "app/head_start.h"

#include <SDL.h>
#ifdef __APPLE__
#include <time.h>
#endif

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <utility>

#include "app/early_shaders.h"
#include "core/log.h"
#include "system/clock.h"
#include "system/real_files.h"
#include "system/side_context.h"
#include "system/window.h"
#include "view/driver_trial.h"
#include "view/hd_view.h"

namespace beyond {

namespace {

constexpr double kPortion = 0.025;  // seconds of a picture's time. Little moves on the page, so 30 in one are enough for it, as for Play::prepare
constexpr double kInTheDark = 0.05, kMostInTheDark = 0.25;  // The same when the game is there and somebody waits for it: at least and at most
constexpr double kPatience = 5;      // seconds that the game waits for the last shaders, when it is there
constexpr double kOfThread = 4;      // so many of them the thread waits, so that the game gets the others in time
constexpr double kAsksAfter = 0.01;  // seconds. After a thousand questions nobody asks a driver whether it is through, but waits for it (Shader::prepare).

enum class Route { kNone, kOnlyTheTest, kHere, kAside, kAsTheDriverSays, kHereOrNot };

#if defined(__ANDROID__)
constexpr Route kOfThisSystem = Route::kAsTheDriverSays;
#elif defined(_WIN32)
// In any case. A driver there may hold up the page for each of them, but in the dark after it that takes just as long: on a PC with one of the fastest chips the
// title was there after 25 seconds in place of 33.
constexpr Route kOfThisSystem = Route::kHere;
#elif defined(__EMSCRIPTEN__) || defined(__linux__)
constexpr Route kOfThisSystem = Route::kHereOrNot;  // The browser has no threads, and nobody has seen a second context at work on the others.
#else
constexpr Route kOfThisSystem = Route::kOnlyTheTest;
#endif

Route route_of(const std::string& wish) {
    return wish == "here" ? Route::kHere : wish == "aside" ? Route::kAside : wish == "none" ? Route::kNone : kOfThisSystem;
}

}  // namespace

// What both threads know. What the game wants to know is written before `is_found`, and nobody else looks at it after that. With `is_done` the other thread
// has left its context.
struct HeadStart::Work {
    Request request;
    std::vector<Quality> qualities;
    SideContext context;
    std::atomic<bool> stops{false}, is_found{false}, is_done{false};
    Found found;
};

HeadStart::HeadStart() = default;
HeadStart::~HeadStart() = default;

#ifdef __APPLE__
bool HeadStart::try_one(Bytes pack, DriverTrial& driver) {
    if (!trial_) {
        trial_ = std::make_unique<EarlyShaders>();
        if (!trial_->start(pack, false)) {
            trial_.reset();
            driver.took(0, 0, false);
            return false;
        }
    } else trial_->graphics().resume();
    // Apple's slow translator runs on this thread. Waiting for the disk or a separate compiler must never mark a quick driver as slow.
    timespec before{}, after{};
    const double began = Clock::now();
    const bool started = clock_gettime(CLOCK_THREAD_CPUTIME_ID, &before) == 0;
    const bool drew = trial_->try_one(driver.count());
    const bool timed = started && clock_gettime(CLOCK_THREAD_CPUTIME_ID, &after) == 0;
    const double work = timed ? static_cast<double>(after.tv_sec - before.tv_sec) + 1e-9 * static_cast<double>(after.tv_nsec - before.tv_nsec) : 0;
    driver.took(work, Clock::now() - began, drew);
    trial_->graphics().suspend();
    return drew;
}

void HeadStart::end_trial(Graphics* keep) {
    if (!trial_) return;
    if (keep) keep->take_over(trial_->graphics());
    trial_->stop();
    trial_.reset();
}
#endif

void HeadStart::start(const Request& request) {
    if (route_of(request.route) == Route::kNone) return;
    if (std::vector<uint8_t> before; read_file(request.mark, before)) {
        remove_file(request.mark);
        log_line("The start before has ended while it measured the graphics chip or made shaders early. This one goes without");
        return;
    }
    // First the page comes, and the window finds its size.
    constexpr double kSettles = 0.5;
    request_ = request;
    begins_ = Clock::now() + kSettles;
    state_ = kWaits;
}

void HeadStart::mark(bool is_there) {
    if (is_there == is_marked_ || request_.mark.empty()) return;
    is_marked_ = is_there;
    std::string unknown;
    if (is_there) write_quickly(request_.mark, {reinterpret_cast<const uint8_t*>("1"), 1}, unknown);
    else remove_file(request_.mark);
}

// Whether somebody has shaders in work now, or the chip a picture
bool HeadStart::is_busy() const {
    if (state_ == kAside) return !work_->is_done;
    return state_ == kHere ? done_ < parts_.size() : state_ != kOff && state_ != kEnds;
}

void HeadStart::rest() {
    mark(false);
    if (here_) here_->pause();
}

void HeadStart::work(const Size& window, Beside beside, double page) {
    if (!request_.waits) return;
    const bool is_read = beside == kGame;
    const double begins = Clock::now();
    if (state_ == kWaits && page > 0) pace_.see_usual(page);
    if (state_ == kOff || (state_ == kWaits && (beside != kNobody || begins < begins_ || !pace_.is_known()))) return;
    mark(is_busy());
    if (beside == kOriginal && state_ != kAside) {
        if (here_ && !here_->waits()) here_->pause();
        return;  // If it comes that fast, it is soon there, and must not come later because of this.
    }
    if (state_ == kWaits && !begin_test()) begin_shaders();
    if (state_ == kMeasures && !is_read) {
        if (!measure(window, kPortion)) begin_shaders();
    } else if (state_ == kHere && (beside == kNobody || begins >= goes_on_)) {
        const bool makes = done_ < parts_.size() && parts_[done_].does == Part::kMakes;
        translate(beside);
        // Somebody waits for the game, and the shaders have time until later. So that gets three quarters of it.
        const double portion = Clock::now() - begins;
        goes_on_ = begins + 4 * portion;
        // What a shader's first drawing takes it takes later as well, in front of somebody who plays. So that goes on in any case.
        if (!is_read && makes) watch(std::max(portion, page));
    } else if (state_ == kAside && !is_read && !work_->stops) {
        watch(page);
    }
}

// Leaves the context to others.
void HeadStart::end_test() {
    test_.stop();
    graphics_.suspend();
    graphics_.stop();
}

// False if there is nothing to measure. The processor takes nothing better than the light quality by itself, and begins with the smallest one. Only who tries
// this measures it all the same.
bool HeadStart::begin_test() {
    std::string unknown;
    state_ = kMeasures;
    const bool has_graphics = graphics_.start(Window::find_function, unknown);
    const bool begins = has_graphics && (request_.has_chip || !request_.route.empty()) && test_.start(graphics_);
    graphics_.suspend();
    return begins;
}

// So many seconds of the test. False when it has said what there should be time for.
bool HeadStart::measure(const Size& window, double portion) {
    graphics_.resume();
    test_.work(portion, window);
    graphics_.suspend();
    if (!test_.is_known()) return true;
    is_measured_ = true;
    best_ = test_.best_for(window);
    log_line("The graphics chip: %.2f ms for a million pixels of the test. There should be time for %s", test_.each() * 1000, HdView::name_of(best_));
    return false;
}

// Those of that quality, and then those of the one that the title goes back to if there is no time for it. That is measured when it is there.
void HeadStart::begin_shaders() {
    qualities_ = {best_, best_ == Quality::kSmallest ? Quality::kLight : static_cast<Quality>(static_cast<int>(best_) - 1)};
    Route route = route_of(request_.route);
    if (route >= Route::kAsTheDriverSays) {
        route = graphics_.translates_on_the_side() ? Route::kHere : route == Route::kAsTheDriverSays ? Route::kAside : Route::kOnlyTheTest;
    }
    end_test();
    state_ = kEnds;
    if (route == Route::kHere) begin_here();
    if (route == Route::kAside) begin_aside();
}

void HeadStart::begin_here() {
    here_ = std::make_unique<EarlyShaders>();
    if (!here_->start(request_.pack, request_.bright)) return here_.reset();
    state_ = kHere;
    parts_ = {{Part::kMakes, qualities_[0]}, {Part::kDrawsTitle, qualities_[0]}, {Part::kDrawsRooms, qualities_[0]},
              {Part::kMakesAround, qualities_[0]}, {Part::kDrawsAround, qualities_[0]}, {Part::kMakes, qualities_[1]}};
    // The list of the ways to draw is one for a display without HDR.
    if (request_.bright) parts_ = {{Part::kMakes, qualities_[0]}, {Part::kMakesAround, qualities_[0]}, {Part::kMakes, qualities_[1]}};
}

void HeadStart::begin_aside() {
    constexpr size_t kStack = 4 * 1024 * 1024;  // Compilers go deep, and what a thread gets by itself is little on some systems.
    work_ = std::make_shared<Work>();
    work_->request = request_;
    work_->qualities = qualities_;
    auto* const shared = new std::shared_ptr<Work>(work_);
    SDL_Thread* const thread = work_->context.open() ? SDL_CreateThreadWithStackSize(run, "shaders", kStack, shared) : nullptr;
    if (thread) {
        SDL_DetachThread(thread);
        state_ = kAside;
    } else {
        delete shared;
        work_.reset();
    }
}

// A portion in the window's context
void HeadStart::translate(Beside beside) {
    here_->graphics().resume();
    while (done_ < parts_.size() && is_wanted(parts_[done_], beside) && !work_on(parts_[done_])) done_++;
    if (beside != kNobody && !here_->waits()) here_->pause();
    here_->graphics().suspend();
}

// While the game is read somebody waits already, so there is only time for what the title needs in any case.
bool HeadStart::is_wanted(const Part& part, Beside beside) const {
    return beside != kGame || (part.quality == qualities_[0] && (part.does == Part::kMakes || part.does == Part::kDrawsTitle));
}

// False if that part is done.
bool HeadStart::work_on(const Part& part) {
    // Give the title its first picture before the large shaders for rooms. With HDR there are no first drawings here,
    // so work goes through the whole list (which also begins with the title) at once.
    if (part.does == Part::kMakes) return here_->work(part.quality, !request_.bright && part.quality == qualities_[0]);
    if (part.does == Part::kMakesAround) return here_->work_around(part.quality);
    if (part.does == Part::kDrawsAround) return here_->use_around(part.quality, kPortion);
    if (part.does == Part::kDrawsRooms && here_->work(part.quality)) return true;
    return here_->use(part.quality, part.does == Part::kDrawsTitle ? FirstUses::kTitle : FirstUses::kRooms, kPortion);
}

// A driver that says that it works on the side, and holds up the page all the same, gets the thread. It may do so in the portion here, or in the picture of
// the page after it. There are also drivers in which one context waits for the other. Then those that are there have to be enough. Where the page may be held
// up only those go on that are needed in any case, which are all but those of the other quality.
void HeadStart::watch(double longest) {
    if (!pace_.is_held_up(longest) || !request_.route.empty()) return;
    if (kOfThisSystem == Route::kHere) {
        while (parts_.size() > done_ + 1 && (parts_.back().quality != qualities_[0] || parts_.back().does == Part::kMakesAround || parts_.back().does == Part::kDrawsAround)) {
            parts_.pop_back();
        }
        return;
    }
    const bool is_other_way_left = state_ == kHere && kOfThisSystem == Route::kAsTheDriverSays;
    log_line("Shaders hold up the page, so %s", is_other_way_left ? "a thread makes them" : "no more of them are made early");
    if (!is_other_way_left) {
        if (state_ == kAside) work_->stops = true;
        done_ = parts_.size();
        return;
    }
    here_->graphics().resume();
    here_->stop();
    here_.reset();
    state_ = kEnds;
    begin_aside();
}

// Waits for what the driver still has in work, because that is what the game wants next. But it must not lose all the others for a few that take too long.
static void finish(EarlyShaders& early, const std::atomic<bool>& stops) {
    for (double end = 0; early.finish() && (end == 0 || Clock::now() < end); Clock::sleep(kAsksAfter)) {
        if (stops && end == 0) end = Clock::now() + kOfThread;
    }
}

int HeadStart::run(void* argument) {
    const std::unique_ptr<std::shared_ptr<Work>> shared(static_cast<std::shared_ptr<Work>*>(argument));
    Work& work = **shared;
    if (work.context.enter()) {
        EarlyShaders early;
        if (early.start(work.request.pack, work.request.bright) && early.keep(work.request.version)) {
            for (const Quality quality : work.qualities) {
                while (!work.stops && !early.gives_none() && early.work(quality)) {
                    if (early.waits()) Clock::sleep(kAsksAfter);
                }
            }
            finish(early, work.stops);
            work.found.gives_none = early.gives_none();
            if (early.graphics().count_kept() > 0) {
                work.found.translated = early.shaders().translated();
                work.found.programs = *early.graphics().programs_to_keep();
            }
            work.is_found = true;
        }
        early.stop();
        work.context.leave();
    }
    work.is_done = true;
    return 0;
}

void HeadStart::lose() {
#ifdef __APPLE__
    trial_.reset();
#endif
    if (state_ == kOff) return;
    graphics_ = {};
    test_ = {};
    here_.reset();
    is_lost_ = true;  // and maybe the context of the thread with it
    if (state_ == kAside) work_->stops = true;
    else state_ = kEnds;
}

// A driver that has hung up in there keeps the thread. Then the game goes on without it, and with what it has made before.
bool HeadStart::end(const Size& window, bool is_known) {
    const double now = Clock::now();
    if (ends_ == 0) ends_ = now + kPatience;
    const bool is_late = now > ends_;
    if (!is_known && !is_late && (state_ == kWaits || state_ == kMeasures)) {
        mark(true);
        // As long as the picture before it took, or on the weakest chips most of the time would go into the light in the dark.
        const double portion = left_ > 0 ? std::clamp(now - left_, kInTheDark, kMostInTheDark) : kInTheDark;
        const bool goes_on = (state_ == kMeasures || begin_test()) && measure(window, portion);
        left_ = Clock::now();
        if (goes_on) return false;
    }
    if (state_ == kMeasures) end_test();
    if (state_ == kHere) {
        here_->graphics().resume();
        const bool goes_on = here_->finish() && !is_late;
        if (!goes_on) found_.translated = here_->shaders().translated();
        here_->graphics().suspend();
        if (goes_on) return false;
    }
    if (state_ == kAside) {
        work_->stops = true;
        const bool is_done = work_->is_done;
        if (!is_done && !is_late) return false;
        if (!is_done) log_line("The last shaders that are made early do not come to an end");
        if (work_->is_found && !is_lost_) found_ = std::move(work_->found);
        work_.reset();
        if (found_.gives_none) log_line("The driver keeps its shaders to itself, so none could be made early");
    }
    state_ = kEnds;
    return true;
}

std::string HeadStart::give(Graphics& graphics, ShaderSet& shaders, QualityChoice& choice) {
    const bool is_here = here_ != nullptr;
    if (is_here) graphics.take_over(here_->graphics());
    else if (!found_.programs.empty()) graphics.keep_programs(std::move(found_.programs), request_.version, true);
    shaders.know(found_.translated);
    // Also if its shaders are still missing. Those of the smallest quality would be as well, and a better one would only come with the next start.
    if (is_measured_) choice.expect(best_);
    std::string said;
    if (found_.translated.count > 0) {
        char text[200];
        std::snprintf(text, sizeof text, "%d shaders were made in %.1f seconds while the original came, %s", found_.translated.count, found_.translated.seconds,
                      is_here ? "between the pictures" : "in a thread");
        said = text;
        if (is_here && here_->used().count > 0) {
            const FirstUses::Done& used = here_->used();
            std::snprintf(text, sizeof text, ". They drew for the first time in %d ways, which took %.2f seconds, and %.3f the longest of them", used.count,
                          used.seconds, used.longest);
            said += text;
        }
    }
    stop();
    return said;
}

void HeadStart::stop() {
#ifdef __APPLE__
    end_trial();
#endif
    constexpr double kAtTheEnd = 3;  // seconds
    if (work_) {
        work_->stops = true;
        for (const double end = Clock::now() + kAtTheEnd; !work_->is_done && Clock::now() < end;) Clock::sleep(0.002);
        work_.reset();
    }
    if (state_ == kMeasures) end_test();
    if (here_) here_->stop();
    here_.reset();
    mark(false);
    found_ = {};
    qualities_.clear();
    parts_.clear();
    done_ = 0;
    pace_ = {};
    goes_on_ = 0;
    ends_ = left_ = 0;
    is_measured_ = is_lost_ = false;
    best_ = Quality::kSmallest;
    state_ = kOff;
}

}  // namespace beyond
