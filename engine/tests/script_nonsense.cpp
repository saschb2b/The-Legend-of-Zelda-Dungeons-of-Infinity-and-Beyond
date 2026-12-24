// Runs all code of the game with values that make no sense, while the functions around it do their worst: they give anything,
// fail, write and remove variables, exchange instances, run other scripts and collect. Afterwards everything must have been
// let go of exactly once. This is the test for changes of the translator, the interpreter and the memory, and it finds most
// with -DBEYOND_CHECKS=ON.
//
//   test_script_nonsense REFERENCE [SEED]      another SEED throws other dice
//   test_script_nonsense REFERENCE SEED CODE   only one piece of code, by its number in Game::codes
//
// test_native_nonsense is the same for the scripts as C++ code. They have to be those of oracle.droid. With those of `game/`, give it a
// REFERENCE whose game/oracle.droid is the original game file, with our additions beside it as beyond.pack.
#include <algorithm>
#include <cmath>
#include <csignal>
#include <iterator>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(__linux__)
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "data/additions.h"
#include "library/language.cpp"
#include "script/program.h"
#include "script/rules.h"
#include "script/scripts.h"
#include "tests/files.h"
#ifdef BEYOND_SCRIPTS
#include "core/random.h"
#include "library/data.h"
#include "script/native_code.h"
#include "world/lists.h"
#endif

using namespace beyond;

namespace {

// Only three sorts of objects, so that each of them has instances most of the time.
class World final : public Instances {
public:
    static bool is_a(const Instance& instance, int object) { return instance.active && (object == kAll || instance.object % 3 == object % 3); }
    Instance* first(int object) override {
        for (const Ref<Instance>& instance : all) {
            if (is_a(*instance, object)) return instance.get();
        }
        return nullptr;
    }
    void list(int object, std::vector<Instance*>& into) override {
        for (const Ref<Instance>& instance : all) {
            if (is_a(*instance, object)) into.push_back(instance.get());
        }
    }
    std::vector<Ref<Instance>> all;
};

}  // namespace

// What a function of the library may do. The C++ code relies on it: only while those run that change variables it keeps values that belong
// to others.
enum Effect : uint8_t { kLooks, kChanges, kRuns };

// What the game expects in a variable: it reads an element of it, an element of an element, or a variable of it.
enum Use : uint8_t { kHoldsArray = 1, kHoldsArrays = 2, kHoldsOwner = 4 };

namespace beyond {
struct Engine {
    TestDice dice;
    World world;
    size_t oddness = 100;          // so many of a hundred values make no sense at all. With fewer the scripts get further
    std::vector<Name> used;        // the variables that the running piece of code uses
    std::map<Name, uint8_t> uses;  // of all variables
    std::vector<Value> things;     // arrays and structs that come up again and again
    int calls_left = 0;
    std::map<std::string, Effect> effects;  // of the library's functions, if they are known
#ifdef BEYOND_SCRIPTS  // what the short ways of compiler/direct.h look at
    Data data;
    Lists lists;
    Random random;
    explicit Engine(const Game& game) : lists(game) {}
#else
    explicit Engine(const Game&) {}
#endif
    template <typename List>
    auto& one_of(List& list) { return list[dice.below(std::size(list))]; }
};
}  // namespace beyond

namespace {

Value something_simple(Engine& engine) {
    static const double numbers[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 16, 100, 320, -1, 0.5, 0.25};
    static const char* const texts[] = {"", "abc", "12", "sLink", "true", "a,b,c", "x", "hp"};
    const int instance = kFirstInstance + 1 + static_cast<int>(engine.dice.below(5));
    switch (engine.dice.below(16)) {
        case 0: return engine.dice.below(2) == 0;
        case 1: return engine.one_of(texts);
        case 2: return Value::int64(static_cast<int64_t>(engine.dice.below(10)) - 2);
        case 3: return Value::reference(Thing::kInstance, instance);
        case 4: return instance;
        default: return engine.one_of(numbers);
    }
}

// One of the game or of the library, by itself or bound to an instance.
Value any_function(Scripts& scripts) {
    Engine& engine = scripts.engine;
    int function;
    do function = static_cast<int>(engine.dice.below(4000)) + (engine.dice.below(3) == 0 ? 0 : kFirstScript);
    while (scripts.function_name(function).empty());
    if (engine.dice.below(2) == 0) return Value::reference(Thing::kScript, function);
    return scripts.memory.make_method(engine.dice.below(2) == 0 ? Value(engine.one_of(engine.world.all)) : Value(), function);
}

Ref<Array> any_array(Scripts& scripts, int depth = 1) {
    Engine& engine = scripts.engine;
    Ref<Array> array = scripts.memory.make_array();
    for (size_t n = engine.dice.below(12) + 1; n > 0; n--) array->values.push_back(depth > 1 ? any_array(scripts, depth - 1) : something_simple(engine));
    if (!engine.things.empty() && engine.dice.below(4) == 0) array->values[0] = engine.one_of(engine.things);
    return array;
}

// What a variable could hold in the game.
Value something_fitting(Scripts& scripts, Name name) {
    Engine& engine = scripts.engine;
    const auto use = engine.uses.find(name);
    if (use == engine.uses.end()) return something_simple(engine);
    if (use->second & kHoldsOwner) return engine.one_of(engine.world.all);
    return any_array(scripts, use->second & kHoldsArrays ? 2 : 1);
}

Value anything(Scripts& scripts) {
    Engine& engine = scripts.engine;
    if (engine.dice.below(100) >= engine.oddness) return something_simple(engine);
    static const double odd_numbers[] = {NAN, INFINITY, -INFINITY, 1e300, -0.0, 4294967296.0, -4, -5, -3, -2};
    const auto remember = [&](const Value& thing) {
        if (engine.things.size() < 40) engine.things.push_back(thing);
        return thing;
    };
    switch (engine.dice.below(24)) {
        case 0:
        case 1: return remember(any_array(scripts));
        case 2: {
            const Ref<Struct> made = scripts.memory.make_struct();
            for (const Name name : engine.used) {
                if (engine.dice.below(2) == 0) made->set(name, something_simple(engine));
            }
            return remember(made);
        }
        case 3: return engine.things.empty() ? Value() : engine.one_of(engine.things);
        case 4:
        case 5: return engine.one_of(engine.world.all);
        case 6: return any_function(scripts);
        case 7: return Value();
        case 8: return engine.one_of(odd_numbers);
        default: return something_simple(engine);
    }
}

// Gives new values to the variables that the running code uses.
void write_variables(Scripts& scripts, Struct& owner) {
    Engine& engine = scripts.engine;
    for (const Name name : engine.used) scripts.write(owner, name, engine.dice.below(100) < engine.oddness ? anything(scripts) : something_fitting(scripts, name));
}

void exchange_instance(Scripts& scripts) {
    World& world = scripts.engine.world;
    Ref<Instance>& place = scripts.engine.one_of(world.all);
    const int id = place ? place->id : 0;
    world.remove(*place);
    place = scripts.memory.make_instance(static_cast<int>(scripts.engine.dice.below(300)));
    place->id = id;
    world.add(*place);
    world.version++;
    write_variables(scripts, *place);
}

// Does everything that a function with such an effect may do, and gives anything.
Value do_worst(Call& call, Effect effect) {
    Engine& engine = call.engine();
    Scripts& scripts = call.scripts();
    if (--engine.calls_left < 0) {
        call.fail("enough");
        return anything(scripts);
    }
    Struct* const owners[] = {call.self, &scripts.globals(), call.self, &scripts.globals(), engine.one_of(engine.world.all).get()};
    Struct& somebody = *engine.one_of(owners);
    size_t what = engine.dice.below(20);
    if (effect < kRuns && ((what >= 2 && what <= 5) || what == 12)) what = 6;
    if (effect < kChanges && what >= 6 && what <= 11) what = 19;
    switch (what) {
        case 0: call.fail("bad luck"); return anything(scripts);
        case 1: return call[0];
        case 2:
        case 3:
        case 4: return call.run(any_function(scripts), {anything(scripts), something_simple(engine)});
        case 5: scripts.run(static_cast<int>(engine.dice.below(3000)), engine.one_of(engine.world.all).get(), call.self); break;
        case 6:
        case 7:
        case 8:
        case 9: write_variables(scripts, somebody); break;
        case 10:
            for (const Name name : engine.used) {
                if (engine.dice.below(100) < engine.oddness) somebody.remove(name);
            }
            break;
        case 11:
            for (const Value& thing : engine.things) {
                if (thing.array()) thing.array()->values.resize(engine.dice.below(4), Value(0)), thing.array()->values.shrink_to_fit();
                if (thing.structure()) thing.structure()->clear();
            }
            break;
        case 12: exchange_instance(scripts); break;
        case 13: engine.one_of(engine.world.all)->active = engine.dice.below(3) > 0; engine.world.version++; break;
        case 14: engine.dice.below(2) == 0 ? scripts.memory.collect() : scripts.memory.collect_everything(); break;
        case 15: call.text(0); break;
        default: break;
    }
    if (call.failed()) return {};
    for (int i = 0; i < call.count(); i++) (void)to_text(call[i]);  // looks at all that is in them
    return anything(scripts);
}

// Stands in for every function of the library that is not there.
Value do_your_worst(Call& call) {
    const std::map<std::string, Effect>& effects = call.engine().effects;
    const auto known = effects.find(call.name());
    return do_worst(call, known != effects.end() ? known->second : effects.empty() ? kRuns : kLooks);
}

// For GameMaker's own variables. Scripts keep values that belong to others while they read one, so nothing may change then.
Value read_worst(Call& call) { return do_worst(call, kLooks); }
void write_worst(Call& call) { do_your_worst(call); }

class Trial {
public:
    explicit Trial(const Game& game) : game_(game), engine_(game), scripts_(memory_, engine_) {
        add_language_functions(scripts_);
        for (const Game::Function& function : game.functions) {
            const Function stand_in = {function.name.data(), 0, kAnyNumber, do_your_worst};
            const bool is_ours = function.name.substr(0, 11) != "gml_Script_" && function.name.substr(0, 2) != "@@";
            if (is_ours && scripts_.find_function(function.name) < 0) scripts_.add(&stand_in, 1);
        }
        for (const Game::Variable& variable : game.variables) {
            const Variable stand_in = {variable.name.data(), read_worst, write_worst};
            const Name name = memory_.names.number(variable.name);
            if (is_own(variable) && !scripts_.own_variables.find(name)) scripts_.own_variables.add(&stand_in, 1);
        }
#ifdef BEYOND_SCRIPTS
        read_effects();
        for (const char* const name : game_scripts.library) {  // newer scripts need more than the game file
            const Function stand_in = {name, 0, kAnyNumber, do_your_worst};
            if (scripts_.find_function(name) < 0) scripts_.add(&stand_in, 1);
        }
        for (const char* const name : game_scripts.own) {
            const Variable stand_in = {name, read_worst, write_worst};
            if (!scripts_.own_variables.find(memory_.names.number(name))) scripts_.own_variables.add(&stand_in, 1);
        }
        static NativeCode code = game_scripts;
        code.start = [](Engine& engine) {
            native::now.data = &engine.data;
            native::now.lists = &engine.lists;
            native::now.random = &engine.random;
        };
        scripts_.set_native(code);
        for (int n = 0; n < 9; n++) {  // most numbers that a script comes up with are a list or a grid
            engine_.data.lists[engine_.data.lists.add()].values = {1, "two", 3};
            engine_.data.grids[engine_.data.grids.add()].resize(3, 3);
        }
#endif
        scripts_.load(game);
        native::now.rules->nobody(), native::now.rules->nothing();  // otherwise they are made when they are needed
        scripts_.set_instances(engine_.world);
        scripts_.translate_all();  // so that all structs of static variables are there
        for (size_t n = 0; n < game.scripts.size(); n++) functions_[game.scripts[n].code] = kFirstScript + static_cast<int>(n);
        for (size_t code = 0; code < game.codes.size(); code++) {
            for_each_variable(static_cast<int>(code), [&](Name name, uint8_t use) {
                if (use != 0) engine_.uses[name] |= use;
            });
        }

        // Everybody has every variable, so that the scripts get far.
        for (int n = 1; n <= 5; n++) {
            engine_.world.all.push_back(memory_.make_instance(static_cast<int>(engine_.dice.below(300))));
            engine_.world.all.back()->id = kFirstInstance + n;
            engine_.world.add(*engine_.world.all.back());
        }
        for (const Game::Variable& variable : game.variables) {
            const Name name = memory_.names.number(variable.name);
            if (variable.scope == kGlobal) scripts_.globals().set(name, something_fitting(scripts_, name));
            if (variable.scope != kSelf || is_own(variable)) continue;
            for (const Ref<Instance>& instance : engine_.world.all) instance->set(name, something_fitting(scripts_, name));
        }
    }

    // Those of the game file, then the functions that only the C++ code has.
    int count() const {
        int own = 0;
        while (!scripts_.function_name(kFirstOwnFunction + own).empty()) own++;
        return codes() + own;
    }
    std::string_view name(int code) const { return code < codes() ? game_.codes[static_cast<size_t>(code)].name : scripts_.function_name(kFirstOwnFunction + code - codes()); }

    // False if something was lost or let go of twice.
    bool run(int first, int behind, uint32_t seed) {
        for (uint32_t round = 0; round < 3; round++) {
            for (int code = first; code < behind; code++) {
                if (!run(code, seed * 10 + round)) return false;
            }
        }
        return true;
    }

private:
#ifdef BEYOND_SCRIPTS
    // From compiler/library.txt, where every group begins with a line like "runs U: instance_destroy/0-2* …".
    void read_effects() {
        std::vector<uint8_t> text = read_file(BEYOND_LIBRARY_LIST);
        std::string word, last;
        Effect effect = kLooks;
        for (const uint8_t letter : text) {
            if (letter > ' ') word += static_cast<char>(letter);
            else if (!word.empty()) {
                if (word.back() == ':') effect = last == "runs" ? kRuns : last == "changes" ? kChanges : kLooks;
                if (word.find('/') != word.npos) engine_.effects[word.substr(0, word.find('/'))] = effect;
                last = std::exchange(word, "");
            }
        }
    }
#endif
    int codes() const { return static_cast<int>(game_.codes.size()); }

    bool run(int code, uint32_t seed) {
        engine_.dice.state = (static_cast<uint32_t>(code) * 1000 + seed) * 2654435761u | 1;
        engine_.used.clear();
        if (code < codes()) {
            for_each_variable(code, [&](Name name, uint8_t) { engine_.used.push_back(name); });
        } else {
            for (int n = 0; n < 30; n++) engine_.used.push_back(std::next(engine_.uses.begin(), static_cast<ptrdiff_t>(engine_.dice.below(engine_.uses.size())))->first);
        }
        engine_.calls_left = 400;
        static const size_t oddness[] = {1, 10, 100};
        engine_.oddness = engine_.one_of(oddness);
        Instance& self = *engine_.world.all[0];
        write_variables(scripts_, self);
        write_variables(scripts_, *engine_.world.all[1]);
        write_variables(scripts_, scripts_.globals());
        std::vector<Value> arguments(engine_.dice.below(8));
        for (Value& argument : arguments) argument = anything(scripts_);
        scripts_.count(engine_.dice.below(2) == 0);

        engine_.things.clear();
        const size_t held = memory_.held_from_outside();
        const auto found = functions_.find(code);
        const int function = found != functions_.end() ? found->second : code < codes() ? -1 : kFirstOwnFunction + code - codes();
        if (function < 0) scripts_.run(code, &self, engine_.world.all[1].get());
        else scripts_.call(Value::reference(Thing::kScript, function), &self, engine_.world.all[1].get(), arguments.data(), static_cast<int>(arguments.size()));
        engine_.things.clear();
        scripts_.clear_error();
        for (int n = 0; n < Rules::kParkingPlaces; n++) native::now.rules->park({});
        return memory_.held_from_outside() == held;
    }

    static bool is_own(const Game::Variable& variable) { return variable.scope == kSelf && variable.id == -6; }

    // Calls visit(name, use) for each place in a piece of code that names a variable of the scripts.
    template <typename Visit>
    void for_each_variable(int code, Visit&& visit) {
        const Game::Code& piece = game_.codes[static_cast<size_t>(code)];
        for (uint32_t at = 0; at < piece.size; at += 4) {
            const int number = game_.variable_at(piece.start + at);
            if (number < 0) continue;
            const Game::Variable& variable = game_.variables[static_cast<size_t>(number)];
            if (variable.scope != kGlobal && (variable.scope != kSelf || is_own(variable))) continue;
            // The forms of docs/LANGUAGE.md. The owner of what comes next is often loaded right before `pushi.e -9`.
            const uint32_t form = piece.bytecode.u32(at + 4) >> 24;
            const bool is_owner = form == 0xA0 && piece.bytecode.u32(at + 8) == 0x840FFFF7;
            visit(memory_.names.number(variable.name), form == 0x00 ? kHoldsArray : form == 0x10 || form == 0x90 ? kHoldsArrays : is_owner ? kHoldsOwner : 0);
        }
    }

    const Game& game_;
    Memory memory_;
    Engine engine_;
    Scripts scripts_;
    std::unordered_map<int, int> functions_;  // for each code that is one
};

}  // namespace

int main(int count, char** arguments) {
    if (count < 2) return printf("what to do is at the top of tests/script_nonsense.cpp\n"), 2;
    const std::string path = std::string(arguments[1]) + "/game/oracle.droid";
    if (!has_file(path)) return printf("no reference here, nothing to run\n"), 0;
    Game game;
    std::string error;
    if (!load_game(path, game, error)) return printf("wrong: %s\n", error.c_str()), 1;
    const std::string pack = std::string(arguments[1]) + "/game/beyond.pack";
    if (has_file(pack) && !has_additions(game) && !add_additions(read_file(pack), game, error)) return printf("wrong: %s\n", error.c_str()), 1;
#ifdef BEYOND_SCRIPTS
    if (!join(game_scripts, game, error)) return printf("wrong: %s\n", error.c_str()), 1;
#endif
    const uint32_t seed = count > 2 ? static_cast<uint32_t>(atoi(arguments[2])) : 1;
    Trial trial(game);
    if (count > 3) {
        const int code = atoi(arguments[3]);
        const bool good = trial.run(code, code + 1, seed);
        return printf(good ? "nothing is lost\n" : "wrong: something is lost, or was let go of twice\n"), good ? 0 : 1;
    }

#if defined(__linux__)
    // Each group of codes runs in a process of its own, because some never end with such values, and to go on after a crash.
    Failures failures;
    int endless = 0;
    const auto has_no_end = [](int status) { return WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM; };
    const auto run = [&](int first, int behind, unsigned seconds) {
        fflush(stdout);
        const pid_t child = fork();
        if (child == 0) {
            alarm(seconds);
            _exit(trial.run(first, behind, seed) ? 0 : 1);
        }
        int status = 0;
        waitpid(child, &status, 0);
        return status;
    };
    const int all = trial.count();
    for (int first = 0; first < all; first += 20) {
        const int behind = std::min(first + 20, all);
        const int together = run(first, behind, 10);
        if (together == 0) continue;
        bool found = has_no_end(together);
        for (int code = first; code < behind; code++) {
            const int status = run(code, code + 1, 5);
            const std::string name = std::to_string(code) + " " + std::string(trial.name(code));
            if (has_no_end(status)) endless++, printf("%s has no end\n", name.c_str());
            else failures.check(status == 0, name + (WIFEXITED(status) && WEXITSTATUS(status) == 1 ? " loses something" : " crashes"));
            found |= status != 0;
        }
        failures.check(found, "the codes from " + std::to_string(first) + " on, but only one after the other");
    }
    printf("%d pieces of code ran, %d of them without an end, %d mistakes\n", all, endless, failures.count);
    return failures.count > 0;
#else
    return printf("this test needs Linux\n"), 0;
#endif
}
