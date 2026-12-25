// How C++ code gets into a game that has scripts of its own (script/native_code.h): which names have to agree, whose events count, and
// that both kinds of code find each other. Needs no game: the scripts of the game file are written here in GameMaker's instructions, and
// the tables by hand, as the compiler would write them.
//
//   test_native_join
#include <string>

#include "script/native.h"
#include "script/native_code.h"
#include "tests/files.h"
#include "tests/script_maker.h"

using namespace beyond;

namespace beyond {
struct Engine {
    std::string notes;  // what the scripts have told
};
}  // namespace beyond

namespace {

Value note(Call& call) {
    call.engine().notes += to_text(call[0]) + ";";
    return {};
}
const Function library[] = {{"note", 1, 1, note}};

// --- The game file ---------------------------------------------------------------------------------------------------

Game& make_game(Maker& maker) {
    // function both() { return "file"; }        there is C++ code for it, too
    maker.add("gml_Script_both", 0, R"(
        push.s "file"
        conv.s.v
        ret.v)");
    // function old(f) { note("old"); return f(); }
    maker.add("gml_Script_old", 1, R"(
        push.s "old"
        conv.s.v
        call.i note #1
        popz.v
        call.i @@This@@ #0
        push.v argument.argument0
        callv.v #0
        ret.v)");
    // function ask() { return both(); }
    maker.add("gml_Script_ask", 0, R"(
        call.i gml_Script_both #0
        ret.v)");
    for (const char* const name : {"gml_GlobalScript_a", "gml_GlobalScript_b", "gml_Object_oLamp_Step_0", "gml_Object_oLamp_Draw_0", "gml_Object_oDoor_Step_0"}) {
        maker.add(name, 0, std::string("push.s \"file ") + name + R"("
            conv.s.v
            call.i note #1
            popz.v
            exit.i)");
    }
    Game& game = maker.finish();
    game.start_codes = {3, 4};
    game.objects.resize(2);
    game.objects[0].name = "oLamp";
    game.objects[0].events = {{3, 0, 5}, {8, 0, 6}};
    game.objects[1].name = "oDoor";
    game.objects[1].events = {{3, 0, 7}};
    return game;
}

// --- The C++ code ----------------------------------------------------------------------------------------------------

enum Place : int { kBoth, kNew, kLampStep, kLampTouch, kStart, kOld };

Value run_both(Call&) { return "C++"; }
Value run_new(Call& call) { return native::call_foreign(kOld, *call.self, *call.other, native::function(kBoth)); }
Value run_lamp_step(Call& call) { return call.engine().notes += "C++ step;", Value(); }
Value run_lamp_touch(Call& call) { return call.engine().notes += "C++ touch;", Value(); }
Value run_start(Call& call) { return call.engine().notes += "C++ start;", Value(); }

const NativeFunction functions[] = {
    {NativeFunction::kScript, "both", run_both},
    {NativeFunction::kScript, "brand_new", run_new},
    {NativeFunction::kCode, "gml_Object_oLamp_Step_0", run_lamp_step},
    {NativeFunction::kCode, "gml_Object_oLamp_Collision_oDoor", run_lamp_touch},
    {NativeFunction::kCode, "gml_GlobalScript_new", run_start},
    {NativeFunction::kForeign, "old", nullptr},
};
const NativeEvent events[] = {{"oLamp", 3, 0, nullptr, kLampStep}, {"oLamp", 4, 0, "oDoor", kLampTouch}};
const char* const start_codes[] = {"gml_GlobalScript_b", "gml_GlobalScript_new", "gml_GlobalScript_a"};
const NativeAsset assets[] = {{Thing::kObject, 0, "oLamp"}, {Thing::kObject, 1, "oDoor"}};

NativeCode make_code() {
    NativeCode code{};
    code.functions = functions;
    code.events = events;
    code.start_codes = start_codes;
    code.assets = assets;
    code.start = [](Engine&) {};
    return code;
}

// --- The test --------------------------------------------------------------------------------------------------------

void refuse(Failures& failures) {
    const auto expect = [&failures](const NativeCode& code, const std::string& reason) {
        Maker maker;
        Game& game = make_game(maker);
        std::string error;
        failures.check(!join(code, game, error) && error == reason, "refused because " + reason + ", not " + error);
    };
    const NativeAsset renamed[] = {{Thing::kObject, 0, "oLamp"}, {Thing::kObject, 1, "oGate"}}, more[] = {{Thing::kSprite, 5, "sLamp"}};
    const NativeEvent unknown[] = {{"oGate", 3, 0, nullptr, kLampStep}}, touches_unknown[] = {{"oLamp", 4, 0, "oGate", kLampTouch}};
    NativeCode code = make_code();
    code.assets = renamed;
    expect(code, "this program was made for another version of the game: its object 1 is oGate, in the game file it is oDoor");
    code.assets = more;
    expect(code, "this program was made for another version of the game: its sprite 5 is sLamp, the game file has none with this number");
    code = make_code();
    code.events = unknown;
    expect(code, "the game file has no object oGate");
    code.events = touches_unknown;
    expect(code, "the game file has no object oGate");
}

// Everything that the game does with its scripts, as text.
std::string play(Failures& failures, bool is_native) {
    Maker maker;
    Game& game = make_game(maker);
    const NativeCode code = make_code();
    Engine engine;
    Memory memory;
    Scripts scripts(memory, engine);
    scripts.add(library);
    std::string error;
    if (is_native) {
        failures.check(join(code, game, error), "joined: " + error);
        scripts.set_native(code);
    }
    scripts.load(game);
    failures.check(scripts.missing().empty(), "nothing is missing");

    for (const int number : game.start_codes) scripts.run(number);
    for (const Game::Object& object : game.objects) {
        for (const Game::Event& event : object.events) {
            engine.notes += std::string(object.name) + ' ' + std::to_string(event.kind) + ' ' + std::to_string(event.number) + ": ";
            scripts.run(event.code);
        }
    }
    for (const char* const name : {"both", "ask", "old", "brand_new"}) {
        const int number = scripts.find_function(name);
        engine.notes += std::string("\n") + name + ": ";
        if (number < 0) {
            engine.notes += "nobody";
            continue;
        }
        failures.check(scripts.function_name(number) == name, std::string("the name of ") + name);
        const Value both = Value::reference(Thing::kScript, scripts.find_function("both"));
        const Value answer = scripts.call(Value::reference(Thing::kScript, number), nullptr, nullptr, {both});
        engine.notes += to_text(answer);
    }
    failures.check(!scripts.failed(), "no error: " + scripts.error().message);
    return engine.notes;
}

// The functions of a film run for the global struct, whose variables lie behind those that the compiler knows. A new one has to keep what is
// written into it at once, and the others have to stay where they are found.
void write_new_global(Failures& failures) {
    Maker maker;
    Game& game = make_game(maker);
    const char* const names[] = {"made"};
    const char* const known[] = {"known"};
    NativeCode code = make_code();
    code.names = names;
    code.globals = known;
    Engine engine;
    Memory memory;
    Scripts scripts(memory, engine);
    scripts.add(library);
    std::string error;
    failures.check(join(code, game, error), "joined: " + error);
    scripts.set_native(code);
    scripts.load(game);
    native::set(native::Global{0}, 1.0);
    native::Place made{0};
    for (const int i : {0, 1}) native::set_element(native::make(scripts.globals(), made), i, 7.0 + i);
    const Value* const found = scripts.globals().find(memory.names.number("made"));
    const std::string text = found ? to_text(*found) : "nothing";
    failures.check(!scripts.failed() && text == "[ 7,8 ]", "a new variable of the global struct keeps the first thing that is written into it, not " + text);
    failures.check(to_text(native::get(native::Global{0})) == "1", "the ones before it stay");
}

void compare(Failures& failures, const std::string& got, const std::string& expected) {
    failures.check(got == expected, "\n" + got + "\ninstead of\n" + expected);
}

}  // namespace

int main() {
    Failures failures;
    refuse(failures);
    write_new_global(failures);
    const std::string interpreted = R"(file gml_GlobalScript_a;file gml_GlobalScript_b;)"
        R"(oLamp 3 0: file gml_Object_oLamp_Step_0;oLamp 8 0: file gml_Object_oLamp_Draw_0;oDoor 3 0: file gml_Object_oDoor_Step_0;
both: file
ask: file
old: old;file
brand_new: nobody)";
    const std::string joined = R"(file gml_GlobalScript_b;C++ start;file gml_GlobalScript_a;)"
        R"(oLamp 3 0: C++ step;oLamp 4 1: C++ touch;oDoor 3 0: file gml_Object_oDoor_Step_0;
both: C++
ask: C++
old: old;C++
brand_new: old;C++)";
    compare(failures, play(failures, false), interpreted);
    compare(failures, play(failures, true), joined);
    compare(failures, play(failures, false), interpreted);
    printf(failures.count == 0 ? "C++ code and scripts find each other\n" : "%d mistakes\n", failures.count);
    return failures.count > 0;
}
