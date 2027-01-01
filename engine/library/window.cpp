// The window and the display: GameMaker's window_* and display_*, except those of the GUI. All sizes are in pixels.
#include <algorithm>
#include <cmath>

#include "library/engine.h"
#include "library/library.h"
#include "system/platform.h"

namespace beyond {

namespace {

Value flat_only(Call&) {
#if defined(BEYOND_SDL_FLAT)
    return true;
#else
    return false;
#endif
}

Value slow_driver(Call& call) {
#ifdef __APPLE__
    return call.engine().options.driver.slow();
#else
    (void)call;
    return false;
#endif
}

const Window& window(Call& call) { return call.engine().window; }

Value window_get_width(Call& call) { return window(call).width(); }
Value window_get_height(Call& call) { return window(call).height(); }
Value window_get_x(Call& call) { return window(call).x(); }
Value window_get_y(Call& call) { return window(call).y(); }
Value window_get_fullscreen(Call& call) { return window(call).full_screen() ? 1 : 0; }
Value window_has_focus(Call& call) { return call.engine().input.focused() ? 1 : 0; }

// Whether the player can have a window at all.
Value choice(Call&) { return has_windows(); }
Value calm(Call&) { return calm_picture(); }

// No argument locks the picture as it is now. Only a saved direction or Automatic can come from the file.
Value set_window_rotation(Call& call) {
    int direction = call.count() ? call.whole(0) : -1;
    if (call.count() && (direction < 0 || direction > 4)) direction = 0;
    if (call.engine().options.hidden && environment("BEYOND_TEST_ANDROID_ROTATION") == "1") {
        if (direction < 0) return window(call).whole_width() > window(call).whole_height() ? 2 : 1;
        return direction;
    }
    return set_rotation(direction);
}

bool test_companion(Call& call) { return call.engine().options.hidden && window(call).companion.width > 0; }

Value has_companion(Call& call) { return test_companion(call) || window(call).companion.available(); }

Value set_companion(Call& call) {
    call.engine().window.companion.enable(call.yes(0));
    return {};
}

Value companion_frame(Call& call) {
    Companion& lower = call.engine().window.companion;
    if (!test_companion(call) && !lower.next()) return {};
    const Ref<Array> frame = call.memory().make_array();
    frame->values = {lower.width, lower.height, lower.x, lower.y};
    lower.x = -1;
    return frame;
}

Value show_companion(Call& call) {
    Drawing& drawing = call.engine().drawing;
    const int surface = call.whole(0);
    if (!drawing.graphics.is_surface(surface)) return {};
    if (!test_companion(call)) call.engine().window.companion.texture = drawing.graphics.open_gl_texture(surface);
    else if (environment("BEYOND_TEST_COMPANION") != "upper") {
        const bool blended = drawing.graphics.blending();
        drawing.graphics.set_blending(false);
        drawing.surface_stretched(surface, 0, 0, window(call).width(), window(call).height());
        drawing.graphics.set_blending(blended);
    }
    return {};
}

// So many pixels are a unit of a web page, of which a phone has about 160 on an inch. 1 where nobody says how dense the display is.
Value density(Call& call) { return call.engine().window.touch_screen().density; }

// How much of what scripts draw on is lost to a notch or to round corners: left, top, right, bottom. A phone's buttons may leave them only a part of it.
Value edges(Call& call) {
    const TouchScreen& screen = call.engine().window.touch_screen();
    const TouchControls::Part now = call.engine().input.touch.game();
    const Ref<Array> found = call.memory().make_array();
    for (const int lost : {screen.left - now.x, screen.top - now.y, screen.right - (screen.width - now.x - now.width), screen.bottom - (screen.height - now.y - now.height)}) {
        found->values.push_back(std::max(0, lost));
    }
    return found;
}

Value window_set_fullscreen(Call& call) {
    call.engine().window.set_full_screen(call.yes(0));
    return {};
}

// What is there for a display with HDR: 0 nothing, 1 the display has it, 2 the picture is made for it, 3 the same on a phone, which chooses how bright
// white is.
Value hdr(Call& call) { return static_cast<int>(window(call).hdr.state); }

// Whether a player who has not chosen gets it.
Value hdr_at_first(Call&) { return HdrChoice::kAtFirst; }

// Whether whoever switches it on has to be asked if it can stay, because few devices have shown it yet.
Value hdr_asks(Call&) { return HdrChoice::kOnPhone || Window::has_new_hdr(); }

// The player has said that it can, or Link walks in this step. Nobody does either without seeing the picture (app/hdr_trial.h).
Value hdr_stays(Call& call) {
    call.engine().window.hdr.stays = true;
    return {};
}
Value hdr_walks(Call& call) {
    call.engine().window.hdr.walked++;
    return {};
}

// Whether it is a phone, which alone decides how bright white is. NovaWindow_Hdr says so only once the picture is there.
Value hdr_on_phone(Call&) { return HdrChoice::kOnPhone; }

// What the system says of that display, in candelas for a square metre: the white of ordinary programs and the brightest light. 0 if nobody knows.
Value hdr_white(Call& call) { return static_cast<double>(window(call).hdr.says_white); }
Value hdr_light(Call& call) { return static_cast<double>(window(call).hdr.says_light); }

// NovaWindow_SetHdr(wanted, white, light): what the player has chosen. Both may have other numbers than the system says, or 0 for those.
Value set_hdr(Call& call) {
    HdrChoice& choice = call.engine().window.hdr;
    choice.wanted = call.yes(0);
    choice.white = call.single(1);
    choice.light = call.single(2);
    return {};
}

// NovaWindow_HdrWhole(): the next pictures reach the display as bright as the game is anywhere, whatever it says it can do. The page to set that looks for the
// limit of the display itself. Whoever wants more of them says it again, so nothing stays behind.
Value hdr_whole(Call& call) {
    call.engine().window.hdr.whole = HdrChoice::kSome;
    return {};
}

// The same for a display that is faster than the game, and for pictures between two steps.
Value smooth(Call& call) { return static_cast<int>(window(call).smooth.state); }

// NovaWindow_SetSmooth(wish): 0 automatic, 1 on, 2 off.
Value set_smooth(Call& call) {
    call.engine().window.smooth.wish = static_cast<SmoothChoice::Wish>(std::clamp(call.whole(0), 0, 2));
    return {};
}

// So many pictures a second the display shows, 0 if nobody knows. A system says 59 or 143 where it has 59.94 or 143.9. A test does not live by the clock.
Value rate(Call& call) {
    const Options& options = call.engine().options;
    constexpr int kUsual = 60;
    const double told = !options.counted() ? call.engine().clock.refresh_rate() : options.display > 0 ? options.display : kUsual;
    const int whole = static_cast<int>(std::lround(told));
    for (const int usual : {24, 144}) {
        if (whole == usual || whole + 1 == usual) return usual;
    }
    return (whole + 1) % 5 == 0 ? whole + 1 : whole;
}

// NovaWindow_SetLimit(pictures): so many a second at most, 0 for as many as the display shows.
Value set_limit(Call& call) {
    call.engine().window.limit = std::max(call.whole(0), 0);
    return {};
}

// For each display that shows a part of a rectangle on the desktop: that part, then the whole display, as left, top, right, bottom.
Value window_get_visible_rects(Call& call) {
    const int left = call.whole(0), top = call.whole(1), right = call.whole(2), bottom = call.whole(3);
    const Ref<Array> found = call.memory().make_array();
    for (const Display& display : window(call).displays()) {
        const int display_right = display.x + display.width, display_bottom = display.y + display.height;
        const int x1 = std::max(left, display.x), y1 = std::max(top, display.y);
        const int x2 = std::min(right, display_right), y2 = std::min(bottom, display_bottom);
        if (x1 >= x2 || y1 >= y2) continue;
        for (const int side : {x1, y1, x2, y2, display.x, display.y, display_right, display_bottom}) found->values.push_back(side);
    }
    return found;
}

Value display_get_width(Call& call) { return window(call).display().width; }
Value display_get_height(Call& call) { return window(call).display().height; }

// The window never has a border in the full screen and always outside of it. The program waits for the display by its own rules
// (system/clock.h).
Value do_nothing(Call&) { return {}; }

const Function window_functions[] = {
    {"window_get_width", 0, 0, window_get_width},
    {"window_get_height", 0, 0, window_get_height},
    {"window_get_x", 0, 0, window_get_x},
    {"window_get_y", 0, 0, window_get_y},
    {"window_get_fullscreen", 0, 0, window_get_fullscreen},
    {"window_set_fullscreen", 1, 1, window_set_fullscreen},
    {"window_has_focus", 0, 0, window_has_focus},
    {"window_get_visible_rects", 4, 4, window_get_visible_rects},
    {"window_enable_borderless_fullscreen", 1, 1, do_nothing},
    {"window_set_showborder", 1, 1, do_nothing},
    {"NovaWindow_FlatOnly", 0, 0, flat_only},
    {"NovaWindow_SlowDriver", 0, 0, slow_driver},
    {"NovaWindow_Calm", 0, 0, calm},
    {"NovaWindow_Choice", 0, 0, choice},
    {"NovaWindow_SetRotation", 0, 1, set_window_rotation},
    {"NovaWindow_HasCompanion", 0, 0, has_companion},
    {"NovaWindow_SetCompanion", 1, 1, set_companion},
    {"NovaWindow_CompanionFrame", 0, 0, companion_frame},
    {"NovaWindow_ShowCompanion", 1, 1, show_companion},
    {"NovaWindow_Density", 0, 0, density},
    {"NovaWindow_Edges", 0, 0, edges},
    {"NovaWindow_Hdr", 0, 0, hdr},
    {"NovaWindow_HdrAsks", 0, 0, hdr_asks},
    {"NovaWindow_HdrAtFirst", 0, 0, hdr_at_first},
    {"NovaWindow_HdrLight", 0, 0, hdr_light},
    {"NovaWindow_HdrOnPhone", 0, 0, hdr_on_phone},
    {"NovaWindow_HdrStays", 0, 0, hdr_stays},
    {"NovaWindow_HdrWalks", 0, 0, hdr_walks},
    {"NovaWindow_HdrWhite", 0, 0, hdr_white},
    {"NovaWindow_HdrWhole", 0, 0, hdr_whole},
    {"NovaWindow_SetHdr", 3, 3, set_hdr},
    {"NovaWindow_Smooth", 0, 0, smooth},
    {"NovaWindow_SetSmooth", 1, 1, set_smooth},
    {"NovaWindow_Rate", 0, 0, rate},
    {"NovaWindow_SetLimit", 1, 1, set_limit},
    {"display_get_width", 0, 0, display_get_width},
    {"display_get_height", 0, 0, display_get_height},
    {"display_reset", 2, 2, do_nothing},
    {"display_set_timing_method", 1, 1, do_nothing},
};

}  // namespace

void add_window_functions(Scripts& scripts) { scripts.add(window_functions); }

}  // namespace beyond
