// The command line. docs/SYSTEM.md describes the options.
#pragma once

#include <string>

#include "library/options.h"

namespace beyond {

// False with a line that says what is wrong. `arguments` begins with the name of the program.
bool read_options(int count, const char* const* arguments, Options& options, std::string& error);

// What --help prints.
extern const char* const kHelp;

}  // namespace beyond
