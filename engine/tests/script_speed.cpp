// How long the instructions of the interpreter take in the game's own scripts.
//
//   test_script_speed REFERENCE           a table: functions, a new level of the dungeon, and steps of everything in it
//   test_script_speed REFERENCE NAME      which instructions and functions ran in those whose names contain NAME
//
// The world and most of the library are only stand-ins (tests/script_library.h), so nothing collides and nothing is drawn,
// but the scripts run as they do in the game. The time of the stand-ins counts, too.
#include <ctime>
#include <string>

#include "tests/files.h"
#include "tests/script_library.h"

using namespace beyond;

namespace {

// The time that this program has worked, which other programs disturb less than the time on the wall.
double seconds() { return static_cast<double>(std::clock()) / CLOCKS_PER_SEC; }

// How many cycles the processor makes in a second right now. A loop of additions that wait for each other takes one for each.
// The step is a secret of the loop, because some processors add known numbers without a cycle.
double cycles_per_second() {
    double best = 0;
#if defined(__GNUC__)
    for (int round = 0; round < 5; round++) {
        const double start = seconds();
        for (int n = 0, step = 1; n < 2000000; n += step) __asm__ volatile("" : "+r"(n), "+r"(step));
        best = std::max(best, 2000000 / std::max(seconds() - start, 1e-9));
    }
#endif
    return best;
}

// How much memory this program holds in MB. 0 where Linux does not say it.
double memory_in_use() {
    long pages = 0;
    if (FILE* file = fopen("/proc/self/statm", "r")) {
        if (fscanf(file, "%*d %ld", &pages) != 1) pages = 0;
        fclose(file);
    }
    return static_cast<double>(pages) * 4096 / 1e6;
}

// Enough of the game to be in the dungeon.
class Dungeon {
public:
    Dungeon(Scripts& scripts, const Game& game) : scripts_(scripts), game_(game), instances_(*scripts.engine.instances) {}

    // What the first rooms do before, as far as it matters.
    void start() {
        call("INIT", {});
        call("LinkSprites_Load", {});
        Struct& globals = scripts_.globals();
        for (const char* name : {"UserIndex", "MusicVol", "SFXVol", "AltTabPause", "StairPause", "HUDFont", "HUDFont2", "FontNumbers", "LinkCharacterIndex"}) globals.set(name, 0);
        for (const char* name : {"Gore", "GlobalLighting"}) globals.set(name, true);
        globals.set("Continue", false);
        globals.set("LinkCharacterPal", scripts_.memory.make_array(20));
        report("the start");
        // The menu makes the player's settings. Then it misses the other instances of its room.
        for (size_t n = 0; n < game_.objects.size(); n++) {
            if (game_.objects[n].name == "oMenu") stand_in::run_event(scripts_, stand_in::make_instance(scripts_, static_cast<int>(n), 0, 0), static_cast<int>(n), 0, 0);
        }
        scripts_.clear_error();
        scripts_.call(*globals.find("NovaResetChallenges"), nullptr, nullptr, {});
        report("the menu");
    }
    // Makes a new dungeon, the same each time.
    void enter() {
        instances_.clear();
        scripts_.engine.random.seed(1);
        for (const Game::Room& room : game_.rooms) {
            if (room.name == "Room_Dungeon") scripts_.run(room.code);
        }
        report("the room");
    }
    void step() {
        everyone(3, 1);
        for (Instance* instance : stand_in::instances_of(instances_, kAll)) {
            for (int n = 0; n < 12; n++) {
                if (instance->alarm[n] > 0 && --instance->alarm[n] == 0) stand_in::run_event(scripts_, *instance, instance->object, 2, n);
            }
        }
        everyone(3, 0);
        everyone(3, 2);
        everyone(8, 0);
        report("the step");
    }
    void call(const char* name, std::initializer_list<Value> given) {
        scripts_.call(Value::reference(Thing::kScript, scripts_.find_function(name)), nullptr, nullptr, given);
        report(name);
    }

private:
    // One event for every instance that has it, then those that were destroyed go.
    void everyone(int kind, int number) {
        for (Instance* instance : stand_in::instances_of(instances_, kAll)) {
            if (instance->active) stand_in::run_event(scripts_, *instance, instance->object, kind, number);
        }
        instances_.bury();
    }
    void report(const char* what) {
        if (!scripts_.failed()) return;
        printf("%s: %s\n", what, scripts_.error().message.c_str());
        for (const std::string& function : scripts_.error().trace) printf("    in %s\n", function.c_str());
        scripts_.clear_error();
    }

    Scripts& scripts_;
    const Game& game_;
    TestInstances& instances_;
};

// Runs something again and again and prints what an instruction takes.
class Speed {
public:
    Speed(Scripts& scripts, const char* wanted) : scripts_(scripts), wanted_(wanted ? wanted : "") {}

    template <typename Run>
    void measure(const std::string& name, Run&& run) {
        if (name.find(wanted_) == name.npos) return;
        run();
        scripts_.count(true);
        run();
        const uint64_t count = scripts_.counted();
        if (!wanted_.empty()) printf("%s\n%s\n", name.c_str(), scripts_.counts().c_str());
        scripts_.count(false);
        double best = 1e9;
        for (int round = 0; round < (wanted_.empty() ? 7 : 60); round++) {  // longer for a profiler
            const int times = static_cast<int>(3000000 / std::max<uint64_t>(count, 1)) + 1;
            const double start = seconds();
            for (int n = 0; n < times; n++) run();
            best = std::min(best, (seconds() - start) / times);
        }
        const double each = best / static_cast<double>(std::max<uint64_t>(count, 1));
        printf("%-34s %9llu instructions, %9.2f us, %5.2f ns or %5.1f cycles each\n", name.c_str(), static_cast<unsigned long long>(count), best * 1e6, each * 1e9,
               each * cycles_per_second());
    }

private:
    Scripts& scripts_;
    std::string wanted_;
};

}  // namespace

int main(int count, char** arguments) {
    if (count < 2) return printf("what to do is at the top of tests/script_speed.cpp\n"), 2;
    const std::string reference = arguments[1];
    if (!has_file(reference + "/game/oracle.droid")) return printf("no reference here\n"), 0;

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

    const double start = seconds(), used = memory_in_use();
    for (const int code : game.start_codes) scripts.run(code);
    Dungeon dungeon(scripts, game);
    dungeon.start();
    memory.settle();
    printf("the start took %.2f s and %.0f MB for %zu containers\n", seconds() - start, memory_in_use() - used, memory.count());

    Speed speed(scripts, count > 2 ? arguments[2] : nullptr);
    for (const char* name : {"Inventory_CalculateSlotIndexes", "Items_InitData", "Inventory_InitData", "Enemies_InitData"}) {
        speed.measure(name, [&] { dungeon.call(name, {}); });
    }
    speed.measure("a new dungeon", [&] { dungeon.enter(); });
    dungeon.enter();
    for (int n = 0; n < 100; n++) dungeon.step();
    speed.measure("a step in the dungeon", [&] { dungeon.step(); });
    return 0;
}
