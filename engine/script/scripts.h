// The game's scripts: runs them, and is where the library, the world and the scripts meet.
//
//     Scripts scripts(memory, engine);
//     scripts.add(text_functions);                       every table of the library, before `load`
//     scripts.load(game);                                looks up all functions that the game names
//     scripts.set_instances(world);
//     for (int code : game.start_codes) scripts.run(code);
//     scripts.run(event.code, &instance, &instance);     an event
//     if (scripts.failed()) …                            see "Errors"
//
// A piece of code is translated when it runs for the first time (script/translate.h).
//
// Functions have numbers, in values as well as here: from kFirstScript on they are the game's own, in the order of
// Game::scripts, below that they are those of the library in the order in which they were added.
//
// The game's functions can also be there as C++ code that engine/compiler has made of them (script/native_code.h). Whoever uses this
// class does not notice.
#pragma once

#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "data/game.h"
#include "script/function.h"
#include "script/memory.h"
#include "script/now.h"
#include "script/variables.h"

namespace beyond {

struct Program;     // both only matter inside of this folder
class Interpreter;
struct NativeCode;  // script/native_code.h

constexpr int kFirstScript = 100000;

struct ScriptError {
    std::string message;             // for people, without the place
    std::vector<std::string> trace;  // the functions that it has ended so far, the innermost first, and the address where each
                                     //   of them was, as `show` and tools/bytecode.py print it, or the file and line of C++ code
    Value thrown;                    // the value of `throw`, or a struct with the message
};

class Scripts {
public:
    // The engine is only passed on to the functions of the library.
    Scripts(Memory& memory, Engine& engine);
    ~Scripts();

    // --- The start ---------------------------------------------------------------------------------------------------
    // A function with the name of one of the game's own scripts takes its place.
    template <size_t kCount>
    void add(const Function (&table)[kCount]) { add(table, kCount); }
    void add(const Function* table, size_t count);
    template <size_t kCount>
    void add(const Variable (&table)[kCount]) { own_variables.add(table, kCount); }

    // Looks up everything that the game names. The game must stay as long as the scripts. What cannot be found is no reason
    // to stop: calling it is an error of the script that does it. `missing` lists it.
    void load(const Game& game);
    const std::vector<std::string_view>& missing() const { return missing_; }

    // Tests can do without a world: then there are no instances to be found.
    void set_instances(Instances& instances);

    // From `load` on everything that these tables have runs as C++ code. Only one Scripts at a time can have them, because that code
    // remembers where things lie.
    void set_native(const NativeCode& code);

    // --- Running -----------------------------------------------------------------------------------------------------
    // Runs a piece of code by its number in Game::codes: an event, the code of a room, a start code. Without `self` it runs
    // for the global struct. Works at any time, also from a function that a script has called.
    Value run(int code, Struct* self = nullptr, Struct* other = nullptr);

    // Calls a function by its value: a method, or a reference to a function. A method that is bound runs with its own `self`.
    Value call(const Value& function, Struct* self, Struct* other, const Value* arguments, int count);
    Value call(const Value& function, Struct* self, Struct* other, std::initializer_list<Value> arguments) {
        return call(function, self, other, arguments.begin(), static_cast<int>(arguments.size()));
    }
    // The number of a function by its name in the scripts, -1 if there is none.
    int find_function(std::string_view name) const;
    // Its name, empty if there is no function with that number.
    std::string_view function_name(int function) const;
    // Whether a value can be called, and the number of its function. -1 if not.
    int function_of(const Value& value) const;

    // --- Errors ------------------------------------------------------------------------------------------------------
    // An error that no script catches ends everything that `run` or `call` started. They return undefined and `failed` is
    // true. A function of the library then returns to the script that called it, where the error goes on. Whoever runs an
    // event looks at `error`, reports it or ends the program, and calls `clear_error`.
    bool failed() const { return native::now.failed; }
    const ScriptError& error() const { return error_; }
    void clear_error();
    // Makes the running script fail. Call::fail is the usual way.
    void fail(std::string_view message);
    void fail_with(const Value& thrown);
    // What is on the way out of a function because of an error leaves a line for the trace.
    void note_place(std::string place);
    // Ends the error for a `catch`, which gets the answer.
    Value take_error();

    // --- Variables ---------------------------------------------------------------------------------------------------
    // Reads and writes a variable like a script does: GameMaker's own ones and those of an instance or a struct, for reading
    // also the static ones of the constructor. False if there is no such variable, or it cannot be written.
    bool read(Struct& owner, Name name, Value& value);
    bool write(Struct& owner, Name name, const Value& value);
    // The struct or instance that a value stands for: itself, or the first one with the number. nullptr if there is none.
    Struct* find_owner(const Value& value, Struct* self, Struct* other);

    Struct& globals() { return *globals_; }
    // Two numbers that are not further apart are equal for scripts. math_set_epsilon changes it.
    double& epsilon = native::now.epsilon;

    // --- For finding errors ------------------------------------------------------------------------------------------
    // The translated form of a piece of code beside GameMaker's instructions.
    std::string show(int code);
    // Translates everything at once and says what went wrong.
    std::vector<std::string> translate_all();
    // Counts from now on, or no longer, how often each instruction and each function runs. It costs nothing while it is off.
    void count(bool on);
    uint64_t counted() const;    // all instructions together
    std::string counts() const;  // a table, the most frequent first

    Memory& memory;
    Engine& engine;
    OwnVariables own_variables;

private:
    friend struct WholeState;
    friend class Interpreter;
    struct Inside;

    Ref<Struct> globals_;
    std::unique_ptr<Program> program_;
    std::unique_ptr<Interpreter> interpreter_;
    std::vector<std::string_view> missing_;
    ScriptError error_;
    bool names_places_ = false;  // the error is one of ours. In `catch` its struct names the functions that were running
    const NativeCode* native_ = nullptr;
};

}  // namespace beyond
