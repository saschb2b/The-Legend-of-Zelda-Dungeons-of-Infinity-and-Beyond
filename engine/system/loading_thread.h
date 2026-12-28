// Windows, the Switch and iOS wait for the network while they load. So there it happens in a thread of its own, and this lies between it and the
// game. How the thread does it is in a file of each system: it brings load().
#pragma once

#include <SDL.h>

#include <vector>

#include "system/connection.h"

namespace beyond {

// What both threads know. The one that loads may still wait for a server when nobody is interested any more, so it holds it, too.
struct Download::Connection::System {
    System() : lock_(SDL_CreateMutex()), taken_(SDL_CreateCond()) {}
    ~System() {
        SDL_DestroyCond(taken_);
        SDL_DestroyMutex(lock_);
    }
    System(const System&) = delete;
    System& operator=(const System&) = delete;

    Request request;  // It does not change any more.

    // For the thread. What the server has said before the first byte.
    void say(const Answer& said);
    // The next bytes. If too many of them wait to be taken, it waits, too. False if nobody is interested any more.
    bool put(const uint8_t* bytes, size_t count);
    bool is_wanted();
    // Nothing comes after this.
    void end(Problem reason);

    // For the game.
    size_t take(uint8_t* to, size_t most, Connection& connection);
    void leave();
    SDL_Thread* thread = nullptr;

private:
    SDL_mutex* const lock_;  // for everything that follows
    SDL_cond* const taken_;  // somebody has taken bytes or has gone
    std::vector<uint8_t> bytes_;
    size_t begin_ = 0;       // those before it were taken
    Answer answer_;
    Problem problem_ = Problem::kNone;
    bool ended_ = false, left_ = false;
};

// Loads what `system` asks for, and only returns when that is over. Gives what went wrong.
Download::Problem load(Download::Connection::System& system);

}  // namespace beyond
