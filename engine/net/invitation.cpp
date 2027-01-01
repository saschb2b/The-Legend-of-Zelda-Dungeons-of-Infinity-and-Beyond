#include "net/invitation.h"

#include <algorithm>
#include <utility>

namespace beyond {
namespace {

class Invitation final : public Meeting {
public:
    Invitation(std::unique_ptr<Meeting> home, std::unique_ptr<Meeting> internet) : home_(std::move(home)), internet_(std::move(internet)) {}
    ~Invitation() override { leave(); }

    bool at_home() const override {
        const auto state = home_->state();
        return state != State::kFailed && (!host_ || state != State::kOff);
    }
    bool online() const override { return internet_ && internet_->state() != State::kFailed; }
    bool can_open_dungeon() const override { return internet_ && internet_->can_open_dungeon(); }
    bool in_dungeon() const override { return internet_ && internet_->in_dungeon(); }
    std::shared_ptr<dungeon::OpenGame> open_dungeon(bool consent, bool willing) override {
        if (!consent || !can_open_dungeon() || in_dungeon() || (state() != State::kOff && state() != State::kFailed)) return {};
        leave();
        return internet_->open_dungeon(consent, willing);
    }
    void allow_internet(bool yes) override {
        if (!internet_) return;
        if (in_dungeon()) {
            allowed_ = yes;
            return;
        }
        const bool retry = yes && host_ && !online();
        if (allowed_ == yes && !retry) return;
        allowed_ = yes;
        if (!yes) internet_->leave();
        else if (host_) internet_->invite(name_, most_, at_home() ? &code_ : nullptr);
        else if (expired_) look_online();
    }

    void invite(const std::string& name, int most, const Code* shared) override {
        if (in_dungeon()) return;
        leave();
        host_ = true;
        name_ = name;
        most_ = std::clamp(most, 2, 4);
        home_->invite(name, most_, shared);
        code_ = home_->code();
        if (allowed_) internet_->invite(name, most_, at_home() ? &code_ : nullptr);
    }
    void join(const Code& code, const std::string& name) override {
        if (in_dungeon()) return;
        leave();
        name_ = name;
        code_ = code;
        host_ = false;
        guest_ = home_.get();
        home_->join(code, name);
    }
    void step(double now) override {
        if (!expired_) home_->step(now);
        // Keep stepping the service even while it closes an old lobby.
        if (internet_) internet_->step(now);
        if (host_) {
            tidy();
            admit(*home_);
            if (allowed_) admit(*internet_);
        } else if (!expired_ && guest_ == home_.get() && internet_) {
            if (until_ < 0) until_ = now + 2.5;
            const auto looking = home_->state();
            const auto reason = home_->why();
            if ((looking == State::kLooking && now >= until_) ||
                (looking == State::kFailed && (reason == Why::kNoGame || reason == Why::kNoConnection || (allowed_ && reason == Why::kBlocked)))) {
                if (allowed_) look_online();
                else {
                    home_->leave();
                    expired_ = true;
                }
            }
        }
    }
    void leave() override {
        home_->leave();
        if (internet_) internet_->leave();
        places_ = {};
        guest_ = nullptr;
        host_ = false;
        until_ = -1;
        expired_ = false;
    }

    State state() const override {
        if (expired_) return State::kFailed;
        if (!host_) return guest_ ? guest_->state() : State::kOff;
        for (auto wanted : {State::kTogether, State::kJoining, State::kKnocking}) if (first(wanted)) return wanted;
        if (at_home()) return State::kOpen;
        return allowed_ ? internet_->state() : State::kFailed;
    }
    Why why() const override {
        if (expired_) return Why::kNoGame;
        if (!host_) return guest_ ? guest_->why() : Why::kNothing;
        if (allowed_ && !at_home()) return internet_->why();
        if (allowed_ && !online()) return Why::kNoConnection;
        return home_->why();
    }
    Code code() const override {
        return host_ && !at_home() && allowed_ ? internet_->code() : code_;
    }
    std::string friend_name() const override {
        if (!host_) return guest_ ? guest_->friend_name() : "";
        return friend_name(first(state()));
    }
    void answer(bool yes) override { answer(first(State::kKnocking), yes); }
    std::unique_ptr<Wire> take_wire() override {
        if (!host_) return guest_ ? guest_->take_wire() : nullptr;
        return take_wire(first(State::kTogether));
    }

    State state(int guest) const override {
        const auto& place = at(guest);
        return place.line ? place.line->state(place.number) : State::kOff;
    }
    std::string friend_name(int guest) const override {
        const auto& place = at(guest);
        return place.line ? place.line->friend_name(place.number) : "";
    }
    unsigned visit(int guest) const override { return visits_[valid(guest) ? guest : 0]; }
    void answer(int guest, bool yes) override {
        const auto& place = at(guest);
        if (place.line) place.line->answer(place.number, yes);
        if (!yes) tidy();
    }
    void part(int guest) override {
        const auto& place = at(guest);
        if (!place.line) return;
        place.line->part(place.number);
        places_[static_cast<size_t>(guest)] = {};
    }
    std::unique_ptr<Wire> take_wire(int guest) override {
        const auto& place = at(guest);
        return place.line ? place.line->take_wire(place.number) : nullptr;
    }

private:
    // The second guest of one line may be the third in the adventure. Nobody moves when the first one goes.
    struct Place {
        Meeting* line = nullptr;
        int number = 0;
        unsigned visit = 0;
    };
    std::array<Place, 4> places_{};
    unsigned visits_[4]{};
    std::unique_ptr<Meeting> home_, internet_;
    Meeting* guest_ = nullptr;
    std::string name_;
    Code code_{};
    int most_ = 0;
    bool host_ = false, allowed_ = false, expired_ = false;
    double until_ = -1;

    void look_online() {
        expired_ = false;
        home_->leave();
        guest_ = internet_.get();
        guest_->join(code_, name_);
    }

    bool valid(int i) const { return i > 0 && i < most_; }
    const Place& at(int i) const { return places_[valid(i) ? static_cast<size_t>(i) : 0]; }
    int first(State wanted) const {
        for (int i = 1; i < most_; ++i) if (state(i) == wanted) return i;
        return 0;
    }
    void tidy() {
        for (auto& place : places_) {
            if (!place.line) continue;
            if (place.line->state(place.number) == State::kOff || place.line->visit(place.number) != place.visit) place = {};
        }
    }
    void admit(Meeting& line) {
        for (int i = 1; i < most_; ++i) {
            if (line.state(i) != State::kKnocking) continue;
            const auto known = [&](const Place& p) { return p.line == &line && p.number == i; };
            if (std::any_of(places_.begin(), places_.end(), known)) continue;
            const int free = first(State::kOff);
            if (!free) line.full(i);
            else {
                places_[static_cast<size_t>(free)] = {&line, i, line.visit(i)};
                ++visits_[free];
            }
        }
    }
};

}  // namespace

std::unique_ptr<Meeting> invitation(std::unique_ptr<Meeting> home, std::unique_ptr<Meeting> internet) {
    if (!home) return internet;
    return std::make_unique<Invitation>(std::move(home), std::move(internet));
}

}  // namespace beyond
