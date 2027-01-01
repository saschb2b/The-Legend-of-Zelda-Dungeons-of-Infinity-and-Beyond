// Calls, errors, `with`, constructors and everything else around them that the recordings do not show. Needs no game: the
// scripts are written here, in GameMaker's instructions, each below the line of GML that it stands for.
//
//   test_script_calls
#include <functional>
#include <string>
#include <vector>

#include "library/language.cpp"
#include "script/scripts.h"
#include "tests/files.h"
#include "tests/script_maker.h"

using namespace beyond;

namespace beyond {
struct Engine {
    std::string notes;  // what the scripts have told
};
}  // namespace beyond

namespace {

// --- Functions of the library for these scripts ----------------------------------------------------------------------

Value note(Call& call) {
    for (int i = 0; i < call.count(); i++) call.engine().notes += to_text(call[i]) + (i + 1 < call.count() ? " " : ";");
    return call.count() > 0 ? call[0] : Value();
}
Value break_down(Call& call) { return call.fail("it broke down with %s", to_text(call[0]).c_str()); }
Value length_of(Call& call) { return call.text(0).characters(); }
// Two texts in one: argument 0 is no text any more when argument 1 is asked for, if the engine mixes them up.
Value both(Call& call) { return join(call.text(0), call.text(1)); }
Value twice(Call& call) { return call.run(call[0], {call.run(call[0], {call[1]})}); }
Value replaced(Call&) { return "the library"; }

const Function test_functions[] = {
    {"note", 0, kAnyNumber, note},
    {"break_down", 1, 1, break_down},
    {"length_of", 1, 1, length_of},
    {"both", 2, 2, both},
    {"twice", 2, 2, twice},
    {"replaced", 0, 0, replaced},
};

// --- The scripts -----------------------------------------------------------------------------------------------------

struct Source {
    const char* name;
    int arguments;
    const char* lines;
};
const Source sources[] = {
    // function difference(a, b) { return a - b; }
    {"gml_Script_difference", 2, R"(
        push.v argument.argument0
        push.v argument.argument1
        sub.v.v
        ret.v)"},
    // function count_them() { return argument_count; }
    {"gml_Script_count_them", 0, R"(
        push.v builtin.argument_count
        ret.v)"},
    // function pick(n) { return argument[n]; }
    {"gml_Script_pick", 1, R"(
        pushi.e -15
        push.v argument.argument0
        push.v self.argument (array_push)
        ret.v)"},
    // function put(x) { argument[0] = [x]; argument[1] = argument[0]; return argument[1]; }
    {"gml_Script_put", 1, R"(
        push.v argument.argument0
        call.i @@NewGMLArray@@ #1
        pushi.e -15
        pushi.e 0
        pop.v.v self.argument (array)
        pushi.e -15
        pushi.e 0
        push.v self.argument (array)
        pushi.e -15
        pushi.e 1
        pop.v.v self.argument (array)
        pushi.e -15
        pushi.e 1
        push.v self.argument (array)
        ret.v)"},
    // function put_any(n) { argument[n] = 1; }        no game does it
    {"gml_Script_put_any", 1, R"(
        pushi.e 1
        conv.i.v
        pushi.e -15
        push.v argument.argument0
        pop.v.v self.argument (array)
        exit.i)"},
    // function second(a, b) { return b; }
    {"gml_Script_second", 2, R"(
        push.v argument.argument1
        ret.v)"},
    // function call_second() { return second("only one"); }
    {"gml_Script_call_second", 0, R"(
        push.s "only one"
        conv.s.v
        call.i gml_Script_second #1
        ret.v)"},
    // function replaced() { return "the script"; }        the library has one of this name
    {"gml_Script_replaced", 0, R"(
        push.s "the script"
        conv.s.v
        ret.v)"},
    // function call_replaced() { return replaced(); }
    {"gml_Script_call_replaced", 0, R"(
        call.i gml_Script_replaced #0
        ret.v)"},

    // function fail_deep(n) { if (n == 0) break_down([1, "two"]); return [n, fail_deep(n - 1)]; }
    {"gml_Script_fail_deep", 1, R"(
        push.v argument.argument0
        pushi.e 0
        cmp.i.v ==
        bf.d go_on
        push.s "two"
        conv.s.v
        pushi.e 1
        conv.i.v
        call.i @@NewGMLArray@@ #2
        call.i break_down #1
        popz.v
    go_on:
        push.v argument.argument0
        pushi.e 1
        sub.i.v
        call.i gml_Script_fail_deep #1
        push.v argument.argument0
        call.i @@NewGMLArray@@ #2
        ret.v)"},
    // function catch_it(f, x) { var a = ["kept"]; try { note("before"); f(x); note("never"); } catch (e) { note("caught", e); a = e; } note("after"); return a; }
    {"gml_Script_catch_it", 2, R"(
        push.s "kept"
        conv.s.v
        call.i @@NewGMLArray@@ #1
        pop.v.v local.a
        push.i @end
        conv.i.v
        push.i @catch
        conv.i.v
        call.i @@try_hook@@ #2
        popz.v
        push.s "before"
        conv.s.v
        call.i note #1
        popz.v
        push.v argument.argument1
        call.i @@This@@ #0
        push.v argument.argument0
        callv.v #1
        popz.v
        push.s "never"
        conv.s.v
        call.i note #1
        popz.v
        b.d end
    catch:
        pop.v.v local.e
        call.i @@try_unhook@@ #0
        popz.v
        pushloc.v local.e
        push.s "caught"
        conv.s.v
        call.i note #2
        popz.v
        pushloc.v local.e
        pop.v.v local.a
        call.i @@finish_catch@@ #0
        popz.v
        b.d after
    end:
        call.i @@try_unhook@@ #0
        popz.v
    after:
        push.s "after"
        conv.s.v
        call.i note #1
        popz.v
        pushloc.v local.a
        ret.v)"},
    // function throw_it(x) { throw x; }
    {"gml_Script_throw_it", 1, R"(
        push.v argument.argument0
        call.i @@throw@@ #1
        popz.v
        exit.i)"},
    // function rethrow(x) { try { throw x; } catch (e) { note("first", e); throw [e]; } }
    {"gml_Script_rethrow", 1, R"(
        push.i @end
        conv.i.v
        push.i @catch
        conv.i.v
        call.i @@try_hook@@ #2
        popz.v
        push.v argument.argument0
        call.i @@throw@@ #1
        popz.v
        b.d end
    catch:
        pop.v.v local.e
        call.i @@try_unhook@@ #0
        popz.v
        pushloc.v local.e
        push.s "first"
        conv.s.v
        call.i note #2
        popz.v
        pushloc.v local.e
        call.i @@NewGMLArray@@ #1
        call.i @@throw@@ #1
        popz.v
        call.i @@finish_catch@@ #0
        popz.v
        b.d after
    end:
        call.i @@try_unhook@@ #0
        popz.v
    after:
        exit.i)"},
    // function no_catch() { try { } finally { } }        a guess, the game has none
    {"gml_Script_no_catch", 0, R"(
        push.i @end
        conv.i.v
        push.i -1
        conv.i.v
        call.i @@try_hook@@ #2
        popz.v
    end:
        call.i @@try_unhook@@ #0
        popz.v
        exit.i)"},
    // function forever(x) { return forever([x]); }
    {"gml_Script_forever", 1, R"(
        push.v argument.argument0
        call.i @@NewGMLArray@@ #1
        call.i gml_Script_forever #1
        ret.v)"},
    // function forever_outside(x) { return array_map([x], forever_outside); }
    {"gml_Script_forever_outside", 1, R"(
        push.i gml_Script_forever_outside
        conv.i.v
        push.v argument.argument0
        call.i @@NewGMLArray@@ #1
        call.i array_map #2
        ret.v)"},
    // function each(f) { return array_map(["a", "b"], f); }
    {"gml_Script_each", 1, R"(
        push.v argument.argument0
        push.s "b"
        conv.s.v
        push.s "a"
        conv.s.v
        call.i @@NewGMLArray@@ #2
        call.i array_map #2
        ret.v)"},

    // function with_struct(s) { hp = 1; with (s) { hp = other.hp + 1; note(hp); if (hp > 1) return hp; } return "none"; }
    {"gml_Script_with_struct", 1, R"(
        pushi.e 1
        pop.v.i self.hp
        push.v argument.argument0
        pushi.e -9
        pushenv.d next
    block:
        push.v other.hp
        pushi.e 1
        add.i.v
        pop.v.v self.hp
        push.v self.hp
        call.i note #1
        popz.v
        push.v self.hp
        pushi.e 1
        cmp.i.v >
        bf.d next
        push.v self.hp
        popenv.e leave
        ret.v
    next:
        popenv.d block
        push.s "none"
        conv.s.v
        ret.v)"},
    // function with_error(s) { with (s) { hp = 5; break_down("inside"); } }
    {"gml_Script_with_error", 1, R"(
        push.v argument.argument0
        pushi.e -9
        pushenv.d next
    block:
        pushi.e 5
        pop.v.i self.hp
        push.s "inside"
        conv.s.v
        call.i break_down #1
        popz.v
    next:
        popenv.d block
        exit.i)"},

    // function Animal(n) constructor { static legs = 4; static speak = function() { return name; }; name = n; }
    {"gml_Script_Animal", 1, R"(
        isstaticok
        bt.d made
        pushi.e 4
        conv.i.v
        pop.v.v static.legs
        push.i gml_Script_animal_speak
        conv.i.v
        pushi.e -16
        conv.i.v
        call.i method #2
        pop.v.v static.speak
        setstatic
    made:
        push.v argument.argument0
        pop.v.v self.name
        exit.i)"},
    {"gml_Script_animal_speak", 0, R"(
        push.v self.name
        ret.v)"},
    // function Bird(n) : Animal(n) constructor { static legs = 2; me = self; }
    {"gml_Script_Bird", 1, R"(
        push.v argument.argument0
        call.i gml_Script_Animal #1
        popz.v
        push.i gml_Script_Animal
        conv.i.v
        call.i @@CopyStatic@@ #1
        popz.v
        isstaticok
        bt.d made
        pushi.e 2
        conv.i.v
        pop.v.v static.legs
        setstatic
    made:
        call.i @@This@@ #0
        pop.v.v self.me
        exit.i)"},
    // function make_bird(n) { return new Bird(n); }
    {"gml_Script_make_bird", 1, R"(
        push.v argument.argument0
        push.i gml_Script_Bird
        conv.i.v
        call.i @@NewGMLObject@@ #2
        ret.v)"},
    // function make_any(constructor, n) { return new constructor(n); }
    {"gml_Script_make_any", 2, R"(
        push.v argument.argument1
        push.v argument.argument0
        call.i @@NewGMLObject@@ #2
        ret.v)"},
    // function ask(animal) { return [animal.speak(), animal.legs]; }
    {"gml_Script_ask", 1, R"(
        push.v argument.argument0
        pushi.e -9
        push.v self.legs (stacktop)
        push.v argument.argument0
        dup.v 0
        push.v stacktop.speak
        callv.v #0
        call.i @@NewGMLArray@@ #2
        ret.v)"},

    // function lend(a) { var b = a; note(b, a); b = both(b, length_of(b)); a = b; return both(a, b); }
    {"gml_Script_lend", 1, R"(
        push.v argument.argument0
        pop.v.v local.b
        push.v argument.argument0
        pushloc.v local.b
        call.i note #2
        popz.v
        pushloc.v local.b
        call.i length_of #1
        pushloc.v local.b
        call.i both #2
        pop.v.v local.b
        pushloc.v local.b
        pop.v.v argument.argument0
        pushloc.v local.b
        push.v argument.argument0
        call.i both #2
        ret.v)"},
    // function drop_list() { var old = global.list; global.list = []; return array_length(old); }
    {"gml_Script_drop_list", 0, R"(
        push.v global.list
        pop.v.v local.old
        call.i @@NewGMLArray@@ #0
        pop.v.v global.list
        pushloc.v local.old
        call.i array_length #1
        ret.v)"},
    // function forget(a) { global.list = [a]; return [global.list[0], drop_list()]; }        the last one is worked out first
    {"gml_Script_forget", 1, R"(
        push.v argument.argument0
        call.i @@NewGMLArray@@ #1
        pop.v.v global.list
        call.i gml_Script_drop_list #0
        pushi.e -5
        pushi.e 0
        push.v global.list (array_push)
        call.i @@NewGMLArray@@ #2
        ret.v)"},
    // function keep(a) { global.list = [a]; return [drop_list(), global.list[0]]; }
    {"gml_Script_keep", 1, R"(
        push.v argument.argument0
        call.i @@NewGMLArray@@ #1
        pop.v.v global.list
        pushi.e -5
        pushi.e 0
        push.v global.list (array_push)
        call.i gml_Script_drop_list #0
        call.i @@NewGMLArray@@ #2
        ret.v)"},
    // function lose_global(a) { global.first = a; global.list = [a]; variable_struct_remove(global, "first"); note(global.list); return global.first; }
    {"gml_Script_lose_global", 1, R"(
        push.v argument.argument0
        pop.v.v global.first
        push.v argument.argument0
        call.i @@NewGMLArray@@ #1
        pop.v.v global.list
        push.s "first"
        conv.s.v
        call.i @@Global@@ #0
        call.i variable_struct_remove #2
        popz.v
        push.v global.list
        call.i note #1
        popz.v
        push.v global.first
        ret.v)"},
    // function sum(n) { var s = 0; for (var i = 0; i < n; i++) { if (i == 3) continue; s += i; } return s; }
    {"gml_Script_sum", 1, R"(
        pushi.e 0
        pop.v.i local.s
        pushi.e 0
        pop.v.i local.i
    loop:
        pushloc.v local.i
        push.v argument.argument0
        cmp.v.v <
        bf.d end
        pushloc.v local.i
        pushi.e 3
        cmp.i.v ==
        bf.d add_it
        b.d next
    add_it:
        pushloc.v local.s
        pushloc.v local.i
        add.v.v
        pop.v.v local.s
    next:
        pushloc.v local.i
        pushi.e 1
        add.i.v
        pop.v.v local.i
        b.d loop
    end:
        pushloc.v local.s
        ret.v)"},
};

// --- Trying them -----------------------------------------------------------------------------------------------------

class Trial {
public:
    explicit Trial(Failures& failures) : scripts(memory, engine), failures_(failures) {
        for (const Source& source : sources) maker_.add(source.name, source.arguments, source.lines);
        add_language_functions(scripts);
        scripts.add(test_functions);
        scripts.load(maker_.finish());
        for (const std::string_view name : scripts.missing()) check(false, std::string(name) + " is missing");
    }
    Value function(const char* name) { return Value::reference(Thing::kScript, scripts.find_function(name)); }
    Value call(const char* name, std::initializer_list<Value> arguments, Struct* self = nullptr) {
        engine.notes.clear();
        return scripts.call(function(name), self, nullptr, arguments);
    }
    void check(bool good, const std::string& what) { failures_.check(good, what); }
    // Calls a function and compares its answer and its notes, or what the error says.
    void expect(const char* name, std::initializer_list<Value> arguments, const std::string& answer, const std::string& notes = "") {
        const std::string found = to_text(call(name, arguments)), told = engine.notes;
        const std::string result = scripts.failed() ? "error: " + scripts.error().message : found;
        check(result == answer, std::string(name) + " gives \"" + result + "\" instead of \"" + answer + "\"");
        check(told == notes, std::string(name) + " notes \"" + told + "\" instead of \"" + notes + "\"");
        scripts.clear_error();
    }

    Memory memory;
    Engine engine;
    Scripts scripts;

private:
    Maker maker_;
    Failures& failures_;
};

void try_calls(Trial& trial) {
    trial.expect("difference", {7, 2}, "5");
    trial.expect("difference", {7, 2, "ignored"}, "5");
    trial.expect("second", {1}, "undefined");
    trial.expect("call_second", {}, "undefined");
    trial.expect("count_them", {}, "0");
    trial.expect("count_them", {1, "2", 3}, "3");
    trial.expect("pick", {2, "b", "c"}, "c");
    trial.expect("pick", {5, "b", "c"}, "error: there is no argument 5");
    trial.expect("put", {"x"}, "[ \"x\" ]");
    trial.call("put_any", {0});
    trial.check(trial.scripts.failed() && trial.scripts.error().message.find("no constant") != std::string::npos, "writing argument[n] is an error of the script");
    trial.scripts.clear_error();
    trial.expect("sum", {6}, "12");
    trial.expect("both", {Value::reference(Thing::kObject, 7), 1}, "ref object 71");
    trial.expect("call_replaced", {}, "the library");
    trial.check(trial.scripts.find_function("replaced") < kFirstScript, "the library's function has taken the place of the script");

    // Parts of an array: from a place on, and backwards from its end.
    const Ref<Array> numbers = trial.memory.make_array();
    for (const int number : {10, 1, 2, 3}) numbers->values.push_back(number);
    trial.expect("array_reduce", {numbers, trial.function("difference")}, "4");
    trial.expect("array_reduce", {numbers, trial.function("difference"), 100, 1, 2}, "97");
    trial.expect("array_reduce", {numbers, trial.function("difference"), 100, -1, -3}, "94");
    trial.expect("array_reverse", {numbers, 1}, "[ 10,3,2,1 ]");
    trial.expect("array_contains", {numbers, 10, -2, -9}, "1");
    trial.expect("array_contains", {numbers, 10, -2, 9}, "0");

    // An untouched room row can share its packed zeros, but each row and each copy has its own identity.
    for (int width : {32, 64, 96, 256}) {
        Value row = trial.call("array_create", {width, 0});
        Value next = trial.call("array_create", {width});
        const Value alias = row;
        Value clone = trial.call("StructCopy", {row});
#if defined(__3DS__)
        const auto pack = trial.memory.find_packed(row);
        trial.check(pack && pack == trial.memory.find_packed(next) && pack == trial.memory.find_packed(clone), "one packed row of this width");
#endif
        trial.call("array_set", {row, width - 1, 7});
        trial.expect("array_length", {alias}, std::to_string(width));
        trial.expect("array_get", {alias, width - 1}, "7");
        trial.expect("array_get", {next, width - 1}, "0");
        trial.expect("array_get", {clone, width - 1}, "0");
    }
    trial.check(trial.call("array_create", {32, false}).array()->values[31].kind() == Kind::kBool, "a false entry stays a boolean");

    // Something without an end is an error, not a crash.
    trial.expect("array_create", {1e9, 1}, "error: array_create: an array of 1000000000 is too long");
    trial.expect("array_create", {-3}, "[  ]");
    const Ref<Struct> endless = trial.memory.make_struct();
    endless->set("me", endless);
    endless->set("again", endless);
    trial.expect("json_stringify", {endless}, "error: json_stringify: too many arrays and structs inside of each other");
    trial.expect("StructCopy", {endless}, "error: StructCopy: a struct that holds itself cannot be copied");
    trial.check(to_text(trial.call("string", {endless})).size() < 2000, "the text of a struct that holds itself ends");
    endless->clear();

    // A copy of large data that nobody has looked into: both stay packed. Later neither of them sees what happens to the other one.
    std::string text = "[";
    for (int room = 0; room < 50; room++) {
        text += room ? ",{\"number\":" : "{\"number\":";
        text += std::to_string(room) + ",\"doors\":[";
        for (int door = 0; door < 200; door++) text += (door ? "," : "") + std::to_string(room * door);
        text += "]}";
    }
    text += "]";
    Value plan = trial.call("json_parse", {text});
    const size_t before = trial.memory.count();
    Value copy = trial.call("StructCopy", {plan});
    trial.check(trial.memory.count() == before + 1, "a copy of packed data is one more container");
    Value room = trial.call("StructCopy", {copy.array()->values[7]});
    trial.check(trial.memory.count() < before + 60, "the copy only gets the content of its first level");
    const std::string all = to_text(trial.call("json_stringify", {plan}));
    trial.check(all.size() > text.size() && all == to_text(trial.call("json_stringify", {copy})), "both have the same content");
    copy.array()->values[7].structure()->get("doors").array()->values[1] = "changed";
    plan.array()->values[7].structure()->set("number", "also changed");
    trial.check(to_text(room.structure()->get("number")) == "7" && to_text(room.structure()->get("doors").array()->values[1]) == "7", "a copy of a copy is as before");
    trial.check(to_text(plan.array()->values[7].structure()->get("doors").array()->values[1]) == "7", "the original does not see changes of the copy");
    trial.check(to_text(copy.array()->values[7].structure()->get("number")) == "7", "nor the other way round");
    copy = trial.call("StructCopy", {plan.array()->values[9]});
    plan = Value();
    trial.check(to_text(copy.structure()->get("doors").array()->values[3]) == "27", "a packed copy outlives the original");

    // Arguments that are only lent, and values whose last owner goes while they are used.
    trial.expect("lend", {"text"}, "text4text4", "text text;");
    trial.expect("lend", {25}, "252252", "25 25;");
    trial.expect("forget", {"gone"}, "error: the index 0 lies behind the end of an array of 0");
    trial.expect("keep", {"deep"}, "[ 1,\"deep\" ]");

    // The others keep their places.
    trial.expect("lose_global", {7}, "error: the variable first is not set", "[ 7 ];");
    trial.check(to_text(&trial.scripts.globals()).find("first") == std::string::npos, "a global variable that is removed is gone");
}

void try_errors(Trial& trial) {
    Scripts& scripts = trial.scripts;
    trial.call("fail_deep", {3});
    trial.check(scripts.failed(), "an error stays until somebody looks at it");
    trial.check(scripts.error().message == "break_down: it broke down with [ 1,\"two\" ]", "the message: " + scripts.error().message);
    trial.check(scripts.error().trace.size() == 4 && scripts.error().trace[0].substr(0, 9) == "fail_deep", "the trace has all four calls");
    trial.check(trial.call("difference", {1, 1}).is_undefined(), "as long as nobody has looked at it nothing runs");
    scripts.clear_error();
    trial.expect("difference", {3, 1}, "2");

    const Value fail_deep = trial.function("fail_deep"), throw_it = trial.function("throw_it"), count_them = trial.function("count_them");
    trial.expect("catch_it", {count_them, 5}, "[ \"kept\" ]", "before;never;after;");
    trial.expect("catch_it", {throw_it, "me"}, "me", "before;caught me;after;");
    const Value caught = trial.call("catch_it", {fail_deep, 2});
    const Struct* error = caught.structure();
    trial.check(error && error->memory.names.text(error->shape->name(0)) == "message", "an error of the engine is caught as a struct");
    trial.check(error && Value(caught).structure()->get("message").text()->view() == "break_down: it broke down with [ 1,\"two\" ]", "with its message");
    trial.check(error && Value(caught).structure()->get("stacktrace").array()->values.size() == 4, "and the functions that were running");
    trial.check(!scripts.failed(), "then it is over");

    trial.call("rethrow", {"x"});
    trial.check(scripts.failed() && trial.engine.notes == "first x;" && to_text(scripts.error().thrown) == "[ \"x\" ]", "an error in a catch goes on");
    scripts.clear_error();
    trial.expect("catch_it", {trial.function("rethrow"), "y"}, "[ \"y\" ]", "before;first y;caught [ \"y\" ];after;");

    trial.expect("catch_it", {trial.function("no_catch"), 1}, to_text(trial.call("catch_it", {trial.function("no_catch"), 1})), trial.engine.notes);
    trial.check(trial.engine.notes.find("a try without a catch") != std::string::npos, "what cannot be translated is an error of the script: " + trial.engine.notes);

    // Through functions of the library and back.
    trial.expect("each", {trial.function("count_them")}, "[ 2,2 ]");
    trial.expect("each", {throw_it}, "error: a");
    trial.expect("catch_it", {trial.function("each"), throw_it}, "a", "before;caught a;after;");
    trial.expect("each", {"nothing"}, "error: string cannot be called");

    // Without an end. Afterwards all goes on as before.
    trial.expect("forever", {1}, "error: too many calls inside of each other");
    trial.expect("forever_outside", {1}, "error: too many calls inside of each other");
    const Value deepest = trial.call("catch_it", {trial.function("forever"), 1});
    trial.check(deepest.structure() && !scripts.failed(), "too many calls can be caught");
    const Value outside = trial.call("catch_it", {trial.function("forever_outside"), 1});
    trial.check(outside.structure() && !scripts.failed(), "also those through functions of the library");
    trial.expect("difference", {3, 1}, "2");
}

void try_with(Trial& trial) {
    const Ref<Struct> a = trial.memory.make_struct(), b = trial.memory.make_struct();
    trial.check(to_text(trial.call("with_struct", {b}, a.get())) == "2" && to_text(a) == "{ hp : 1 }" && to_text(b) == "{ hp : 2 }", "with changes who is meant");
    trial.expect("with_struct", {-4}, "none");
    trial.expect("with_struct", {Value()}, "none");
    trial.expect("with_struct", {"text"}, "error: with cannot go through string");
    trial.scripts.globals().set("hp", 0);
    trial.expect("with_error", {b}, "error: break_down: it broke down with inside");
    trial.check(b->get("hp").real() == 5, "a with block that ends with an error");
    trial.expect("catch_it", {trial.function("with_error"), b}, to_text(trial.call("catch_it", {trial.function("with_error"), b})), trial.engine.notes);
    trial.check(b->references == 1, "nobody holds the struct any more");
}

void try_constructors(Trial& trial) {
    const Value bird = trial.call("make_bird", {"Kiki"});
    trial.expect("ask", {bird}, "[ \"Kiki\",2 ]");
    const Value animal = trial.call("make_any", {trial.function("Animal"), "Rex"});
    trial.expect("ask", {animal}, "[ \"Rex\",4 ]");
    trial.check(animal.structure() && animal.structure()->size() == 1, "static variables are no part of the struct");
    trial.check(to_text(trial.call("instanceof", {bird})) == "Bird" && to_text(trial.call("instanceof", {animal})) == "Animal", "the names of constructors");
    trial.check(trial.call("is_instanceof", {bird, trial.function("Animal")}).real() == 1, "a bird is an animal");
    trial.check(trial.call("is_instanceof", {animal, trial.function("Bird")}).real() == 0, "but not the other way round");
    trial.expect("make_any", {"nothing", 1}, "error: string is no constructor");
    trial.check(trial.memory.count() > 0, "there are structs");
}

}  // namespace

int main() {
    Failures failures;
    {
        Trial trial(failures);
        const std::function<void(Trial&)> parts[] = {try_calls, try_errors, try_with, try_constructors};
        for (const auto& part : parts) {
            part(trial);
            // The second time nothing may be left behind, whatever errors there were.
            trial.memory.collect_everything();
            const size_t before = trial.memory.count();
            part(trial);
            trial.memory.collect_everything();
            trial.check(trial.memory.count() == before, "something is left over: " + std::to_string(trial.memory.count()) + " containers instead of " + std::to_string(before));
        }
        // All of it again while the interpreter counts.
        trial.scripts.count(true);
        for (const auto& part : parts) part(trial);
        trial.check(trial.scripts.counted() > 1000, "instructions are counted");
    }
    printf(failures.count == 0 ? "calls and errors are right\n" : "%d mistakes\n", failures.count);
    return failures.count > 0;
}
