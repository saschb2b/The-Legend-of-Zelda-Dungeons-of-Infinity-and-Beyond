// Runs the start codes of the game and the parts of our test script that try the language, and compares with what GameMaker's
// player wrote.
//
//   test_script_battery REFERENCE           all parts below
//   test_script_battery REFERENCE PART      one part, and prints every line that differs
#include <string>

#include "tests/files.h"
#include "tests/script_library.h"

using namespace beyond;

namespace {

struct Part {
    const char* name;      // below `cases`
    const char* probe;     // nullptr: Battery("battery.txt", number), otherwise Probe(probe, "out.txt", number)
    int number;
    const char* without;   // words of labels whose lines need functions that others write, or cannot be the same
};
const Part parts[] = {
    {"language/less", nullptr, 10, ""},
    {"language/undefinedless", nullptr, 11, ""},
    {"language/mixed", nullptr, 9, ""},
    {"language/mixedtwo", nullptr, 12, ""},
    {"language/noreturn", nullptr, 13, ""},
    {"language/arrays", nullptr, 3, "list grid map queue priority"},
    {"language/json", nullptr, 4, "order again"},  // GameMaker has an order of its own for the names of a struct
    {"language/math", nullptr, 1, "sin power trig color rects matrix"},
    {"probe/w0", "rules", 0, "bools"},
    {"probe/w2", "rules", 2, ""},
    {"probe/v0", "vars2", 0, ""},
    {"probe/v1", "vars2", 1, ""},
    {"probe/v2", "vars2", 2, ""},
    {"probe/v8", "vars2", 8, ""},
    {"probe/dead0", "dead", 0, "meeting place position point rectangle circle line list distance"},
    {"probe/dead10", "dead", 10, ""},
    {"probe/dead11", "dead", 11, ""},
    {"probe/dead13", "dead", 13, ""},
    {"probe/dead14", "dead", 14, ""},
    {"probe/dead15", "dead", 15, ""},
    {"probe/dead17", "dead", 17, ""},
    {"probe/dead18", "dead", 18, ""},
    {"probe/dead19", "dead", 19, ""},
};

// Whether the label of a line, "color = …", has one of these words.
bool has_word(std::string_view line, std::string_view words) {
    const std::string label = " " + std::string(line.substr(0, line.find(" = "))) + " ";
    while (!words.empty()) {
        const size_t end = std::min(words.find(' '), words.size());
        if (label.find(" " + std::string(words.substr(0, end)) + " ") != label.npos) return true;
        words.remove_prefix(std::min(end + 1, words.size()));
    }
    return false;
}

std::string text_of_error(const ScriptError& error) {
    std::string text = error.message;
    for (const std::string& function : error.trace) text += "\n    in " + function;
    return text;
}

std::vector<std::string_view> lines(std::string_view text) {
    std::vector<std::string_view> found;
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        found.push_back(line);
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return found;
}

int object_named(const Game& game, std::string_view name) {
    for (size_t n = 0; n < game.objects.size(); n++) {
        if (game.objects[n].name == name) return static_cast<int>(n);
    }
    return -1;
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 2) return printf("what to do is at the top of tests/script_battery.cpp\n"), 2;
    const std::string reference = arguments[1];
    if (!has_file(reference + "/game/oracle.droid")) return printf("no reference here, nothing to compare with\n"), 0;

    Failures failures;
    Game game;
    std::string error;
    if (!load_game(reference + "/game/oracle.droid", game, error)) return printf("wrong: %s\n", error.c_str()), 1;
    Memory memory;
    Engine engine;
    TestInstances instances;
    engine.instances = &instances;
    engine.folder = reference + "/game/";
    instances.game = &game;
    Scripts scripts(memory, engine);
    add_language_functions(scripts);
    scripts.add(stand_in::functions);
    stand_in::add_others(scripts, game);
    scripts.load(game);
    scripts.set_instances(instances);

    for (const int code : game.start_codes) {
        scripts.run(code);
        if (scripts.failed()) failures.check(false, std::string(game.codes[static_cast<size_t>(code)].name) + ": " + text_of_error(scripts.error()));
        scripts.clear_error();
    }

    // What the first instance of the game does.
    const Ref<Instance> first = memory.make_instance(object_named(game, "oInit"));
    scripts.call(Value::reference(Thing::kScript, scripts.find_function("INIT")), first.get(), first.get(), {});
    if (scripts.failed()) failures.check(false, "INIT: " + text_of_error(scripts.error()));
    scripts.clear_error();

    const int stage = object_named(game, "oNovaStage");
    Instance& instance = instances.make(memory, stage);
    for (const auto& event : game.objects[static_cast<size_t>(stage)].events) {
        if (event.kind == 0) scripts.run(event.code, &instance, &instance);
    }
    if (scripts.failed()) failures.check(false, "Create: " + text_of_error(scripts.error()));
    scripts.clear_error();

    for (const Part& part : parts) {
        const std::string name = part.name;
        if (count > 2 && name.find(arguments[2]) == name.npos) continue;
        const auto call = [&](const char* method, std::initializer_list<Value> given) {
            engine.written.clear();
            scripts.call(instance.get(method), &instance, &instance, given);
            if (scripts.failed()) failures.check(false, name + ": " + text_of_error(scripts.error()));
            scripts.clear_error();
        };
        engine.random.seed(7);
        if (std::string_view(part.probe ? part.probe : "") == "dead") {
            call("Probe", {"deadmake", "make.txt", 0});
            instances.bury();
        }
        if (part.probe) call("Probe", {part.probe, "out.txt", part.number});
        else call("Battery", {"battery.txt", part.number});

        const std::vector<uint8_t> file = read_file(reference + "/cases/" + name + "/expected/" + (part.probe ? "out.txt" : "battery.txt"));
        const std::vector<std::string_view> ours = lines(engine.written);
        const std::vector<std::string_view> theirs = lines({reinterpret_cast<const char*>(file.data()), file.size()});
        size_t same = 0, compared = 0;
        for (size_t n = 0; n < std::max(ours.size(), theirs.size()); n++) {
            const std::string_view our = n < ours.size() ? ours[n] : "(nothing)", their = n < theirs.size() ? theirs[n] : "(nothing)";
            if (has_word(their, part.without)) continue;
            compared++;
            if (our == their) same++;
            else if (count > 2) printf("- %.*s\n+ %.*s\n", static_cast<int>(their.size()), their.data(), static_cast<int>(our.size()), our.data());
        }
        printf("%-24s %zu of %zu lines are the same\n", part.name, same, compared);
        failures.check(same == compared, name + " differs");
    }
    if (failures.count > 0) printf("%d mistakes\n", failures.count);
    return failures.count > 0;
}
