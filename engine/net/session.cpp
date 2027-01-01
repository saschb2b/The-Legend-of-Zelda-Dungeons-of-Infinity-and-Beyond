#include "net/session.h"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <utility>

#include <SDL_stdinc.h>

#include "core/log.h"

namespace beyond {

namespace {

// --together-test: a friend who knocks after three seconds, or lets us in with the right code.
class Pretend final : public Meeting {
public:
    explicit Pretend(bool four) : last_(four ? 3 : 1) {}
    bool at_home() const override { return !home_.empty(); }
    bool online() const override { return home_ != "local" && home_ != "denied" && why_ != Why::kNoConnection; }
    void allow_internet(bool yes) override {
        if (yes && state_ == State::kOpen && home_ == "retry") why_ = why_ == Why::kNoConnection ? Why::kNothing : Why::kNoConnection;
        if (yes && state_ == State::kFailed && why_ == Why::kNoGame) begin(State::kLooking, 30);
    }

    void step(double) override {
        if (wait_ == 0 || --wait_ > 0) return;
        switch (state_) {
        case State::kAsking: begin(State::kOpen, 180); break;
        case State::kOpen:
        case State::kTogether:
            if (next_ > last_) break;
            for (int i = 1; i <= last_; ++i) {
                if (places_[i] != State::kOff) continue;
                visitor_ = i;
                names_[i] = friends_[next_++];
                ++visits_[i];
                places_[i] = State::kKnocking;
                begin(State::kKnocking);
                break;
            }
            break;
        case State::kLooking:
            if (home_ == "denied") begin(State::kFailed, 0, Why::kPermission);
            else if (code_.things == kCode.things) begin(State::kJoining, 60);
            else begin(State::kFailed, 0, Why::kNoGame);
            break;
        case State::kJoining:
            if (visitor_) places_[visitor_] = State::kTogether;
            begin(State::kTogether, visitor_ && next_ <= last_ ? 180 : 0);
            break;
        default: break;
        }
    }
    void invite(const std::string&, int, const Code*) override {
        leave();
        code_ = kCode;
        begin(State::kAsking, 30);
    }
    void join(const Code& code, const std::string& name) override {
        leave();
        code_ = code;
        std::copy(std::begin(friends_), std::end(friends_), names_);
        names_[0] = "Robin";
        names_[1] = "Iris";
        names_[last_ == 3 ? 2 : 1] = name;
        begin(State::kLooking, home_ == "local" ? 60 : 30);
    }
    void answer(bool yes) override { answer(visitor_, yes); }
    void answer(int guest, bool yes) override {
        if (guest != visitor_ || state_ != State::kKnocking) return;
        if (!yes) return part(guest);
        places_[guest] = State::kJoining;
        begin(State::kJoining, 30);
    }
    unsigned visit(int guest) const override { return guest > 0 && guest <= last_ ? visits_[guest] : 0; }
    void part(int guest) override {
        if (state(guest) == State::kOff) return;
        places_[guest] = State::kOff;
        names_[guest].clear();
        if (guest != visitor_ && state_ != State::kTogether) return;
        if (last_ == 1) next_ = 1;
        const bool any = std::find(std::begin(places_), std::end(places_), State::kTogether) != std::end(places_);
        begin(any ? State::kTogether : State::kOpen, next_ <= last_ ? 180 : 0);
    }
    void leave() override {
        for (auto& place : places_) place = State::kOff;
        for (auto& name : names_) name.clear();
        next_ = 1;
        visitor_ = 0;
        begin(State::kOff);
    }
    State state() const override {
        for (const auto place : places_) if (place == State::kTogether) return place;
        return state_;
    }
    State state(int guest) const override {
        if (guest < 1 || guest > last_) return State::kOff;
        if (!visitor_ && state_ == State::kTogether) return State::kTogether;
        return places_[guest];
    }
    Why why() const override { return why_; }
    Code code() const override { return code_; }
    std::string friend_name() const override { return names_[visitor_]; }
    std::string friend_name(int guest) const override { return guest >= 0 && guest <= last_ ? names_[guest] : ""; }
    std::unique_ptr<Wire> take_wire() override { return {}; }

private:
    static constexpr Code kCode{{3, 7, 0, 11}};
    static constexpr const char* friends_[] = {"", "Robin", "Iris", "Finn"};
    std::string names_[4];
    State places_[4]{};
    unsigned visits_[4]{};
    const int last_;
    const std::string home_ = SDL_getenv("BEYOND_TEST_HOME") ? SDL_getenv("BEYOND_TEST_HOME") : "";
    int visitor_ = 0, next_ = 1, wait_ = 0;
    State state_ = State::kOff;
    Why why_ = Why::kNothing;
    Code code_{};

    void begin(State state, int wait = 0, Why why = Why::kNothing) {
        state_ = state;
        why_ = why;
        wait_ = wait;
    }
};

}  // namespace

Session::Session(bool pretend) {
    if (!pretend) return;
    const char* home = SDL_getenv("BEYOND_TEST_HOME");
    if (home && std::string_view(home) == "off") return;  // test the pages of a copy without network play
    const char* four = SDL_getenv("BEYOND_TEST_FOUR");
    pretend_four_ = four && std::string_view(four) == "1";
    meeting_ = std::make_unique<Pretend>(pretend_four_);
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

void Session::invite(const std::string& name, int most, bool private_code) {
    if (meeting_ && meeting_->in_dungeon()) return;
    played_ = reported_ = false;
    private_code_ = private_code;
    most_ = most;
    failed_ = Meeting::Why::kNothing;
    if (!meeting_) failed_ = Meeting::Why::kNotInThisProgram;
    else {
        host_ = true;
        name_ = name;
        meeting_->invite(name, most_);
        first_visit_ = meeting_->visit(1);
    }
}

void Session::join(Meeting::Code code, const std::string& name, int most) {
    if (meeting_ && meeting_->in_dungeon()) return;
    most_ = most;
    host_ = false;
    name_ = name;
    failed_ = Meeting::Why::kNothing;
    if (!meeting_) failed_ = Meeting::Why::kNotInThisProgram;
    else meeting_->join(code, name);
}

int Session::place() const {
    if (host_ || !active()) return 0;
    return packets_ ? packets_->place() : pretend_four_ ? 2 : 1;
}

uint32_t Session::told() const {
    // All four in the test game have arrived. The host has no visit number, each guest is on the first visit.
    if (pretend_four_ && !host_ && meeting_->state() == Meeting::State::kTogether) return 0x07070703u;
    return packets_ && packets_->ready() ? packets_->told() : word_;
}

void Session::answer(bool yes) {
    if (meeting_ && host_) meeting_->answer(yes);
}

void Session::answer(int guest, bool yes) {
    if (meeting_ && host_ && guest >= 1 && guest <= 3) meeting_->answer(guest, yes);
}

void Session::part(int guest) {
    if (!meeting_ || !host_ || guest < 1 || guest > 3) return;
    if (packets_ && packets_->connected(guest)) {
        packets_->part(guest);
        if (packets_->gone()) packets_.reset();
    }
    meeting_->part(guest);
}

void Session::leave() {
    word_ = 0;
    name_.clear();
    host_ = played_ = reported_ = false;
    failed_ = Meeting::Why::kNothing;
    packets_.reset();
    if (meeting_) meeting_->leave();
}

// Even a knock that the host refused shows that the invitation got through.
bool Session::waiting_for_knock(double now) const {
    return host_ && reported_ && !played_ && at_home() && now - opened_ >= 10 && meeting_->visit(1) == first_visit_;
}

void Session::step(double now, bool defer_if_ready) {
    if (!meeting_) return;
    meeting_->step(now);
    if (host_ && !reported_ && code(0) >= 0) {
        if (!private_code_) log_line("Together: code %d-%d-%d-%d", code(0), code(1), code(2), code(3));
        opened_ = now;
        reported_ = true;
    }
    if (host_) {
        for (int i = 1; i < most_; ++i) {
            if (meeting_->state(i) != Meeting::State::kTogether) continue;
            if (auto wire = meeting_->take_wire(i)) {
                played_ = true;
                if (packets_) packets_->add(i, std::move(wire), now);
                else packets_ = std::make_unique<Packets>(std::move(wire), true, now, i, most_);
            }
        }
        if (packets_) {
            packets_->tell(word_);
            for (int i = 0; i < 4; ++i) packets_->name(i, friend_name(i));
        }
    } else if (!packets_ && meeting_->state() == Meeting::State::kTogether) {
        if (auto wire = meeting_->take_wire()) packets_ = std::make_unique<Packets>(std::move(wire), false, now, 1, most_);
    }
    if (!packets_) return;
    packets_->step(now, defer_if_ready);
    if (host_) {
        bool any = false;
        for (int i = 1; i < most_; ++i) {
            if (packets_->connected(i)) {
                any = true;
                continue;
            }
            const auto state = meeting_->state(i);
            if (state == Meeting::State::kTogether || state == Meeting::State::kFailed) meeting_->part(i);
        }
        // The last guest has gone. The host can play on and show the same invitation again.
        if (!any && active_lobby()) {
            packets_.reset();
            return;
        }
    }
    if (packets_->gone()) lost(packets_->other_version() ? Meeting::Why::kOtherVersion : Meeting::Why::kGone);
}

void Session::flush(double now) {
    if (packets_ && packets_->flush(now) && meeting_) meeting_->step(now);
}

void Session::lost(Meeting::Why reason) {
    leave();
    failed_ = reason;
    log_line("Together: %s", why());
}

bool Session::active() const { return packets_ || active_lobby(); }

bool Session::active_lobby() const {
    const auto state = meeting_ ? meeting_->state() : Meeting::State::kOff;
    return state != Meeting::State::kOff && state != Meeting::State::kFailed;
}

static const char* state_name(Meeting::State state) {
    constexpr const char* names[] = {"off", "asking", "open", "looking", "knocking", "joining", "together", "failed"};
    return names[static_cast<int>(state)];
}

int Session::visit(int guest) const {
    if (!meeting_ || !host_ || guest < 1 || guest > 3) return 0;
    return static_cast<int>(meeting_->visit(guest) & 63);
}

const char* Session::state(int guest) const {
    if (!meeting_ || (!host_ && !pretend_four_) || guest < 1 || guest > 3) return "off";
    return state_name(meeting_->state(guest));
}

const char* Session::state() const {
    if (failed_ != Meeting::Why::kNothing) return "failed";
    if (packets_ && packets_->silent()) return "silent";
    return meeting_ ? state_name(meeting_->state()) : "off";
}

const char* Session::why() const {
    return why(failed_ == Meeting::Why::kNothing && meeting_ ? meeting_->why() : failed_);
}

const char* Session::why(Meeting::Why reason) {
    constexpr const char* names[] = {"", "not_here", "no_connection", "no_answer", "no_game", "other_version", "full", "refused", "gone", "runtime", "blocked", "permission"};
    return names[static_cast<int>(reason)];
}

int Session::code(int place) const {
    if (!meeting_ || place < 0 || place >= 4) return -1;
    const auto state = meeting_->state();
    if (state == Meeting::State::kOff || state == Meeting::State::kAsking || state == Meeting::State::kFailed) return -1;
    return meeting_->code().things[static_cast<size_t>(place)];
}

std::string Session::friend_name(int place) const {
    if (!meeting_ || place < 0 || place > 3) return {};
    if (host_) return place == 0 ? name_ : meeting_->friend_name(place);
    if (pretend_four_) return meeting_->friend_name(place);
    if (packets_ && !packets_->name(place).empty()) return packets_->name(place);
    return place == 0 ? friend_name() : "";
}

std::string Session::friend_name() const { return meeting_ ? meeting_->friend_name() : ""; }

}  // namespace beyond
