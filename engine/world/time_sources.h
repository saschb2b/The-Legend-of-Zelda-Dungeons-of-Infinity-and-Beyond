// Functions that scripts want to have called after some time, again and again if they like: GameMaker's time sources.
#pragma once

#include <memory>
#include <vector>

#include "script/value.h"

namespace beyond {

class World;

struct TimeSource {
    enum Units { kSeconds = 0, kFrames = 1 };
    enum State { kInitial = 0, kActive = 1, kPaused = 2, kStopped = 3 };

    int id = 0;
    double period = 1;               // in its units
    Units units = kFrames;
    Value function;
    Value arguments;                 // an array, or undefined
    int repetitions = 1;             // -1: for ever
    int done = 0;                    // so often it was called since it began
    double left = 0;                 // until the next call
    State state = kInitial;
};

class TimeSources {
public:
    TimeSource& make();
    // nullptr if there is none.
    TimeSource* find(int id);
    void start(TimeSource& source);
    // One step. Calls every function whose time has come.
    void step(World& world);

private:
    friend struct WholeState;
    std::vector<std::unique_ptr<TimeSource>> sources_;  // by their number
};

}  // namespace beyond
