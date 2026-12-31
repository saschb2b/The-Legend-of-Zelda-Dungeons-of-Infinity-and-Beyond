#include "system/seats.h"

#include <algorithm>
#include <utility>

#include "system/controllers.h"
#include "system/keyboard.h"

namespace beyond {

namespace {

constexpr int kSame = 3;            // steps, in which a second press may be an echo of the first one
constexpr int kBusy = 60;           // in which two things that are used have two people: nobody changes from one to the other as fast as that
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
    if (shared_ != kNone && (slot == shared_ || (hand_ == kNone && slot != kKeys))) return false;
    // What the first one had before he touched the keys is still his.
    if (slot != kKeys && several()) return slot != former_ || hand_ != kKeys;
    if (!is_open_ || in_page_ || hand_ == kNone) return false;
    const bool are_two = age_ < kBusy || (is_guest_ && is_back(slot));
    if (slot != kKeys && hand_ != kKeys) return (slot != touch_ && hand_ != touch_) || are_two;
    return are_apart_ && are_two && (slot == kKeys || (beside_keys_ >> slot & 1) != 0);
}

bool Seats::is_down(const Controllers& controllers, int button) const {
    return any_of_theirs([&](int slot) { return controllers.value(slot, button) > 0.1; });  // a trigger comes slowly, and not equally fast everywhere
}

uint32_t Seats::bit_of(int slot) { return 1u << (slot == kKeys ? static_cast<int>(Controllers::kSlots) : slot); }

// What the first one has in his hands, and since when.
void Seats::follow(const Controllers& controllers, const Keyboard& keyboard, int hand) {
    const bool was_open = is_open_;
    closed_ = was_open ? 0 : std::min(closed_ + 1, kNever);
    is_open_ = std::exchange(opens_, false);
    in_page_ = std::exchange(opens_page_, false);
    are_apart_ = !controllers.are_built_in() && !controllers.any_types();
    plays_ = keyboard.plays();
    touch_ = kNone;
    for (int slot = 0; slot < Controllers::kSlots; slot++) {
        if (controllers.is_touch(slot)) touch_ = slot;
    }
    // Keep his real controller in hand for invitations and joins while the game reads the buttons on the screen.
    shared_ = controllers.shares_touch() ? touch_ : kNone;
    if (shared_ != kNone && hand == shared_) hand = hand_ == kKeys ? kNone : hand_;
    since_ = std::min(since_ + 1, kNever);
    if (closed_ > kInMenu && !several()) used_ = 0;
    const int now = hand == kKeys || controllers.connected(hand) ? hand : kNone;
    if (now != hand_) {
        offered_ = kNone;
        is_guest_ = now != kNone && now != kKeys && now != touch_ && !(used_ & bit_of(now));
        former_ = was_open && age_ < kNever && !in_page_ ? hand_ : kNone;
        hand_ = now;
        age_ = kNever;
        since_ = 0;
        if (is_open_ && now != kNone) used_ |= bit_of(now);
    } else if (is_open_ && closed_ > kInMenu && now == kKeys) {
        age_ = kNever;
    }
    const bool uses = !in_page_ && (now == kKeys ? is_open_ && plays_ : controllers.count_down(now) > 0);
    age_ = uses ? 0 : std::min(age_ + 1, kNever);
    if (is_open_ && uses) used_ |= bit_of(now);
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

// Whoever had the hero before walks on with him: then somebody else had only taken him over.
bool Seats::walk_back(const Controllers& controllers, const Keyboard& keyboard) {
    if (several()) return false;
    for (int slot = 0; slot <= Controllers::kSlots; slot++) {
        const int one = slot < Controllers::kSlots ? slot : kKeys;
        const bool walks = one == kKeys ? keyboard.walks() : (hand_ == kKeys || hand_ == touch_ || one == touch_) && controllers.walks(one);
        if (!walks || !is_further(one) || !is_back(one)) continue;
        come(one);
        return true;
    }
    return false;
}

void Seats::invite(const Controllers& controllers, const Keyboard& keyboard) {
    shows_ = std::exchange(invites_, false) && is_open_ && !in_page_ && !is_apart_ && !several();
    if (closed_ > kInMenu || several() || is_apart_) {
        seen_ = 0;
        offered_ = kNone;
    }
    if (!controllers.connected(offered_) || --left_ <= 0) offered_ = kNone;

    // Two independent presses distinguish a spare controller from a second driver for the first one.
    const bool begins = hand_ == kKeys ? keyboard.pressed(Keyboard::kAnyKey) : controllers.begun(hand_);
    for (int slot = 0; slot < Controllers::kSlots; slot++) {
        const uint32_t bit = 1u << slot;
        int& presses = separate_[static_cast<size_t>(slot)];
        if (!controllers.connected(slot) || slot == hand_) {
            presses = 0;
            seen_ &= ~bit;
            continue;
        }
        if (quiet_ <= kSame && (controllers.count_down(slot) || controllers.moves(slot))) {
            presses = 0;
        } else if (begins && presses < 2) presses++;
        if (!shows_ || hand_ == kNone || offered_ != kNone || ((seen_ | used_) & bit) || controllers.is_touch(slot)) continue;
        if (hand_ == kKeys ? !are_apart_ : !controllers.is_touch(hand_) && (presses < 2 || quiet_ <= kSame)) continue;
        offered_ = slot;
        seen_ |= bit;
        left_ = 12 * 60;
    }
}

bool Seats::accept(const Controllers& controllers) {
    const int slot = invitation();
    if (slot == kNone || !controllers.pressed(slot, Controllers::kSelect + 1)) return false;
    newcomer_ = slot;
    pressed_.slot = offered_ = kNone;
    return true;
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
    invite(controllers, keyboard);
    if (accept(controllers)) return;
    // Once both controllers have been seen separately their players can press different buttons in the same step.
    if (invitation() >= 0 && offered_ != hand_ && hand_ != kKeys && hand_ != touch_ && controllers.anything_pressed(offered_)) {
        come(offered_);
        return;
    }
    if (walk_back(controllers, keyboard)) {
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
