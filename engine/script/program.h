// Only for the files of this folder: everything that is known about the scripts of a game file once it is loaded.
#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "data/game.h"
#include "script/code.h"
#include "script/function.h"
#include "script/variables.h"

namespace beyond {

// Functions that the translator turns into instructions of their own.
enum class Special : uint8_t {
    kNone, kPushSelf, kPushOther, kPushGlobals, kPushNull, kNewArray, kNewStruct, kMethod, kTryHook, kTryUnhook, kFinishCatch, kThrow,
};

struct NativeCode;  // script/native_code.h

// Functions with C++ code that the game file does not know have numbers from here on.
constexpr int kFirstOwnFunction = 1000000;

struct Program {
    const Game* game = nullptr;
    Memory& memory;
    OwnVariables& own_variables;
    Struct& globals;

    // Functions have numbers as in script/scripts.h.
    std::vector<Function> functions;                      // those of the library
    std::unordered_map<std::string_view, int> numbers;    // of all functions, by their name in the scripts
    std::vector<int> called;                              // by the number in Game::functions
    std::vector<Special> special;                         // by the number in Game::functions
    std::vector<Name> names;                              // by the number in Game::variables
    std::vector<Ref<Text>> texts;                         // by the number in Game::strings. Empty until somebody asks
    std::vector<Routine> routines;                        // by the number in Game::codes
    std::vector<Routine> own_routines;                    // from kFirstOwnFunction on

    Program(Memory& the_memory, OwnVariables& the_own_variables, Struct& the_globals)
        : memory(the_memory), own_variables(the_own_variables), globals(the_globals) {}

    Text& text(int64_t number) {
        Ref<Text>& found = texts[static_cast<size_t>(number)];
        if (!found) found = make_text(game->strings[static_cast<size_t>(number)]);
        return *found;
    }
    const Game::Code& code(const Routine& routine) const { return game->codes[static_cast<size_t>(routine.number)]; }
    // The code of one of the game's own functions, nullptr if there is none with that number.
    Routine* routine_of(int function);
    // Gives the C++ code to everything that has some. After everything else is known.
    void bind(const NativeCode& code);
};

}  // namespace beyond
