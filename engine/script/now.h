// What the running scripts ask for at every step, at one fixed address, so that the C++ code of the scripts (script/native.h) needs no
// pointer to reach it. It is the only variable of the engine that belongs to nobody. Scripts fills it in, so there can only be one Scripts
// at a time.
#pragma once

#include <cstdint>

namespace beyond {

class Instances;
class Lists;
class Memory;
class Moments;
class Random;
class Rules;
class Scripts;
class Value;
enum class Name : uint32_t;
struct Data;
struct Function;
struct Instance;
struct OwnVariable;
struct Routine;
struct Struct;

// The first instance of an object. It counts for as long as Instances::version stays the same.
struct FirstInstance {
    uint32_t version = 0;
    Instance* instance = nullptr;
};

struct Now {
    bool failed = false;       // an error is on its way to a `catch` or to the end of the event
    double epsilon = 0.00001;  // two numbers that are not further apart are equal: Scripts::epsilon
    int depth = 0;             // how many functions that can lead back to themselves are running inside of each other
    // The C++ code remembers what it has found. If a program runs another game later, nothing of that counts any more.
    uint32_t game = 0;         // another number for each game
    uint32_t last_shape = 0;   // the shapes of a later game get higher numbers

    Scripts* scripts = nullptr;
    Memory* memory = nullptr;
    Struct* global_struct = nullptr;
    Rules* rules = nullptr;
    Instances* instances = nullptr;
    FirstInstance* firsts = nullptr;         // by the number of the object
    Value* globals = nullptr;                // the values of the global struct

    // By the numbers that the compiler has given, see script/native_code.h.
    const Name* names = nullptr;             // of variables of structs and instances
    const OwnVariable* const* own = nullptr;  // GameMaker's own variables
    const Function* const* library = nullptr;
    Routine* const* functions = nullptr;     // those with C++ code, then those that only the game file has

    // What compiler/direct.h looks at without asking the library. It fills this in itself, the scripts know nothing about them.
    const Data* data = nullptr;
    const Lists* lists = nullptr;
    Random* random = nullptr;
    Moments* moments = nullptr;              // nullptr as long as there is one hero
};

namespace native {
extern Now now;  // not in `beyond`, where many functions have an argument of this name
}

}  // namespace beyond
