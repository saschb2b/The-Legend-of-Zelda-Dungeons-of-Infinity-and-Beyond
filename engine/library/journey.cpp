// What the scripts of the benchmark ask of the program: beyond_bench_*, for NovaBench.gml and NovaBenchPage.gml.
#include "library/journey.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "core/log.h"
#include "language/keys.h"
#include "library/device_report.h"
#include "library/engine.h"
#include "library/library.h"
#include "library/said.h"
#include "library/view.h"
#include "script/array.h"
#include "script/struct.h"
#include "system/app_folder.h"
#include "system/platform.h"

namespace beyond {

namespace {

constexpr double kInTests = 0.004;  // seconds for a picture: there every computer gives the same result

Journey& journey(Call& call) { return call.engine().about.journey; }

// Two lines in parts, as on the page with everything about the device, but with how the journey was drawn. How fast the game was before does not
// belong here.
std::vector<std::vector<std::string>> device_of(const Engine& engine) {
    DeviceReport report = report_of(engine);
    report.pace = nullptr;
    report.controller.clear();
    report.looks = engine.about.journey.looks;
    return report.parts();
}

// "High", or "High in HDR, rooms in 960x720" where the display has that and where this is not the size of the window.
std::string looks_of(Engine& engine) {
    HdView& view = engine.hd_view;
    if (!view.on()) return view.looks();
    const std::string name = std::string(HdView::name_of(view.quality())) + (view.shaders().are_bright() ? " in HDR" : "");
    const Size& size = view.size();
    if (size.width == engine.window.width() && size.height == engine.window.height()) return name;
    return name + ", rooms in " + std::to_string(size.width) + "x" + std::to_string(size.height);
}

// What the numbers mean, as the page says it.
Value told(Engine& engine, const Verdict& verdict) {
    if (verdict.text < 0) return {};
    const Quality better = verdict.better > 0 ? static_cast<Quality>(verdict.better - 1) : verdict.quality;
    return say(engine, verdict.text, {{value::quality, quality_name(engine, verdict.quality)}, {value::better, quality_name(engine, better)}});
}

// Whether somebody has started the program for this: --benchmark.
Value asked(Call& call) { return Value(call.engine().options.benchmark); }

// Everything stays as it is from now on, and the hero in the room where he is. Gives the quality that the rooms will have, 1 to 4 as in the options.
Value begin(Call& call) {
    Engine& engine = call.engine();
    Journey& now = journey(call);
    now = Journey();
    now.is_on = true;
    now.random = engine.random;
    engine.files.seal(true);
    engine.hd_view.choice.hold(true);
    engine.hd_view.workshop().stay(true);
    return static_cast<int>(engine.hd_view.choice.best()) + 1;
}

// The pictures from now on show the place with this name, a text or any other. Without a name they show none that counts.
Value place(Call& call) {
    Engine& engine = call.engine();
    Journey& now = journey(call);
    const std::string name = english_of(call[0]);
    if (name.empty()) {
        now.benchmark.leave();
    } else {
        now.benchmark.enter(name);
        now.names.push_back(text_number(call[0]));
    }
    now.looks = looks_of(engine);
    const HdView& view = engine.hd_view;
    if (view.on()) now.drawn = {true, view.quality(), view.scale(), std::min(view.window_scale(), kPlainSteps)};
    return {};
}

// Finds out how long the device needs for a picture of the last place, a part in every step. The game has to stand still, and nobody may be looking. Gives
// whether that goes on.
Value measure(Call& call) {
    Engine& engine = call.engine();
    Journey& now = journey(call);
    if (engine.options.counted() || now.time.is_known()) {
        now.benchmark.set_drawing(engine.options.counted() ? kInTests : now.time.seconds());
        now.time = {};
        return Value(false);
    }
    if (engine.vista.is_ready()) engine.vista.time_pictures(now.time);
    else if (engine.hd_view.on()) engine.hd_view.time_next(now.time);
    else now.times_flat = true;
    return Value(true);
}

// Whether everything is there that the next pictures need: the shaders, and what belongs to the rooms that they show. A test makes all that at the moment
// it is needed.
Value ready(Call& call) {
    if (call.engine().options.counted()) return Value(true);
    HdView& view = call.engine().hd_view;
    const ShaderSet& shaders = view.shaders();
    return Value(!(shaders.is_asked() && shaders.are_missing()) && (!view.on() || view.workshop().is_done()));
}

// It is over, and everything as before. Whether there is a result: not if somebody has ended it.
Value end(Call& call) {
    Engine& engine = call.engine();
    Journey& now = journey(call);
    if (!now.is_on) return {};
    engine.files.seal(false);
    engine.hd_view.choice.hold(false);
    engine.hd_view.workshop().stay(false);
    engine.random = now.random;
    now.is_on = false;
    if (!call.yes(0)) {
        now = Journey();
        return {};
    }
    now.verdict = judge(now.benchmark, now.drawn);
    const std::vector<std::string> lines = now.lines(engine);
    for (const std::string& line : lines) {
        log_line("%s%s", &line == lines.data() ? "" : "  ", line.c_str());
        if (engine.options.benchmark) print_line(line);
    }
    return {};
}

// For the page: numbers in pictures a second and in milliseconds. Undefined before the first one.
Value result(Call& call) {
    Engine& engine = call.engine();
    const Journey& now = journey(call);
    if (now.is_on || now.benchmark.places().empty()) return {};
    Memory& memory = call.memory();
    const auto numbers = [&](const Benchmark::Place& place) {
        const Ref<Struct> line = memory.make_struct();
        line->set("rate", place.speed());
        line->set("longest", place.longest * 1000);
        line->set("drawing", place.drawing * 1000);
        return line;
    };
    const Ref<Struct> all = numbers(now.benchmark.all());
    all->set("slowest", now.benchmark.slowest());
    all->set("verdict", told(engine, now.verdict));
    all->set("better", now.verdict.better);
    all->set("copies", has_clipboard());
    const Ref<Array> places = memory.make_array();
    for (const Benchmark::Place& place : now.benchmark.places()) {
        const Ref<Struct> line = numbers(place);
        const int name = now.names[places->values.size()];
        line->set("name", name < 0 ? Value(place.name) : say(engine, name));
        places->values.push_back(line);
    }
    all->set("places", places);
    const Ref<Array> device = memory.make_array();
    for (const std::vector<std::string>& parts : device_of(engine)) {
        const Ref<Array> line = memory.make_array();
        for (const std::string& part : parts) line->values.push_back(part);
        device->values.push_back(line);
    }
    all->set("device", device);
    return all;
}

// The same as in the log, for a message. Answers whether the system took it.
Value copy(Call& call) {
    std::string text;
    for (const std::string& line : journey(call).lines(call.engine())) text += line + '\n';
    return Value(set_clipboard(without_home(text, home_folder())));
}

const Function journey_functions[] = {
    {"beyond_bench_asked", 0, 0, asked},
    {"beyond_bench_begin", 0, 0, begin},
    {"beyond_bench_place", 1, 1, place},
    {"beyond_bench_measure", 0, 0, measure},
    {"beyond_bench_ready", 0, 0, ready},
    {"beyond_bench_end", 1, 1, end},
    {"beyond_bench_result", 0, 0, result},
    {"beyond_bench_copy", 0, 0, copy},
};

}  // namespace

std::vector<std::string> Journey::lines(Engine& engine) const {
    std::vector<std::string> lines;
    char text[200];
    std::snprintf(text, sizeof text, "The benchmark: %.1f pictures a second, %.1f in the slowest hundredth", benchmark.all().speed(), benchmark.slowest());
    lines.emplace_back(text);
    for (const std::vector<std::string>& parts : device_of(engine)) {
        std::string line;
        for (const std::string& part : parts) line += (line.empty() ? "" : ", ") + part;
        lines.push_back(line);
    }
    std::snprintf(text, sizeof text, "%-24s %9s %12s %9s %9s", "", "a second", "longest wait", "drawing", "at work");
    lines.emplace_back(text);
    const auto add = [&](const Benchmark::Place& place, const char* name) {
        std::snprintf(text, sizeof text, "%-24s %9.1f %9.1f ms %6.2f ms %6.2f ms", name, place.speed(), place.longest * 1000, place.drawing * 1000, place.work() * 1000);
        lines.push_back(text + (place.why.empty() ? place.why : "   " + place.why));
    };
    for (const Benchmark::Place& place : benchmark.places()) add(place, place.name.c_str());
    add(benchmark.all(), "All of it");
    lines.push_back(english_of(told(engine, verdict)));
    return lines;
}

void add_journey_functions(Scripts& scripts) { scripts.add(journey_functions); }

}  // namespace beyond
