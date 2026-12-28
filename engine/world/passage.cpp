#include "world/passage.h"

#include <utility>

#include "script/convert.h"
#include "world/world.h"

namespace beyond {

void Passage::begin(Value step, Value before, Value over) {
    step_ = std::move(step);
    before_ = std::move(before);
    over_ = std::move(over);
    is_on_ = true;
    game_ = kGoesOn;
}

// The functions may run at this moment, so they are forgotten later.
void Passage::end() {
    is_on_ = false;
    game_ = kGoesOn;
}

void Passage::step() {
    if (!is_on_) {
        step_ = before_ = over_ = {};
        return;
    }
    double answer = 0;
    if (!to_real(run(step_), answer)) answer = 0;
    game_ = !is_on_ ? kGoesOn : answer > 2.5 ? kStandsSeen : answer > 1.5 ? kStandsStill : answer > 0.5 ? kGoesOnUnseen : kGoesOn;
    stood_ += !takes_steps() || world_.is_leaving();  // A step that begins with another room has no events.
}

void Passage::before() {
    if (!is_on_) return;
    run(before_);
    // By itself, or it would come after the game's picture on the window, and that would have to be loaded again for what lies over it.
    drawing_.graphics.submit();
}

void Passage::over(int width, int height) {
    if (is_on_) cover(over_, width, height);
}

void Passage::cover(const Value& script, int width, int height) {
    drawing_.graphics.set_view(0, 0, static_cast<float>(width), static_cast<float>(height), {0, 0, width, height});
    run(script);
    drawing_.graphics.submit();
}

bool Passage::ask(const Value& script) {
    double answer = 0;
    return to_real(run(script), answer) && answer > 0.5;
}

// A mistake ends the passage, so that the game never waits for something that does not come.
Value Passage::run(const Value& script) {
    const Stopwatch::Lap lap(world_.script_time);
    const int targets = drawing_.graphics.target_count();
    Struct* const globals = &scripts_.globals();
    const Value answer = scripts_.call(script, globals, globals, {});
    if (!scripts_.failed()) return answer;
    while (drawing_.graphics.target_count() > targets) drawing_.graphics.reset_target();
    world_.report_error();
    end();
    return {};
}

}  // namespace beyond
