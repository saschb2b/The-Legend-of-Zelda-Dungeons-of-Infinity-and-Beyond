// The functions that scripts call. Every file of this folder adds its own to the scripts, before Scripts::load.
//
// script/function.h says how to write one, script/scripts.h how the scripts find them.
#pragma once

namespace beyond {

class Scripts;

void add_language_functions(Scripts& scripts);  // kinds of values, arrays, structs, methods, variables by their name

}  // namespace beyond
