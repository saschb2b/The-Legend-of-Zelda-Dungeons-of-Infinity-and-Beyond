#include "net/session.h"

#include <charconv>
#include <utility>

#include "core/log.h"

namespace beyond {

namespace {

// --together-test: a friend who knocks after three seconds, or lets us in with the right code.
class Pretend final : public Meeting {
public:
    void step(double) override {
        if (wait_ == 0 || --wait_ > 0) return;
        switch (state_) {
        case State::kAsking: begin(State::kOpen, 180); break;
        case State::kOpen: begin(State::kKnocking); break;
        case State::kLooking:
            if (code_.things == kCode.things) begin(State::kJoining, 60);
            else begin(State::kFailed, 0, Why::kNoGame);
            break;
        case State::kJoining: begin(State::kTogether); break;
        default: break;
        }
    }
    void invite(const std::string&) override {
        code_ = kCode;
        begin(State::kAsking, 30);
    }
    void join(const Code& code, const std::string&) override {
        code_ = code;
        begin(State::kLooking, 30);
    }
    void answer(bool yes) override {
        if (state_ != State::kKnocking) return;
        if (yes) begin(State::kJoining, 30);
        else begin(State::kOpen, 180);
    }
    void leave() override { begin(State::kOff); }
    State state() const override { return state_; }
    Why why() const override { return why_; }
    Code code() const override { return code_; }
    std::string friend_name() const override {
        return state_ == State::kKnocking || state_ == State::kJoining || state_ == State::kTogether ? "Robin" : "";
    }
    std::unique_ptr<Wire> take_wire() override { return {}; }

private:
    static constexpr Code kCode{{3, 7, 0, 11}};
    State state_ = State::kOff;
    Why why_ = Why::kNothing;
    Code code_{};
    int wait_ = 0;

    void begin(State state, int wait = 0, Why why = Why::kNothing) {
        state_ = state;
        why_ = why;
        wait_ = wait;
    }
};

}  // namespace

Session::Session(bool pretend) {
    if (pretend) meeting_ = std::make_unique<Pretend>();
}

bool Session::read_code(std::string_view text, Meeting::Code& code) {
    if (text.substr(0, 5) != "join:") return false;
    text.remove_prefix(5);
    for (size_t n = 0; n < code.things.size(); n++) {
        const size_t end = text.find('-');
        if ((end == text.npos) != (n == 3)) return false;
        const auto word = text.substr(0, end);
        if (word.empty()) return false;
        const auto read = std::from_chars(word.data(), word.data() + word.size(), code.things[n]);
        if (read.ec != std::errc{} || read.ptr != word.data() + word.size() || code.things[n] > 11) return false;
        if (end != text.npos) text.remove_prefix(end + 1);
    }
    return true;
}

void Session::use(std::unique_ptr<Meeting> meeting) { meeting_ = std::move(meeting); }

void Session::invite(const std::string& name) {
    failed_ = Meeting::Why::kNothing;
    if (!meeting_) failed_ = Meeting::Why::kNotInThisProgram;
    else {
        host_ = true;
        meeting_->invite(name);
    }
}

void Session::join(Meeting::Code code, const std::string& name) {
    host_ = false;
    failed_ = Meeting::Why::kNothing;
    if (!meeting_) failed_ = Meeting::Why::kNotInThisProgram;
    else meeting_->join(code, name);
}

void Session::answer(bool yes) {
    if (meeting_ && host_) meeting_->answer(yes);
}

void Session::leave() {
    host_ = reported_ = false;
    failed_ = Meeting::Why::kNothing;
    packets_.reset();
    if (meeting_) meeting_->leave();
}

void Session::step(double now) {
    if (!meeting_) return;
    meeting_->step(now);
    if (host_ && !reported_ && code(0) >= 0) {
        log_line("Together: code %d-%d-%d-%d", code(0), code(1), code(2), code(3));
        reported_ = true;
    }
    if (!packets_ && meeting_->state() == Meeting::State::kTogether) {
        if (auto wire = meeting_->take_wire()) packets_ = std::make_unique<Packets>(std::move(wire), host_, now);
    }
    if (packets_) {
        packets_->step(now);
        if (packets_->gone()) lost(packets_->other_version() ? Meeting::Why::kOtherVersion : Meeting::Why::kGone);
    }
}

void Session::lost(Meeting::Why reason) {
    leave();
    failed_ = reason;
    log_line("Together: %s", why());
}

bool Session::active() const {
    if (packets_) return true;
    const auto state = meeting_ ? meeting_->state() : Meeting::State::kOff;
    return state != Meeting::State::kOff && state != Meeting::State::kFailed;
}

const char* Session::state() const {
    constexpr const char* names[] = {"off", "asking", "open", "looking", "knocking", "joining", "together", "failed"};
    if (failed_ != Meeting::Why::kNothing) return "failed";
    if (packets_ && packets_->silent()) return "silent";
    return meeting_ ? names[static_cast<int>(meeting_->state())] : "off";
}

const char* Session::why() const {
    constexpr const char* names[] = {"", "not_here", "no_connection", "no_answer", "no_game", "other_version", "full", "refused", "gone", "runtime"};
    const auto reason = failed_ == Meeting::Why::kNothing && meeting_ ? meeting_->why() : failed_;
    return names[static_cast<int>(reason)];
}

int Session::code(int place) const {
    if (!meeting_ || place < 0 || place >= 4) return -1;
    const auto state = meeting_->state();
    if (state == Meeting::State::kOff || state == Meeting::State::kAsking || state == Meeting::State::kFailed) return -1;
    return meeting_->code().things[static_cast<size_t>(place)];
}

std::string Session::friend_name() const { return meeting_ ? meeting_->friend_name() : ""; }

}  // namespace beyond
