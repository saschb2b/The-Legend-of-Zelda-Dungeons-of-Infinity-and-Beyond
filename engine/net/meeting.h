// How friends find each other. Only after both say yes can the game take the wire, once.
#pragma once

#include <array>
#include <memory>
#include <string>

#include "net/wire.h"

namespace beyond {

namespace dungeon { class OpenGame; }

struct Meeting {
    enum class State { kOff, kAsking, kOpen, kLooking, kKnocking, kJoining, kTogether, kFailed };
    enum class Why { kNothing, kNotInThisProgram, kNoConnection, kNoAnswer, kNoGame, kOtherVersion, kFull, kRefused, kGone, kRuntime, kBlocked, kPermission };
    struct Code { std::array<std::uint8_t, 4> things; };  // each 0 to 11
    virtual ~Meeting() = default;
    virtual void step(double now) = 0;  // seconds
    virtual bool at_home() const { return false; }
    virtual bool online() const { return true; }
    virtual void allow_internet(bool) {}
    // Availability is a build capability. This separate consent never permits a friend search.
    virtual bool can_open_dungeon() const { return false; }
    virtual std::shared_ptr<dungeon::OpenGame> open_dungeon(bool, bool) { return {}; }
    virtual bool in_dungeon() const { return false; }
    virtual void invite(const std::string& name, int most, const Code* shared = nullptr) = 0;  // including the host
    virtual void join(const Code& code, const std::string& name) = 0;
    virtual void answer(bool yes) = 0;
    virtual void leave() = 0;
    virtual State state() const = 0;
    virtual Why why() const = 0;
    virtual Code code() const = 0;
    virtual std::string friend_name() const = 0;  // at most 12 letters that the font has
    virtual std::unique_ptr<Wire> take_wire() = 0;

    // At the host, places 1 to 3 keep their numbers. A free place is off. A broken line stays failed until part().
    // A meeting for just two has one guest, at place 1.
    virtual State state(int guest) const {
        if (guest != 1) return State::kOff;
        const State one = state();
        return one == State::kKnocking || one == State::kJoining || one == State::kTogether ? one : State::kOff;
    }
    // Increment once on a new knock, even if the name is the same. A late Yes must not admit another guest.
    virtual unsigned visit(int) const { return 0; }
    virtual std::string friend_name(int guest) const { return guest == 1 ? friend_name() : ""; }
    virtual void answer(int guest, bool yes) { if (guest == 1) answer(yes); }
    virtual std::unique_ptr<Wire> take_wire(int guest) { return guest == 1 ? take_wire() : nullptr; }
    virtual void full(int guest) { answer(guest, false); }
    virtual void part(int guest) { if (guest == 1) leave(); }
};

}  // namespace beyond
