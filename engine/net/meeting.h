// How two find each other. Only after both say yes can the game take the wire, once.
#pragma once

#include <array>
#include <memory>
#include <string>

#include "net/wire.h"

namespace beyond {

struct Meeting {
    enum class State { kOff, kAsking, kOpen, kLooking, kKnocking, kJoining, kTogether, kFailed };
    enum class Why { kNothing, kNotInThisProgram, kNoConnection, kNoAnswer, kNoGame, kOtherVersion, kFull, kRefused, kGone, kRuntime };
    struct Code { std::array<std::uint8_t, 4> things; };  // each 0 to 11
    virtual ~Meeting() = default;
    virtual void step(double now) = 0;  // seconds
    virtual void invite(const std::string& name) = 0;
    virtual void join(const Code& code, const std::string& name) = 0;
    virtual void answer(bool yes) = 0;
    virtual void leave() = 0;
    virtual State state() const = 0;
    virtual Why why() const = 0;
    virtual Code code() const = 0;
    virtual std::string friend_name() const = 0;  // at most 12 letters that the font has
    virtual std::unique_ptr<Wire> take_wire() = 0;
};

}  // namespace beyond
