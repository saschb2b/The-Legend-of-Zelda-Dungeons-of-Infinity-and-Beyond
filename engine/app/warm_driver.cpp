#include "app/warm_driver.h"

#include <algorithm>
#include <cmath>

#include "core/log.h"
#include "system/clock.h"
#include "system/window.h"
#include "view/shader_set.h"

namespace beyond {

WarmDriver::~WarmDriver() {
    stops_ = true;
    if (thread_) SDL_WaitThread(thread_, nullptr);
}

void WarmDriver::start(Graphics& window, ShaderSet& shaders, bool can_be_bright) {
    quality_ = shaders.requested();
    bright_ = shaders.wants_bright();
    if (!context_.open_for_driver()) {
        log_line("Shader helper: no independent context, the window prepares everything");
        return;
    }
    started_ = Clock::now();
    can_be_bright_ = can_be_bright;
    shaders.for_first_picture();  // adds the texts
    const auto outside = shaders.all_asked_for();
    shaders.leave_forest(true);
    const auto title = shaders.all_asked_for();
    const auto copy = [&](int shader, std::vector<Text>& to) {
        to.push_back({std::string(window.shader_name(shader)), std::string(window.vertex_text(shader)), std::string(window.fragment_text(shader))});
    };
    for (const int shader : outside) {
        if (shader < 0) continue;
        if (std::find(title.begin(), title.end(), shader) != title.end()) copy(shader, title_);
        else {
            copy(shader, forest_);
            outside_.push_back(shader);
        }
    }
    for (const int shader : shaders.for_rooms()) copy(shader, rooms_);
    constexpr size_t kStack = 4 * 1024 * 1024;
    thread_ = SDL_CreateThreadWithStackSize(run, "shader helper", kStack, this);
    if (!thread_) shaders.leave_forest(false);
    else log_line("Title shaders: window %zu, independent helper %zu for the forest and %zu for the rooms, %s",
                  title_.size(), forest_.size(), rooms_.size(), bright_ ? "HDR" : "ordinary colours");
}

// A long draw can delay even an unrelated window at the swap, in ordinary colours as well as with HDR.
double WarmDriver::share() const {
    if (!thread_ || stops_ || failed_ || left_) return 1;
    return linked_ ? drawing_share(ready_) : 0;
}

double WarmDriver::drawing_share(double since) {
    // Five drawings can take two thirds of the time. Let the line grow even while one of them holds up the driver.
    // On a Radeon the forest and rooms took about 15 seconds. Leave a little of the line for slower computers.
    constexpr double kLinked = 0.2, kHalf = 5;  // seconds to cover half the distance still to go
    return since < 0 ? kLinked : 1 - (1 - kLinked) * std::exp2(-(Clock::now() - since) / kHalf);
}

bool WarmDriver::matches(const ShaderSet& shaders) const {
    // Vista can put off a better quality before the old helper has left. The old one was already told to stop.
    // A failed context, though, leaves this quality with the window for good.
    return (!stops_ || failed_) && shaders.is_asked() && quality_ == shaders.requested() && bright_ == shaders.wants_bright();
}

// No waiting here. The window has all the texts and does the missing work itself.
void WarmDriver::follow(Graphics& window, ShaderSet& shaders, bool measured, bool expired) {
    if (!thread_ || !shaders.is_asked() || stops_) return;
    if (failed_ || !matches(shaders) || !shaders.for_title()) {
        stops_ = true;
        shaders.leave_forest(false);
        return;
    }
    if (expired) {
        log_line("Shader helper: limit reached after %.3f seconds, leaving the rest for the window", Clock::now() - started_);
        stops_ = true;
        return;
    }
    if (measured && !measured_) {
        ready_ = Clock::now();
        log_line("Shader helper: title ready after %.3f seconds, waiting for first drawings", ready_ - started_);
        measured_ = true;
    }
    if (ready_ >= 0 && left_) {
        log_line("Shader helper: the title waited %.3f seconds for first drawings", Clock::now() - ready_);
        ready_ = -1;
    }
    if (!forest_ready_ || next_ == outside_.size()) return;
    // The window still needs programs of its own. Pick them up in small portions while the title and menus are on the screen.
    constexpr double kPortion = 0.002;
    const double begin = Clock::now();
    do {
        const int shader = outside_[next_];
        if (window.is_prepared(shader)) ++next_;
        else if (!window.prepare_shader(shader)) break;  // the driver is still linking
    } while (next_ < outside_.size() && Clock::now() - begin < kPortion);
}

// The driver links in parallel if it has all the texts before the first question.
void WarmDriver::prepare(const std::vector<Text>& texts) {
    const size_t first = shaders_.size();
    for (const Text& text : texts) {
        context_.answer();
        if (stops_) return;
        const int shader = graphics_.add_shader(text.name, text.vertex, text.fragment);
        shaders_.push_back(shader);
        while (!stops_ && graphics_.send_ahead(shader)) {}
    }
    for (size_t i = first; i < shaders_.size() && !stops_; ++i) {
        context_.answer();
        graphics_.shader_works(shaders_[i]);
    }
}

void WarmDriver::draw(FirstUses::Place place) {
    FirstUses uses(graphics_, true);
    while (!stops_ && uses.work(quality_, place, shaders_, 0, bright_)) context_.answer();
    uses.stop();
}

int WarmDriver::run(void* argument) {
    auto& work = *static_cast<WarmDriver*>(argument);
    const double start = Clock::now();
    if (!work.context_.enter()) {
        log_line("Shader helper: could not open a hidden window");
        work.failed_ = true;
        work.left_ = true;
        return 0;
    }
    std::string error;
    if (work.can_be_bright_) work.graphics_.expect_bright();
    if (!work.graphics_.start(Window::find_function, error)) {
        log_line("Shader helper: %s", error.c_str());
        work.failed_ = true;
    } else {
        work.graphics_.set_window(16, 16);
        work.prepare(work.forest_);
        const double outside = Clock::now();
        work.prepare(work.rooms_);
        const double linked = Clock::now();
        if (!work.stops_) log_line("Shader helper: forest linked in %.3f seconds, rooms in %.3f", outside - start, linked - outside);
        work.linked_ = true;
        // Draw only after the last measurement. First uses in this context made a 4 ms picture take 61 ms in the other one.
        while (!work.stops_ && !work.measured_) {
            work.context_.answer();
            SDL_Delay(5);
        }
        if (!work.stops_) log_line("Shader helper: drawing in quality %d after the window measured it", static_cast<int>(work.quality_) + 1);
        work.prepare(work.title_);
        work.draw(FirstUses::kForest);
        const double forest = Clock::now();
        work.forest_ready_ = true;
        if (!work.stops_) log_line("Shader helper: forest ready after %.3f seconds", forest - start);
        work.draw(FirstUses::kRooms);
        if (!work.stops_) log_line("Shader helper: rooms in %.3f seconds, ready after %.3f", Clock::now() - forest, Clock::now() - start);
        work.graphics_.stop();
    }
    work.context_.leave();
    work.left_ = true;
    return 0;
}

}  // namespace beyond
