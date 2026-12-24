// Runs the parts of our test script that need neither a world nor a picture with the functions of the library, and compares the
// files that they write with those that GameMaker's player wrote, byte by byte. Then it tries what no recording has.
//
//     test_library_data REFERENCE FOLDER           the reference folder, and an empty folder to write to
//     test_library_data REFERENCE FOLDER PART      one part, and prints every line that differs
#include <ctime>

#include "core/base64.h"
#include "core/zip.h"
#include "library/hash.h"
#include "script/convert.h"
#include "tests/library_engine.h"

using namespace beyond;

namespace {

struct Part {
    const char* name;   // below `cases`
    const char* probe;  // nullptr: Battery("battery.txt", number), otherwise Probe(probe, "out.txt", number)
    int number;
    const char* without;  // words of labels whose lines need functions of the world, or cannot be the same
};
const Part parts[] = {
    {"language/random", nullptr, 0, ""},
    {"language/math", nullptr, 1, ""},
    {"language/strings", nullptr, 2, ""},
    {"language/arrays", nullptr, 3, ""},
    {"language/json", nullptr, 4, "order again"},  // GameMaker has an order of its own for the names of a struct
    {"language/buffers", nullptr, 5, "compress"},  // ours is two bytes shorter than zlib's. Unpacked they are the same
    {"language/shuffle", nullptr, 8, ""},
    {"language/mixed", nullptr, 9, ""},
    {"language/less", nullptr, 10, ""},
    {"language/undefinedless", nullptr, 11, ""},
    {"language/mixedtwo", nullptr, 12, ""},
    {"language/instances", nullptr, 7, ""},  // of the world
    {"language/noreturn", nullptr, 13, ""},
    {"probe/w0", "rules", 0, ""},
    {"probe/w1", "rules", 1, ""},
    {"probe/w2", "rules", 2, ""},
};

std::string text_of(const std::vector<uint8_t>& bytes) { return {bytes.begin(), bytes.end()}; }

// The label of a line, "color = …", between spaces.
std::string label(std::string_view line) { return " " + std::string(line.substr(0, line.find(" = "))) + " "; }
bool has_word(std::string_view line, std::string_view words) {
    while (!words.empty()) {
        const size_t end = std::min(words.find(' '), words.size());
        if (label(line).find(" " + std::string(words.substr(0, end)) + " ") != std::string::npos) return true;
        words.remove_prefix(std::min(end + 1, words.size()));
    }
    return false;
}
std::vector<std::string> lines(const std::string& text) {
    std::vector<std::string> found;
    for (size_t place = 0; place < text.size();) {
        const size_t end = std::min(text.find('\n', place), text.size() - 1);
        found.push_back(text.substr(place, end + 1 - place));  // with its end
        place = end + 1;
    }
    return found;
}

void report(Scripts& scripts, const std::string& where) {
    if (!scripts.failed()) return;
    std::string text = where + ": " + scripts.error().message;
    for (const std::string& function : scripts.error().trace) text += "\n    in " + function;
    check(false, text);
    scripts.clear_error();
}

// The time that this program has worked, in milliseconds. Other programs disturb it less than the time on the wall.
double worked() { return static_cast<double>(std::clock()) * 1000 / CLOCKS_PER_SEC; }

// Runs the start codes like the world does, then what the first room of the game does: it reads the game's data. Says how long
// both take.
void start(TestEngine& test) {
    Engine& engine = *test.engine;
    const double before = worked();
    for (const int code : engine.game.start_codes) {
        engine.scripts.run(code);
        report(engine.scripts, std::string(engine.game.codes[static_cast<size_t>(code)].name));
    }
    const double between = worked();
    test.call("INIT");
    printf("%zu start codes in %.1f ms, INIT in %.1f ms\n", engine.game.start_codes.size(), between - before, worked() - between);
}

void compare_parts(TestEngine& test, const std::string& reference, const char* wanted) {
    Engine& engine = *test.engine;
    Scripts& scripts = engine.scripts;

    // The object whose Create event has the test script, on the only layer of a room.
    Game::Room room;
    room.layers.resize(1);
    engine.world.layers.open(room);
    const int object = test.call("asset_get_index", {"oNovaStage"}).reference().number;
    Instance& stage = engine.world.create(object, 0, 0, *engine.world.layers.all().front());

    for (const Part& part : parts) {
        const std::string name = part.name, file = part.probe ? "out.txt" : "battery.txt";
        if (wanted && name.find(wanted) == name.npos) continue;
        engine.random.seed(7);
        if (part.probe) scripts.call(stage.get("Probe"), &stage, &stage, {part.probe, file, part.number});
        else scripts.call(stage.get("Battery"), &stage, &stage, {file, part.number});
        report(scripts, name);

        std::vector<uint8_t> our_bytes, their_bytes;
        check(test.files.read(file, our_bytes), name + " has written nothing");
        read_file(reference + "/cases/" + name + "/expected/" + file, their_bytes);
        const std::vector<std::string> ours = lines(text_of(our_bytes)), theirs = lines(text_of(their_bytes));
        size_t same = 0, compared = 0;
        for (size_t n = 0; n < std::max(ours.size(), theirs.size()); n++) {
            const std::string our = n < ours.size() ? ours[n] : "(nothing)\n", their = n < theirs.size() ? theirs[n] : "(nothing)\n";
            if (has_word(their, part.without)) continue;
            compared++;
            if (our == their) same++;
            else if (wanted) printf("- %s+ %s", their.c_str(), our.c_str());
        }
        printf("%-24s %zu of %zu lines are the same\n", part.name, same, compared);
        check(same == compared && compared > 0, name + " differs");
    }
}

// A method runs for its owner with method_call, and for whoever calls it with the other two.
void compare_callers(TestEngine& test) {
    Engine& engine = *test.engine;
    const int object = test.call("asset_get_index", {"oNovaStage"}).reference().number;
    Layer& layer = *engine.world.layers.all().front();
    Instance &owner = engine.world.create(object, 0, 0, layer), &caller = engine.world.create(object, 0, 0, layer);
    const Value method = engine.memory.make_method(&owner, engine.scripts.find_function("motion_set"));
    const Ref<Array> all = engine.memory.make_array();
    all->values = {90, 0, 3};
    struct {
        const char* name;
        std::vector<Value> arguments;
        float owner, caller;
    } const tries[] = {
        {"method_call", {method, all, 1}, 3, 0},
        {"script_execute_ext", {method, all, 1}, 0, 3},
        {"script_execute_ext", {method, all, 1, 2}, 0, 3},
        {"script_execute_ext", {method, all, -2, 2}, 0, 3},
        {"script_execute_ext", {method, all, 0, 2}, 0, 0},
        {"script_execute", {method, 0, 3}, 0, 3},
    };
    for (const auto& one : tries) {
        owner.motion = caller.motion = {};
        const Value function = Value::reference(Thing::kScript, engine.scripts.find_function(one.name));
        engine.scripts.call(function, &caller, &caller, one.arguments.data(), static_cast<int>(one.arguments.size()));
        report(engine.scripts, one.name);
        check_same(owner.motion.speed, one.owner, std::string(one.name) + ": the speed of the owner");
        check_same(caller.motion.speed, one.caller, std::string(one.name) + ": the speed of the caller");
    }
    test.call("script_execute_ext", {-5, all}, true);
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) return printf("test_library_data REFERENCE FOLDER [PART]\n"), 2;
    {
        TestEngine game;  // as the players have it
        if (!game.open(arguments[1], arguments[2])) return 1;
        start(game);
    }
    TestEngine test;
    if (!test.open(arguments[1], arguments[2], "oracle.droid")) return 1;
    start(test);
    compare_parts(test, arguments[1], count > 3 ? arguments[3] : nullptr);
    compare_callers(test);
    return result();
}
