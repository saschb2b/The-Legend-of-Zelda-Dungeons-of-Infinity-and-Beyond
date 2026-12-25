#include "world/overlay.h"

#include "world/world.h"

namespace beyond {

void Overlay::draw(int width, int height) {
    if (script_.is_undefined()) return;
    const Stopwatch::Lap lap(world_.script_time);
    Graphics& graphics = drawing_.graphics;
    graphics.set_view(0, 0, static_cast<float>(width), static_cast<float>(height), {0, 0, width, height});
    const int targets = graphics.target_count();
    Struct* const globals = &scripts_.globals();
    const Value script = script_;  // it may be another one afterwards
    scripts_.call(script, globals, globals, {});
    if (scripts_.failed()) {
        // Once is enough. Nothing in the game needs it.
        while (graphics.target_count() > targets) graphics.reset_target();
        world_.report_error();
        script_ = {};
    }
    graphics.submit();
}

}  // namespace beyond
