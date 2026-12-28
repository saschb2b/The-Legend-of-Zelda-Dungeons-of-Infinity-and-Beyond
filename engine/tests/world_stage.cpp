// Runs recorded cases (docs/TESTS.md) like tools/check.py does, but inside of this process and without a window, a graphics
// driver and sound. So it also runs where there is no display, in a debugger and with -DBEYOND_CHECKS=ON. Pictures are left out.
//
//     test_world_stage REFERENCE FOLDER [CASE …] [--time] [--interpret]     cases or how their names begin, else lists, probe, trace
//
// FOLDER is used for the files that the cases write. A case with a known difference is shown, but not counted as a mistake. With
// --time it says how long the steps took without the drawing, and the questions about collisions in them. If it was built with the
// scripts of `oracle` as C++ code, it runs those, but not the cases `trace`. With --interpret it runs the ones in the game file.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "library/engine.h"
#include "library/library.h"
#include "script/json.h"
#include "script/native_code.h"
#include "tests/blind_gl.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace {

using Lines = std::vector<std::string>;

constexpr size_t kMostShown = 5;

// --- What is recorded ------------------------------------------------------------------------------------------------

struct Case {
    std::string name, game, known;    // `known`: why it differs
    int64_t steps = 0;
    bool open_end = false;            // ours may have more lines
    std::vector<ScriptedPress> presses;
    Lines marks;                      // of the lines in the log that count
};

std::string read_all(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

bool read_case(const fs::path& folder, const std::string& name, Case& into) {
    Memory memory;
    Value json;
    std::string error;
    if (!read_json(memory, *make_text(read_all(folder / name / "case.json")), json, error) || !json.structure()) return false;
    const auto get = [&](const Value& of, const char* field) {
        const Value* const found = of.structure()->find(memory.names.number(field));
        return found ? *found : Value();
    };
    into.name = name;
    const Value game = get(json, "game"), presses = get(json, "presses"), marks = get(json, "marks");
    if (game.text()) into.game = std::string(*game.text());
    into.steps = static_cast<int64_t>(get(json, "steps").real());
    into.open_end = get(json, "open_end").is_number();
    if (name == "tour/7") into.known = "one spike, see tools/known.json";
    if (marks.array()) {
        for (const Value& mark : marks.array()->values) into.marks.emplace_back(*mark.text());
    }
    if (presses.array()) {
        for (const Value& press : presses.array()->values) {
            const auto number = [&](size_t n) { return static_cast<int>(press.array()->values[n].real()); };
            into.presses.push_back({number(0), number(1), number(2)});
        }
    }
    return true;
}

// References are compared by their number, not by the word before it.
std::string plain(const std::string& line) {
    std::string out;
    for (size_t at = 0; at < line.size();) {
        if (line.compare(at, 4, "ref ") != 0 || (at > 0 && (isalnum(line[at - 1]) || line[at - 1] == '_'))) {
            out += line[at++];
            continue;
        }
        size_t number = at + 4;
        while (number < line.size() && (islower(line[number]) || line[number] == '_')) number++;
        if (number > at + 4 && line[number] == ' ') number++;
        if (number < line.size() && (isdigit(line[number]) || line[number] == '-')) at = number;
        else out += line[at++];
    }
    while (!out.empty() && isspace(static_cast<unsigned char>(out.back()))) out.pop_back();
    return out;
}

Lines lines_of(const std::string& text) {
    Lines lines;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        lines.push_back(plain(text.substr(at, end - at)));
        at = end + 1;
    }
    return lines;
}

// --- The game --------------------------------------------------------------------------------------------------------

std::string messages;  // what the scripts have printed

Value note_message(Call& call) {
    messages += call.text(0);
    messages += '\n';
    return {};
}
const Function own_functions[] = {{"show_debug_message", 1, kAnyNumber, note_message}};

// What --time prints at the end of a case, in milliseconds of a step.
struct Times {
    std::vector<double> steps, collisions;

    void add(World& world, double seconds) {
        steps.push_back(seconds * 1e3);
        collisions.push_back(world.collision_time.take() * 1e3);
    }
    void print() {
        for (std::vector<double>* const times : {&steps, &collisions}) {
            if (times->empty()) return;
            std::sort(times->begin(), times->end());
            double sum = 0;
            for (const double time : *times) sum += time;
            printf("  %s: %.3f ms on average, %.3f in the middle, %.3f at most\n", times == &steps ? "steps" : "collisions",
                   sum / static_cast<double>(times->size()), (*times)[times->size() / 2], times->back());
        }
    }
};

bool with_times = false;
#ifdef BEYOND_SCRIPTS
const NativeCode* scripts = &game_scripts;
#else
const NativeCode* scripts = nullptr;
#endif

// Runs all steps of a case, with their pictures. False if the game cannot be read.
bool run(const std::string& reference, const std::string& saves, const Case& wanted) {
    Options options;
    options.seeded = true;
    options.steps = wanted.steps;
    Files files;
    Window window;
    Input input;
    Clock clock;
    Mixer mixer;
    Drawing drawing;
    std::string error;
    std::vector<uint8_t> file;
    Game game;
    if (!files.open(reference + "/game", saves, error) || !files.read(wanted.game, file) || !load_game(std::move(file), game, error)) {
        printf("no game %s in %s: %s\n", wanted.game.c_str(), reference.c_str(), error.c_str());
        return false;
    }
    const NativeCode* code = scripts;
    if (code && !join(*code, game, error)) {
        static bool has_said_it = false;
        if (!has_said_it) printf("The scripts of this program are for another game, so those in the game file are interpreted.\n%s\n", error.c_str());
        has_said_it = true;
        code = nullptr;
    }
    clock.count_steps();
    clock.start(0);
    if (!wanted.presses.empty()) input.controllers.add_script(wanted.presses);
    input.start(false);
    Languages languages;
    const auto engine = std::make_unique<Engine>(std::move(game), drawing, mixer, files, input, window, clock, languages, options);
    if (!drawing.start(engine->game, blind::find, error, false)) {
        printf("the drawing does not start: %s\n", error.c_str());
        return false;
    }
    engine->picture.start(1280, 960);
    engine->sound_files.load(0, engine->game, files, mixer);
    add_library(engine->scripts);
    engine->scripts.add(own_functions);
    if (code) engine->scripts.set_native(*code);
    engine->scripts.load(engine->game);
    engine->scripts.set_instances(engine->world);
    static bool has_named_them = false;
    for (const std::string_view name : engine->scripts.missing()) {
        if (!has_named_them) printf("  there is no function %.*s\n", static_cast<int>(name.size()), name.data());
    }
    has_named_them = true;

    World& world = engine->world;
    Stopwatch steps;
    steps.on = world.collision_time.on = with_times;
    Times times;
    world.start();
    int room = -1;
    for (int64_t step = 0; step < wanted.steps && !world.ended(); step++) {
        input.begin_step(step);
        clock.begin_step(0);
        const bool has_picture = [&] {
            const Stopwatch::Lap lap(steps);
            return world.step();
        }();
        if (with_times) times.add(world, steps.take());
        if (world.room.number != room) engine->memory.collect();
        room = world.room.number;
        mixer.advance(1 / clock.speed());
        if (has_picture && !world.ended()) engine->picture.draw(clock.microseconds());
    }
    world.stop();
    times.print();
    engine->picture.stop();
    drawing.stop();
    input.stop();
    return true;
}

// --- Comparing -------------------------------------------------------------------------------------------------------

std::string shortened(const std::string& line, size_t around) {
    const size_t from = around > 60 ? around - 60 : 0;
    return (from ? "… " : "") + line.substr(from, 200);
}

// The number of lines that differ.
size_t compare(const std::string& what, const Lines& expected, Lines got, bool open_end) {
    if (open_end && got.size() > expected.size()) got.resize(expected.size());
    size_t different = 0;
    for (size_t n = 0; n < std::max(expected.size(), got.size()); n++) {
        const std::string nothing = "nothing", &theirs = n < expected.size() ? expected[n] : nothing, &ours = n < got.size() ? got[n] : nothing;
        if (theirs == ours || ++different > kMostShown) continue;
        const size_t at = static_cast<size_t>(std::mismatch(theirs.begin(), theirs.end(), ours.begin(), ours.end()).first - theirs.begin());
        printf("    line %zu: %s\n        ours: %s\n", n + 1, shortened(theirs, at).c_str(), shortened(ours, at).c_str());
    }
    printf("  %s: %zu of %zu lines equal\n", what.c_str(), expected.size() - std::min(different, expected.size()), expected.size());
    return different;
}

Lines marked(const std::string& log, const Lines& marks) {
    Lines found;
    for (const std::string& line : lines_of(log)) {
        size_t first = std::string::npos;
        for (const std::string& mark : marks) first = std::min(first, line.find(mark));
        if (first != std::string::npos) found.push_back(line.substr(first));
    }
    return found;
}

}  // namespace

int main(int count, char** arguments) {
    Lines wanted(arguments + 1, arguments + count);
    const auto has = [&](const char* option) {
        const auto found = std::find(wanted.begin(), wanted.end(), option);
        if (found == wanted.end()) return false;
        wanted.erase(found);
        return true;
    };
    with_times = has("--time");
    if (has("--interpret")) scripts = nullptr;
    if (wanted.size() < 2) {
        printf("test_world_stage REFERENCE FOLDER [CASE …] [--time] [--interpret]\n");
        return 2;
    }
    const std::string reference = wanted[0];
    const fs::path cases = fs::path(reference) / "cases", folder = wanted[1];
    wanted.erase(wanted.begin(), wanted.begin() + 2);
    if (wanted.empty()) wanted = {"lists", "probe", "trace"};
    const auto is_case = [&](const std::string& name) { return fs::exists(cases / name / "case.json"); };
    Lines names;
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator(cases)) {
        if (entry.path().filename() != "case.json") continue;
        const std::string name = entry.path().parent_path().lexically_relative(cases).generic_string();
        if (std::any_of(wanted.begin(), wanted.end(), [&](const std::string& begin) { return begin == name || (!is_case(begin) && name.compare(0, begin.size(), begin) == 0); })) {
            names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end());

    size_t bad = 0;
    for (const std::string& name : names) {
        Case wanted_case;
        if (!read_case(cases, name, wanted_case)) {
            printf("%s cannot be read\n", name.c_str());
            bad++;
            continue;
        }
        const fs::path saves = folder / name;
        fs::remove_all(saves);
        fs::create_directories(saves);
        if (fs::exists(cases / name / "given")) fs::copy(cases / name / "given", saves, fs::copy_options::recursive);
        messages.clear();
        printf("%s\n", name.c_str());
        size_t different = run(reference, saves.string(), wanted_case) ? 0 : 1;
        if (!messages.empty()) std::ofstream(saves / "messages.txt") << messages;
        for (const fs::directory_entry& entry : fs::directory_iterator(cases / name / "expected")) {
            const std::string what = entry.path().filename().string(), kind = entry.path().extension().string();
            if (kind == ".png" || kind == ".rgba") continue;
            const Lines expected = lines_of(read_all(entry.path()));
            const Lines got = what == "log.txt" ? marked(messages, wanted_case.marks) : lines_of(read_all(saves / what));
            different += compare(what, expected, got, wanted_case.open_end);
        }
        if (different && !wanted_case.known.empty()) printf("  known: %s\n", wanted_case.known.c_str());
        else if (different) bad++;
        fflush(stdout);
    }
    printf("%zu of %zu cases are as they should be\n", names.size() - bad, names.size());
    return bad > 0;
}
