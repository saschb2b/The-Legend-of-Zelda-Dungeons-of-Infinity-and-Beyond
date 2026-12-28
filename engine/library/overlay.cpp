// What lies over every picture (world/overlay.h), and what there is to say in it: the frame rate, and how the place in the picture is drawn.
#include <algorithm>
#include <string>

#include "library/draw.h"
#include "library/library.h"
#include "library/view.h"
#include "script/convert.h"

namespace beyond {

namespace {

// This function is called after every picture from now on, undefined for none.
Value over(Call& call) {
    call.engine().overlay.set(call[0]);
    return {};
}

// Pictures in the last second, or -1 as long as nobody knows, and the longest time from one to the next in it, in milliseconds.
Value rate(Call& call) { return call.engine().about.frame_rate.speed(); }
Value longest(Call& call) { return call.engine().about.frame_rate.longest() * 1000; }

// The last two seconds in a rectangle, in two colours: a stroke for each picture, and a higher one for each that came late.
Value draw_frames(Call& call) {
    const double left = call.real(0), top = call.real(1), wide = call.real(2) / FrameRate::kPlaces, high = call.real(3);
    const int plain = colour(call, 4), late = colour(call, 5);
    Drawing& drawing = beyond::drawing(call);
    const int before = drawing.colour();
    FrameRate::Strokes strokes;
    const int count = call.engine().about.frame_rate.strokes(strokes);
    for (int i = 0; i < count; i++) {
        const FrameRate::Stroke& stroke = strokes[static_cast<size_t>(i)];
        constexpr double kPlain = 0.12, kLeast = 0.5, kHighest = 0.1;  // parts of the height, and the seconds that take all of it
        const double part = stroke.is_late ? std::clamp(stroke.seconds / kHighest, kLeast, 1.0) : kPlain, x = left + stroke.place * wide;
        drawing.set_colour(stroke.is_late ? late : plain);
        drawing.rectangle(x, top + high * (1 - part), x + wide - 1, top + high - 1, false);  // which draws one more to the right and below
    }
    drawing.set_colour(before);
    return {};
}

// The quality in which the place in the picture is drawn, and how many pixels it has: "High 1280x960". Empty while there is none.
Value looks(Call& call) {
    Engine& engine = call.engine();
    const bool in_rooms = engine.hd_view.on();
    if (!in_rooms && !engine.vista.is_ready()) return std::string();
    const Size& size = in_rooms ? engine.hd_view.size() : engine.vista.scene().size();
    return to_text(quality_name(engine, in_rooms ? engine.hd_view.quality() : engine.vista.quality())) + " " + std::to_string(size.width) + "x" +
           std::to_string(size.height);
}

const Function overlay_functions[] = {
    {"beyond_over", 1, 1, over},
    {"beyond_frame_rate", 0, 0, rate},
    {"beyond_longest_frame", 0, 0, longest},
    {"beyond_draw_frames", 6, 6, draw_frames},
    {"beyond_looks", 0, 0, looks},
};

}  // namespace

void add_overlay_functions(Scripts& scripts) { scripts.add(overlay_functions); }

}  // namespace beyond
