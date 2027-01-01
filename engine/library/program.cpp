// The version of the program, whether the game may end it, bringing it up to date, what it says about the device, its statistics, and its place in the
// list of apps.
#include "library/program.h"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "core/log.h"
#include "language/keys.h"
#include "library/device_report.h"
#include "library/engine.h"
#include "library/library.h"
#include "library/said.h"
#include "library/view.h"
#include "script/array.h"
#include "script/convert.h"
#include "script/json.h"
#include "script/struct.h"
#include "view/read.h"
#include "system/app_folder.h"
#include "system/platform.h"
#include "system/real_files.h"

namespace beyond {

namespace {

Value beyond_version(Call& call) { return call.engine().about.version; }
Value beyond_waited(Call& call) { return static_cast<double>(call.engine().about.waited); }
Value beyond_can_quit(Call&) { return can_quit(); }

// Only the first title hears it. After a game it has its whole beginning again.
Value beyond_title_stood(Call& call) { return std::exchange(call.engine().about.title_stood, false); }
// From 0 to 1, while nothing goes on: how much is there of what the title needs, or of the quality that the player has chosen. It does not go back. Before a new
// OpenGL context for HDR nothing is.
Value beyond_loaded(Call& call) {
    Engine& engine = call.engine();
    if (engine.window.hdr.needs_context) return 0.0;
    if (engine.vista.waits()) return engine.vista.loaded();
    const double shaders = engine.hd_view.shaders().share();
    return engine.about.room_loaded >= 0 ? 0.7 * shaders + 0.3 * engine.about.room_loaded : shaders;
}

Value beyond_loaded_state(Call& call) {
    Engine& engine = call.engine();
    const Ref<Struct> state = call.memory().make_struct();
    if (engine.window.hdr.needs_context) {
        state->set("part", 0.0);
        state->set("done", 0.0);
        state->set("total", 0.0);
        state->set("stage", "hdr");
        return state;
    }
    if (engine.vista.waits()) {
        state->set("part", engine.vista.loaded());
        state->set("done", 0.0);
        state->set("total", 0.0);
        state->set("stage", "compiling");
        return state;
    }
    const ShaderSet& shaders = engine.hd_view.shaders();
    const double share = shaders.share();
    const bool warming = engine.about.room_loaded >= 0 && !shaders.are_missing() && engine.about.room_total > 0;
    const double part = engine.about.room_loaded >= 0 ? 0.7 * share + 0.3 * engine.about.room_loaded : share;
    const ShaderSet::Progress count = shaders.progress();
    state->set("part", part);
    state->set("done", static_cast<double>(warming ? engine.about.room_done : count.done));
    state->set("total", static_cast<double>(warming ? engine.about.room_total : count.all));
    state->set("stage", warming ? "warming" : "compiling");
    return state;
}

Value beyond_update(Call& call) {
    if (call.engine().files.guest()) return {};
    const std::string action(call.text(0));
    if (action != "check" && action != "install" && action != "restart" && action != "cancel") return call.fail("there is no \"%s\"", action.c_str());
    call.engine().about.asked.push_back(action);
    return {};
}

Value beyond_update_state(Call& call) {
    const AboutProgram& about = call.engine().about;
    const Ref<Struct> state = call.memory().make_struct();
    state->set("state", about.update.state);
    state->set("message", say(call.engine(), about.update.message));
    state->set("percent", about.update.percent);
    state->set("installed", about.version);
#if defined(BEYOND_OFFLINE)
    state->set("supported", false);
#else
    state->set("supported", true);
#endif
    state->set("can_replace", about.can_replace && !call.engine().files.guest());
    state->set("available", about.update.available);
    state->set("preview", about.update.preview);
    state->set("notes", about.update.notes);
    return state;
}

// beyond_unsaved(yes, [file]): whether the player would lose something now by closing the game. In a browser the page around it asks then, and whoever
// says yes there also gives up this file of the save folder.
Value beyond_unsaved(Call& call) {
    tell_unsaved(call.yes(0), call.count() > 1 ? std::string(call.text(1)) : std::string());
    return {};
}

// The name of what the picture shows that is being drawn, and whether somebody plays there. A page has none.
Value beyond_place(Call& call) {
    call.engine().about.pace.show(std::string(call.text(0)), call.yes(1));
    return {};
}

// `lines` for the page, each an array of parts, whether they can be copied, and whether the log of the start before goes with them. For the statistics: how the
// start before ended, how many seconds went by until the first picture, for how many of them somebody has translated shaders, and how many thousandths of
// a second a picture of the rooms took when that was measured last.
Value beyond_device(Call& call) {
    Memory& memory = call.memory();
    const Ref<Array> lines = memory.make_array();
    Engine& engine = call.engine();
    DeviceReport report = report_of(engine);
    const int own = engine.hd_view.wanted_quality();
    if (own < 0) {
        report.looks = engine.texts.say(text::options_frame_rate_flat);
#if defined(__3DS__)
        if (read_whole(engine.scripts.globals().find("NovaSmallHD"), 0)) report.looks = engine.texts.say(text::options_hd2d);
#endif
    } else {
        const Quality quality = own ? static_cast<Quality>(own - 1) : engine.hd_view.choice.best();
        report.looks = to_text(quality_name(engine, quality));
        if (!own) report.looks = engine.texts.say(text::options_device_line_automatic, {{value::quality, report.looks}});
    }
    for (const std::vector<std::string>& parts : report.parts(&engine.texts)) {
        const Ref<Array> line = memory.make_array();
        for (const std::string& part : parts) line->values.push_back(part);
        lines->values.push_back(line);
    }
    const Ref<Struct> device = memory.make_struct();
    device->set("lines", lines);
    device->set("copies", has_clipboard());
    device->set("log_before", !call.engine().options.log_before.empty());
    const Options& options = call.engine().options;
    HdView& view = call.engine().hd_view;
    device->set("last_end", options.last_end.empty() ? "unknown" : options.last_end);
    device->set("seconds", call.engine().about.opened);
    device->set("shader_time", view.shaders().translated().seconds);
    device->set("picture_time", view.choice.seconds() * 1000);
    return device;
}

// The end of a log below a line of its own. Nothing if there is no such file.
std::string part_of_log(const char* title, const std::string& path) {
    constexpr size_t kMost = 25000;  // letters. There can be two logs, and an issue on GitHub takes 65,536 with all that a player writes there.
    std::vector<uint8_t> log;
    if (path.empty() || !read_file(path, log)) return {};
    const auto begin = log.size() > kMost ? std::find(log.end() - static_cast<std::ptrdiff_t>(kMost), log.end(), '\n') : log.begin();
    return std::string("\n") + title + '\n' + std::string(begin, log.end());
}

// Everything that we know, for a message to us, with the log, and with the one of the start before if that ended in the middle of the game.
// Answers whether the system took it.
Value beyond_copy_device(Call& call) {
    const Options& options = call.engine().options;
    std::string text;
    for (const std::string& line : report_of(call.engine()).lines()) text += line + '\n';
    text += part_of_log("log.txt:", options.log);
    text += part_of_log("The start before did not end by itself. Its log, log-before.txt:", options.log_before);
    text = without_home(text, home_folder());
    for (char& letter : text) {
        if (letter != '\n' && (letter < ' ' || letter > '~')) letter = '?';  // Java stumbles over what is no right UTF-8
    }
    return set_clipboard(text);
}

// Whether this program would send statistics, so that it has to ask the player.
Value beyond_statistics(Call& call) { return call.engine().about.statistics.can; }

Value beyond_statistics_answer(Call& call) {
    if (call.engine().files.guest()) return {};
    call.engine().about.statistics.answer = call.yes(0);
    return {};
}

// Whether the program can put itself into the list of apps and take itself out again, so that the player can choose that.
Value beyond_app_list(Call& call) { return call.engine().about.app_list.can; }

Value beyond_app_list_choose(Call& call) {
    if (call.engine().files.guest()) return {};
    call.engine().about.app_list.wanted = call.yes(0);
    return {};
}

// beyond_tell(place, name, data): the player has come to a place, or something with this name has happened there. `data` is a struct of
// numbers and short words.
Value beyond_tell(Call& call) {
    if (call.engine().files.guest()) return {};
    StatisticsTalk::Event event{std::string(call.text(0)), call.is_given(1) ? std::string(call.text(1)) : std::string(), {}};
    if (call.is_given(2) && !write_json(call[2], false, event.data)) return call.fail("the data hold themselves");
    if (call.engine().about.statistics.can) call.engine().about.statistics.told.push_back(std::move(event));
    return {};
}

// Whether this is a phone with letters on real keys, which has neither TAB nor F1.
Value beyond_letter_keys(Call&) { return made_for_fingers() && has_buttons_beside_screen(); }

const Function program_functions[] = {
    {"beyond_version", 0, 0, beyond_version},
    {"beyond_can_quit", 0, 0, beyond_can_quit},
    {"beyond_waited", 0, 0, beyond_waited},
    {"beyond_loaded", 0, 0, beyond_loaded},
    {"beyond_loaded_state", 0, 0, beyond_loaded_state},
    {"beyond_title_stood", 0, 0, beyond_title_stood},
    {"beyond_update", 1, 1, beyond_update},
    {"beyond_update_state", 0, 0, beyond_update_state},
    {"beyond_unsaved", 1, 2, beyond_unsaved},
    {"beyond_place", 2, 2, beyond_place},
    {"beyond_device", 0, 0, beyond_device},
    {"beyond_copy_device", 0, 0, beyond_copy_device},
    {"beyond_statistics", 0, 0, beyond_statistics},
    {"beyond_letter_keys", 0, 0, beyond_letter_keys},
    {"beyond_statistics_answer", 1, 1, beyond_statistics_answer},
    {"beyond_tell", 1, 3, beyond_tell},
    {"beyond_app_list", 0, 0, beyond_app_list},
    {"beyond_app_list_choose", 1, 1, beyond_app_list_choose},
};

}  // namespace

void add_program_functions(Scripts& scripts) { scripts.add(program_functions); }

}  // namespace beyond
