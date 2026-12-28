// The meeting of this game, from the first invitation until somebody goes.
#pragma once

#include <string_view>

#include "net/meeting.h"
#include "net/packets.h"

namespace beyond {

class Session {
public:
    explicit Session(bool pretend = false);
    static bool read_code(std::string_view text, Meeting::Code& code);
    void use(std::unique_ptr<Meeting> meeting);
    Packets* packets() { return packets_.get(); }
    void lost(Meeting::Why why = Meeting::Why::kGone);
    bool active() const;
    bool can() const { return meeting_ != nullptr; }
    void invite(const std::string& name);
    void join(Meeting::Code code, const std::string& name);
    void answer(bool yes);
    void leave();
    void step(double now);
    const char* state() const;
    const char* why() const;
    int code(int place) const;
    std::string friend_name() const;
    bool host() const { return host_; }

private:
    std::unique_ptr<Meeting> meeting_;
    std::unique_ptr<Packets> packets_;
    Meeting::Why failed_ = Meeting::Why::kNothing;
    bool host_ = false, reported_ = false;
};

}  // namespace beyond
