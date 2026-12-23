// Runs all code of the game with values that make no sense, while the functions around it do their worst: they give anything,
// fail, write and remove variables, exchange instances, run other scripts and collect. Afterwards everything must have been
// let go of exactly once. This is the test for changes of the translator, the interpreter and the memory, and it finds most
// with -DBEYOND_CHECKS=ON.
//
//   test_script_nonsense REFERENCE [SEED]      another SEED throws other dice
//   test_script_nonsense REFERENCE SEED CODE   only one piece of code, by its number in Game::codes
#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

#if defined(__linux__)
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "library/language.cpp"
#include "script/scripts.h"
#include "tests/files.h"

using namespace beyond;

namespace {

// Seven sorts of objects, so that each of them has instances now and then.
class World final : public Instances {
public:
    static bool is_a(const Instance& instance, int object) { return instance.active && (object == kAll || instance.object % 7 == object % 7); }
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

namespace beyond {
struct Engine {
    Dice dice;
    World world;
    std::vector<Name> used;     // the variables that the running piece of code uses
    std::vector<Value> things;  // arrays and structs that come up again and again
    int calls_left = 0;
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

Value anything(Scripts& scripts) {
    Engine& engine = scripts.engine;
    static const double odd_numbers[] = {NAN, INFINITY, -INFINITY, 1e300, -0.0, 4294967296.0, -4, -5, -3, -2};
    const auto remember = [&](const Value& thing) {
        if (engine.things.size() < 40) engine.things.push_back(thing);
        return thing;
    };
    switch (engine.dice.below(24)) {
        case 0:
        case 1: {
            const Ref<Array> array = scripts.memory.make_array();
            for (size_t n = engine.dice.below(12) + 1; n > 0; n--) array->values.push_back(something_simple(engine));
            if (!engine.things.empty() && engine.dice.below(4) == 0) array->values[0] = engine.one_of(engine.things);
            return remember(array);
        }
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
    for (const Name name : scripts.engine.used) scripts.write(owner, name, anything(scripts));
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

// Stands in for every function of the library that is not there.
Value do_your_worst(Call& call) {
    Engine& engine = call.engine();
    Scripts& scripts = call.scripts();
    if (--engine.calls_left < 0) {
        call.fail("enough");
        return anything(scripts);
    }
    Struct& somebody = engine.dice.below(3) == 0 ? scripts.globals() : *engine.one_of(engine.world.all);
    switch (engine.dice.below(40)) {
        case 0: call.fail("bad luck"); return anything(scripts);
        case 1: return call[0];
        case 2:
        case 3:
        case 4: return call.run(any_function(scripts), {anything(scripts), something_simple(engine)});
        case 5: scripts.run(static_cast<int>(engine.dice.below(3000)), engine.one_of(engine.world.all).get(), call.self); break;
        case 6:
        case 7: write_variables(scripts, somebody); break;
        case 8:
            for (const Name name : engine.used) {
                if (engine.dice.below(2) == 0) somebody.remove(name);
            }
            break;
        case 9:
            for (const Value& thing : engine.things) {
                if (thing.array()) thing.array()->values.resize(engine.dice.below(4), Value(0)), thing.array()->values.shrink_to_fit();
                if (thing.structure()) thing.structure()->clear();
            }
            break;
        case 10: exchange_instance(scripts); break;
        case 11: engine.one_of(engine.world.all)->active = engine.dice.below(3) > 0; engine.world.version++; break;
        case 12: engine.dice.below(2) == 0 ? scripts.memory.collect() : scripts.memory.collect_everything(); break;
        case 13: call.text(0); break;
        default: break;
    }
    if (call.failed()) return {};
    for (int i = 0; i < call.count(); i++) (void)to_text(call[i]);  // looks at all that is in them
    return anything(scripts);
}
void write_worst(Call& call) { do_your_worst(call); }

class Trial {
public:
    explicit Trial(const Game& game) : game_(game), scripts_(memory_, engine_) {
        add_language_functions(scripts_);
        for (const Game::Function& function : game.functions) {
            const Function stand_in = {function.name.data(), 0, kAnyNumber, do_your_worst};
            const bool is_ours = function.name.substr(0, 11) != "gml_Script_" && function.name.substr(0, 2) != "@@";
            if (is_ours && scripts_.find_function(function.name) < 0) scripts_.add(&stand_in, 1);
        }
        for (const Game::Variable& variable : game.variables) {
            const Variable stand_in = {variable.name.data(), do_your_worst, write_worst};
            const Name name = memory_.names.number(variable.name);
            if (is_own(variable) && !scripts_.own_variables.find(name)) scripts_.own_variables.add(&stand_in, 1);
        }
        scripts_.load(game);
        scripts_.set_instances(engine_.world);
        scripts_.translate_all();  // so that all structs of static variables are there
        for (size_t n = 0; n < game.scripts.size(); n++) functions_[game.scripts[n].code] = kFirstScript + static_cast<int>(n);

        // Everybody has every variable, so that the scripts get far.
        for (int n = 1; n <= 5; n++) {
            engine_.world.all.push_back(memory_.make_instance(static_cast<int>(engine_.dice.below(300))));
            engine_.world.all.back()->id = kFirstInstance + n;
            engine_.world.add(*engine_.world.all.back());
        }
        for (const Game::Variable& variable : game.variables) {
            const Name name = memory_.names.number(variable.name);
            if (variable.scope == kGlobal) scripts_.globals().set(name, something_simple(engine_));
            if (variable.scope != kSelf || is_own(variable)) continue;
            for (const Ref<Instance>& instance : engine_.world.all) instance->set(name, something_simple(engine_));
        }
    }

    // False if something was lost or let go of twice.
    bool run(int code, uint32_t seed) {
        const Game::Code& piece = game_.codes[static_cast<size_t>(code)];
        engine_.used.clear();
        for (uint32_t at = 0; at < piece.size; at += 4) {
            const int number = game_.variable_at(piece.start + at);
            if (number < 0) continue;
            const Game::Variable& variable = game_.variables[static_cast<size_t>(number)];
            if (variable.scope == kGlobal || (variable.scope == kSelf && !is_own(variable))) engine_.used.push_back(memory_.names.number(variable.name));
        }
        engine_.dice.state = (static_cast<uint32_t>(code) * 1000 + seed) * 2654435761u | 1;
        engine_.calls_left = 400;
        Instance& self = *engine_.world.all[0];
        write_variables(scripts_, self);
        write_variables(scripts_, *engine_.world.all[1]);
        write_variables(scripts_, scripts_.globals());
        std::vector<Value> arguments(engine_.dice.below(8));
        for (Value& argument : arguments) argument = anything(scripts_);
        scripts_.count(engine_.dice.below(2) == 0);

        engine_.things.clear();
        const size_t held = memory_.held_from_outside();
        const auto function = functions_.find(code);
        if (function == functions_.end()) scripts_.run(code, &self, engine_.world.all[1].get());
        else scripts_.call(Value::reference(Thing::kScript, function->second), &self, engine_.world.all[1].get(), arguments.data(), static_cast<int>(arguments.size()));
        engine_.things.clear();
        scripts_.clear_error();
        return memory_.held_from_outside() == held;
    }

private:
    static bool is_own(const Game::Variable& variable) { return variable.scope == kSelf && variable.id == -6; }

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
    const uint32_t seed = count > 2 ? static_cast<uint32_t>(atoi(arguments[2])) : 1;
    Trial trial(game);
    if (count > 3) {
        const bool good = trial.run(atoi(arguments[3]), seed);
        return printf(good ? "nothing is lost\n" : "wrong: something is lost, or was let go of twice\n"), good ? 0 : 1;
    }

#if defined(__linux__)
    // Each group of codes runs in a process of its own, because some never end with such values, and to go on after a crash.
    Failures failures;
    int endless = 0;
    const auto run = [&](int first, int behind, unsigned seconds) {
        fflush(stdout);
        const pid_t child = fork();
        if (child == 0) {
            alarm(seconds);
            bool good = true;
            for (int code = first; code < behind && good; code++) good = trial.run(code, seed);
            _exit(good ? 0 : 1);
        }
        int status = 0;
        waitpid(child, &status, 0);
        return status;
    };
    const int all = static_cast<int>(game.codes.size());
    for (int first = 0; first < all; first += 20) {
        const int behind = std::min(first + 20, all);
        if (run(first, behind, 30) == 0) continue;
        for (int code = first; code < behind; code++) {
            const int status = run(code, code + 1, 10);
            const std::string name = std::to_string(code) + " " + std::string(game.codes[static_cast<size_t>(code)].name);
            if (WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM) endless++, printf("%s has no end\n", name.c_str());
            else failures.check(status == 0, name + (WIFEXITED(status) && WEXITSTATUS(status) == 1 ? " loses something" : " crashes"));
        }
    }
    printf("%d pieces of code ran, %d of them without an end, %d mistakes\n", all, endless, failures.count);
    return failures.count > 0;
#else
    return printf("this test needs Linux\n"), 0;
#endif
}
