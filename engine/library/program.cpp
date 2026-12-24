// The version of the program, bringing it up to date, and what it says about the device.
#include "library/program.h"

#include <algorithm>
#include <cstdint>

#include "library/device_report.h"
#include "library/engine.h"
#include "library/library.h"
#include "script/array.h"
#include "script/struct.h"
#include "system/app_folder.h"
#include "system/platform.h"
#include "system/real_files.h"

namespace beyond {

namespace {

Value beyond_version(Call& call) { return call.engine().about.version; }

Value beyond_update(Call& call) {
    const std::string action(call.text(0));
    if (action != "check" && action != "install" && action != "restart" && action != "cancel") return call.fail("there is no \"%s\"", action.c_str());
    call.engine().about.asked.push_back(action);
    return {};
}

Value beyond_update_state(Call& call) {
    const AboutProgram& about = call.engine().about;
    const Ref<Struct> state = call.memory().make_struct();
    state->set("state", about.update.state);
    state->set("message", about.update.message);
    state->set("percent", about.update.percent);
    state->set("installed", about.version);
    state->set("available", about.update.available);
    state->set("preview", about.update.preview);
    state->set("notes", about.update.notes);
    return state;
}

// The name of what the picture shows that is being drawn, and whether somebody plays there. A page has none.
Value beyond_place(Call& call) {
    call.engine().about.pace.show(std::string(call.text(0)), call.yes(1));
    return {};
}

// `lines` for the page, each an array of parts, whether they can be copied, and whether the log of the start before goes with them.
Value beyond_device(Call& call) {
    Memory& memory = call.memory();
    const Ref<Array> lines = memory.make_array();
    for (const std::vector<std::string>& parts : report_of(call.engine()).parts()) {
        const Ref<Array> line = memory.make_array();
        for (const std::string& part : parts) line->values.push_back(part);
        lines->values.push_back(line);
    }
    const Ref<Struct> device = memory.make_struct();
    device->set("lines", lines);
    device->set("copies", has_clipboard());
    device->set("log_before", !call.engine().options.log_before.empty());
    return device;
}

// The end of a log below a line of its own. Nothing if there is no such file.
std::string part_of_log(const char* title, const std::string& path) {
    constexpr size_t kMost = 50000;  // letters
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

const Function program_functions[] = {
    {"beyond_version", 0, 0, beyond_version},
    {"beyond_update", 1, 1, beyond_update},
    {"beyond_update_state", 0, 0, beyond_update_state},
    {"beyond_place", 2, 2, beyond_place},
    {"beyond_device", 0, 0, beyond_device},
    {"beyond_copy_device", 0, 0, beyond_copy_device},
};

}  // namespace

void add_program_functions(Scripts& scripts) { scripts.add(program_functions); }

}  // namespace beyond
