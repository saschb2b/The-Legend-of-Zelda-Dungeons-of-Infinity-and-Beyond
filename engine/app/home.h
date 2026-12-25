// The start without FOLDER: finds the folder of the app, and keeps what the program says in log.txt. What the start before said is in
// log-before.txt then. docs/PLATFORMS.md, "Where things lie".
#pragma once

#include <cstdio>

#include "library/options.h"

namespace beyond {

class Home {
public:
    Home() = default;
    ~Home() { close(); }
    Home(const Home&) = delete;
    Home& operator=(const Home&) = delete;

    // Puts into the options what the command line did not say: the folder with the game, that of the saves, that of what is kept for the
    // next start, and what the player has chosen for the window. Nothing that goes wrong here ends the program. The log says it, and the first page as soon as it matters.
    void open(Options& options);
    // The end of the log.
    void close();

private:
    FILE* log_ = nullptr;
};

}  // namespace beyond
