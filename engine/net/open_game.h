// The same game runs on an isolated test socket or the meeting's public line.
// Step it while waiting and after leave() until stopped. The meeting owns any
// outstanding service operations and ticks those even after the game lets go.
#pragma once

#include "net/meeting.h"
#include "net/open_peer.h"

namespace beyond::dungeon {

class OpenGame {
public:
    virtual ~OpenGame() = default;
    virtual void step(Pose pose) = 0;
    virtual void leave() = 0;
    virtual void mark(uint32_t) {}  // the test service alone knows the staged stops

    Peer player;
    Meeting::Why why = Meeting::Why::kNothing;
    bool stopped = false, previous_seal = false, leaving = false;
};

}  // namespace beyond::dungeon
