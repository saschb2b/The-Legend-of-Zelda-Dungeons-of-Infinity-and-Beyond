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
    bool at_home() const { return meeting_ && meeting_->at_home(); }
    bool online() const { return meeting_ && meeting_->online(); }
    void allow_internet(bool yes) {
        allowed_ = yes;
        if (meeting_) meeting_->allow_internet(yes);
    }
    bool allowed() const { return allowed_; }
    bool can() const { return meeting_ != nullptr; }
    void invite(const std::string& name, int most);
    void join(Meeting::Code code, const std::string& name, int most);
    void answer(bool yes);
    void answer(int guest, bool yes);
    void part(int guest);
    void leave();
    void step(double now, bool defer_if_ready = false);
    void flush(double now);
    const char* state() const;
    const char* state(int guest) const;
    int visit(int guest) const;
    const char* why() const;
    int code(int place) const;
    std::string friend_name() const;
    std::string friend_name(int place) const;
    void tell(uint32_t word) { if (host_) word_ = word; }
    uint32_t told() const;
    int place() const;
    bool host() const { return host_; }
    bool played() const { return played_; }
    bool waiting_for_knock(double now) const;

private:
    bool active_lobby() const;
    std::unique_ptr<Meeting> meeting_;
    std::unique_ptr<Packets> packets_;
    Meeting::Why failed_ = Meeting::Why::kNothing;
    std::string name_;
    int most_ = 0;
    double opened_ = 0;
    unsigned first_visit_ = 0;
    uint32_t word_ = 0;
    bool allowed_ = false;
    bool host_ = false, played_ = false, reported_ = false, pretend_four_ = false;
};

}  // namespace beyond
