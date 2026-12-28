// The benchmark while it goes on: what the program does for the scripts that lead through it (NovaBench.gml), and what it keeps for the page
// with the result.
//
// Meanwhile nothing that happens may stay. The save folder takes no changes (Files::seal), the view keeps its quality whatever the pictures
// take (QualityChoice::hold), and afterwards the game's dice lie as they did before.
#pragma once

#include <string>
#include <vector>

#include "core/random.h"
#include "library/benchmark.h"
#include "view/steady_time.h"

namespace beyond {

struct Engine;

struct Journey {
    bool is_on = false;
    Benchmark benchmark;      // stays until the next one, for its page
    Drawn drawn;              // how the rooms were drawn at last,
    std::string looks;        // in words: "High in HDR, rooms in 1280x960"
    std::vector<int> names;   // the numbers of the texts that are the names of its places, -1 for a name that is none
    Verdict verdict;
    SteadyTime time;          // that a picture of the last place takes
    bool times_flat = false;  // The next one is drawn again and again for that. The HD-2D view and the place of the title do that by themselves
    Random random;            // the game's, before

    // For the log, the standard output and whoever wants to send it: what it was, a table of all places, and the verdict. All of it is English.
    std::vector<std::string> lines(Engine& engine) const;
};

}  // namespace beyond
