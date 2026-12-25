// The command line. docs/SYSTEM.md describes the options.
#pragma once

#include <string>

#include "library/options.h"

namespace beyond {

// False with a line that says what is wrong. `arguments` begins with the name of the program.
bool read_options(int count, const char* const* arguments, Options& options, std::string& error);
// The same from a file, for a system that gives a program no arguments: words with spaces or ends of lines between them. NAME=VALUE before the
// first of them goes into the environment, as in a shell. No file is right, too.
bool read_options_file(const std::string& path, Options& options, std::string& error);

// What --help prints.
extern const char* const kHelp;

}  // namespace beyond
