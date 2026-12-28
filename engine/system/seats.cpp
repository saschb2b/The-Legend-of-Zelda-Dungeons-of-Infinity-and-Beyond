#include "system/seats.h"

#include <algorithm>
#include <utility>

#include "system/controllers.h"
#include "system/keyboard.h"

namespace beyond {

namespace {

constexpr int kSame = 3;            // steps, in which a second press may be an echo of the first one
constexpr int kTogether = 10 * 60;  // in which two things that are used have two people,
constexpr int kBusy = 60;           // and in which that is so although somebody only walks with one of them
constexpr int kBack = 4 * 60;       // so soon the first one notices that somebody else moves his hero
constexpr int kInMenu = 60;         // after so many without an adventure another one begins

}  // namespace

void Seats::give(int player, int slot) {
    if (player <= 0 || player >= kMost) return;
    int& his = slots_[static_cast<size_t>(player)];
    const bool goes = slot == kNone && his != kNone;
    his = slot;
    if (goes && !several()) age_ = kNever, former_ = kNone;  // whoever is alone now may have been alone all the time
    pressed_.slot = newcomer_ = kNone;
}

int Seats::player_of(int slot) const {
    for (int player = 1; player < kMost; player++) {
        if (slot >= 0 && slots_[static_cast<size_t>(player)] == slot) return player;
    }
    return 0;
}

bool Seats::several() const {
    return std::any_of(slots_.begin(), slots_.end(), [](int slot) { return slot != kNone; });
}

template <typename Asks>
bool Seats::any_of_theirs(Asks asks) const {
    return asks(hand_) || std::any_of(slots_.begin(), slots_.end(), asks);
}

// Whether nobody has this in his hands, and what is pressed there says that somebody has come.
bool Seats::is_further(int slot) const {
    if (is_apart_ || slot < 0 || slot == hand_ || slot == taken_up_ || player_of(slot) > 0) return false;
    if (slot != kKeys && several()) return true;
    if (!is_open_ || in_page_ || hand_ == kNone) return false;
    if (slot != kKeys && hand_ != kKeys) return true;
    return are_apart_ && age_ < kTogether && (slot == kKeys || (beside_keys_ >> slot & 1) != 0);
}

bool Seats::is_down(const Controllers& controllers, int button) const {
    return any_of_theirs([&](int slot) { return controllers.value(slot, button) > 0.1; });  // a trigger comes slowly, and not equally fast everywhere
}

// What the first one has in his hands, and since when.
void Seats::follow(const Controllers& controllers, const Keyboard& keyboard, int hand) {
    const bool was_open = is_open_;
    closed_ = was_open ? 0 : std::min(closed_ + 1, kNever);
    is_open_ = std::exchange(opens_, false);
    in_page_ = std::exchange(opens_page_, false);
    are_apart_ = !controllers.are_built_in() && !controllers.any_types();
    plays_ = keyboard.plays();
    since_ = std::min(since_ + 1, kNever);
    const int now = hand == kKeys || controllers.connected(hand) ? hand : kNone;
    if (now != hand_) {
        former_ = was_open && age_ < kNever && !in_page_ ? hand_ : kNone;
        hand_ = now;
        age_ = kNever;
        since_ = 0;
    } else if (is_open_ && closed_ > kInMenu && now == kKeys) {
        age_ = kNever;
    }
    const bool uses = !in_page_ && (now == kKeys ? is_open_ && plays_ : controllers.count_down(now) > 0);
    age_ = uses ? 0 : std::min(age_ + 1, kNever);
    // Some systems make keys of what somebody presses on a controller. Then it is not at rest.
    for (int slot = 0; keyboard.pressed(Keyboard::kAnyKey) && slot < Controllers::kSlots; slot++) {
        const uint32_t bit = 1u << slot;
        if (controllers.count_down(slot) == 0 && !controllers.moves(slot)) beside_keys_ |= bit;
        else beside_keys_ &= ~bit;
    }
}

void Seats::take_up(int slot) {
    taken_up_ = hand_ = slot;
    age_ = 0;
    former_ = kNone;
}

// Somebody else has taken the hero of the first one over while he did nothing.
bool Seats::is_back(int slot) const { return is_open_ && slot == former_ && since_ <= kBack && hand_ != kNone; }

// Somebody has shown that he is there. He is the first one if that one has nothing else, or if he is back.
void Seats::come(int slot) {
    const bool is_his = is_open_ ? is_back(slot) : hand_ == kNone || hand_ == kKeys;
    if (is_open_) newcomer_ = is_his ? hand_ : slot;
    else knocks_ = !is_his;
    if (newcomer_ >= 0 && newcomer_ < Controllers::kSlots) beside_keys_ |= 1u << newcomer_;  // the keys do not come of it
    if (is_his) take_up(slot);
}

// Whoever is alone goes on with keys instead of a controller, or the other way round.
bool Seats::walk_off(const Controllers& controllers, const Keyboard& keyboard) {
    if (several()) return false;
    for (int slot = 0; slot <= Controllers::kSlots; slot++) {
        const int one = slot < Controllers::kSlots ? slot : kKeys;
        const bool walks = one == kKeys ? keyboard.walks() : hand_ == kKeys && controllers.walks(one);
        if (!walks || !is_further(one) || (age_ < kBusy && !is_back(one))) continue;
        if (is_back(one)) {
            come(one);
            return true;
        }
        const int before = age_ < kNever ? hand_ : kNone;
        take_up(one);
        former_ = before;
        since_ = 0;
        return true;
    }
    return false;
}

// Some systems show one controller twice, by its own driver and by that of a store. Then a button comes on both at nearly the same time, and nobody new is
// there. It may even be another button, for they don't agree where A is. So a press on a further one only counts when nothing begins on all that somebody has
// for some steps before and after it. A key may also come of a stick, at any place on its way. So no stick may move either, unless he has played with keys just
// before and that is somebody else's stick.
void Seats::begin_step(const Controllers& controllers, const Keyboard& keyboard, int hand) {
    follow(controllers, keyboard, hand);
    newcomer_ = taken_up_ = kNone;
    knocks_ = false;
    const bool begins = any_of_theirs([&](int slot) { return slot == kKeys ? keyboard.pressed(Keyboard::kAnyKey) : controllers.begun(slot); });
    const bool moves = any_of_theirs([&](int slot) { return controllers.moves(slot); });
    quiet_ = begins ? 0 : quiet_ + 1;
    still_ = begins || moves ? 0 : still_ + 1;
    if (walk_off(controllers, keyboard)) {
        pressed_.slot = kNone;
        return;
    }
    if (pressed_.slot != kNone) {
        const int slot = pressed_.slot;
        const bool is_there = slot == kKeys ? calm() > 0 : quiet_ > 0 && controllers.connected(slot) && !is_down(controllers, pressed_.button);
        const bool counts = is_there && is_further(slot);
        if (counts && ++pressed_.age < kSame) return;
        pressed_.slot = kNone;
        if (counts) come(slot);
        return;
    }
    if (calm() > kSame && is_further(kKeys) && keyboard.plays(true)) pressed_ = {kKeys, 0, 0};
    for (int slot = 0; quiet_ > kSame && slot < Controllers::kSlots; slot++) {
        if (!is_further(slot) || !controllers.connected(slot)) continue;
        for (int button = Controllers::kFirstButton; button <= Controllers::kLastButton; button++) {
            if (controllers.pressed(slot, button) && !is_down(controllers, button)) pressed_ = {slot, button, 0};
        }
    }
}

}  // namespace beyond
