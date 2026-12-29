// The tables that engine/compiler writes beside the C++ code of the scripts, and how they get into the game.
//
//     if (!join(code, game, error)) …       before Scripts::load, when the game has everything that our version adds to it
//     scripts.set_native(code);
//
// From then on every function, event and start code that the tables have runs as C++ code, whoever calls it. What they do not have is
// still interpreted, and both kinds call each other. Without these two lines everything is interpreted.
#pragma once

#include <cstdint>
#include <string>

#include "script/function.h"

namespace beyond {

struct Game;

// A function or another piece of code.
struct NativeFunction {
    enum Kind : uint8_t {
        kScript,             // a function that scripts call by its name
        kCode,               // an event or start code, its name is that in the game file: gml_Object_oLink_Step_0
        kInside,             // a function inside of another one
        kForeign,            // one that only the game file has. It has no C++ code
        kGone,               // the number is not in use any more
    } kind;
    const char* name;
    Value (*run)(Call&);
    int first_static = 0;    // its static variables: places in NativeCode::statics
    int static_count = 0;
    int parent = -1;         // the constructor that this one inherits from: its place in NativeCode::functions
};

struct NativeEvent {
    const char* object;
    int kind;                // as in Game::Event
    int number;
    const char* other;       // for a collision, the name of the other object. It takes the place of `number`
    int function;            // the place in NativeCode::functions
};

// The asset that a number in the code stands for.
struct NativeAsset {
    Thing thing;
    int number;
    const char* name;
};

template <typename T>
struct Table {
    constexpr Table() = default;
    template <int kCount>
    constexpr Table(const T (&list)[kCount]) : first(list), count(kCount) {}

    const T* first = nullptr;
    int count = 0;
    const T& operator[](int i) const { return first[i]; }
    const T* begin() const { return first; }
    const T* end() const { return first + count; }
};

struct NativeCode {
    Table<NativeFunction> functions;
    Table<const char*> statics;      // the names of static variables
    Table<const char*> library;      // functions of the library
    Table<const char*> names;        // of variables of structs and instances
    Table<const char*> globals;      // of global variables
    Table<const char*> own;          // of GameMaker's own variables
    Table<NativeEvent> events;
    Table<const char*> start_codes;  // all there are, in the order in which they run, also those that are interpreted
    Table<NativeAsset> assets;       // every asset that the code names
    void (*start)(Engine&);          // gives the code what it needs of the rest of the program
    uint32_t rules = 0;              // scripts and the numbers their names got
};

// The one that the compiler has made of the game's scripts. It is only there in programs that are built with them.
extern const NativeCode game_scripts;

// Puts the events and start codes of the tables into the game. An object with C++ code keeps none of the events that it has in the file.
// False with a reason if the code was made for a game with other assets.
bool join(const NativeCode& code, Game& game, std::string& error);

}  // namespace beyond
