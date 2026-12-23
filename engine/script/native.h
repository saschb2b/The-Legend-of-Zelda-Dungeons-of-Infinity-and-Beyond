// What the C++ code of the game's scripts calls. engine/compiler writes that code, docs/COMPILER.md shows how it looks.
//
// The quick cases are inline and end in a few instructions. Everything else goes to native.cpp and from there to script/rules.h, which
// the interpreter uses as well, so both follow the same rules.
//
// Errors: what fails sets now.failed and answers something harmless, 0 or undefined. From then on nothing has an effect any more: `set`,
// the functions of the library and those of the game do nothing. The code asks `failed()` after each statement that can fail and leaves
// its function.
#pragma once

#include "script/native_values.h"
#include "script/native_access.h"
#include "script/native_calls.h"
