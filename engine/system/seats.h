// Who plays with what, when several people share one screen.
//
// The first one plays with anything: keys, mouse, fingers, and every controller that is nobody else's. Each of the others has one thing, a controller or the
// keys. What happens there only they feel: the scripts that run for somebody else see it as if nobody touched it.
//
// While somebody may still come in, a further controller belongs to nobody. What is pressed there reaches no script, it only says that somebody is there. The
// same goes for keys beside a controller and for a controller beside keys. But somebody who is alone changes from one of these to the other, too:
// - Only what is used within the same second has two people. Whatever comes later is his, a stick at any time.
// - If a controller that nobody had touched before was somebody else's after all, the first one presses something soon. Then they are two, and the hero belongs
//   to whoever had him before.
// - Keys that have only been used in a menu hold nobody: a program is often begun with them.
//
// Once somebody has come, the first one keeps what he has in his hands and nobody feels a further controller: it may be somebody else's, whom the system
// shows twice, or a child's. Only when he has none he takes another one up.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "system/controllers.h"

namespace beyond {

class Keyboard;

class Seats {
public:
    static constexpr int kMost = 4;    // players
    static constexpr int kNone = -1;
    static constexpr int kKeys = 100;  // in the place of a controller's slot: the keys
    static constexpr int kWire = 200;  // the same: what he presses comes over a wire (Input::play)

    // --- For the scripts ---------------------------------------------------------------------------------------------
    // Somebody may come in during the next step, too. Whoever wants that says so in every step: otherwise a further controller is the first one's as well, as
    // in every menu. `in_page`: the first one is alone and has the game waiting. There he may take up what he likes.
    void open(bool in_page = false, bool invite = false) { opens_ = true, opens_page_ = in_page, invites_ = invite; }
    // Whether a finger may take the first hero although there is a real controller, and keep him.
    bool accepts_touch() const { return (is_open_ || several()) && !is_apart_; }
    // START on this controller accepts the invitation instead of opening a page.
    int invitation() const { return shows_ ? offered_ : kNone; }
    int remaining() const { return left_; }
    // The slot of a controller on which somebody has pressed a button who does not play yet, or kKeys, for one step. kNone if there is nobody.
    int newcomer() const { return newcomer_; }
    // The same, for one step, while nobody may come in.
    bool knocks() const { return knocks_; }
    void give(int player, int slot);   // kNone: this one has none any more
    int slot_of(int player) const { return player > 0 && player < kMost ? slots_[static_cast<size_t>(player)] : kNone; }
    int player_of(int slot) const;     // 0 for all that nobody else has
    bool several() const;              // somebody else has one
    // Whether the scripts of this player feel what is pressed there.
    bool feels(int player, int slot) const { return player_of(slot) == player && !lies_still(slot); }
    // Each of them has a device of his own now. All that is pressed at this one belongs to whoever sits here, and nobody else comes in.
    void play_apart(bool on) { is_apart_ = on; }
    // What the first player takes up in this step for want of his own, or gets back, or kNone.
    int taken_up() const { return taken_up_; }

    // --- For Input ---------------------------------------------------------------------------------------------------
    // Before the scripts of a step. `hand` is what the first player has in his hands: the slot of a controller, kKeys, or below 0 for nothing.
    void begin_step(const Controllers& controllers, const Keyboard& keyboard, int hand);

private:
    static constexpr int kNever = 1 << 20;  // steps

    void follow(const Controllers& controllers, const Keyboard& keyboard, int hand);
    void invite(const Controllers& controllers, const Keyboard& keyboard);
    bool accept(const Controllers& controllers);
    bool is_back(int slot) const;
    static uint32_t bit_of(int slot);  // of a controller or the keys
    int calm() const { return is_back(kKeys) ? quiet_ : still_; }  // for so many steps a key may say something
    void come(int slot);
    bool walk_back(const Controllers& controllers, const Keyboard& keyboard);
    void take_up(int slot);
    bool is_further(int slot) const;
    bool lies_still(int slot) const { return (slot == newcomer_ && slot >= 0) || (is_further(slot) && (slot != kKeys || plays_)); }
    bool is_down(const Controllers& controllers, int button) const;  // on any that somebody has
    template <typename Asks>
    bool any_of_theirs(Asks asks) const;

    std::array<int, kMost> slots_ = {kNone, kNone, kNone, kNone};
    bool is_open_ = false, opens_ = false;     // now, and in the next step
    bool in_page_ = false, opens_page_ = false;
    int hand_ = kNone;                         // the first one's
    int age_ = kNever;                         // so many steps ago he has used it
    int former_ = kNone, since_ = 0;           // what he had used before that, and so many steps ago he has changed over
    bool is_guest_ = false;                    // to a controller that nobody had touched in this adventure, so it may be somebody else's
    int closed_ = 0;                           // for so many steps nobody could come in
    bool plays_ = false;                       // keys are down that belong to the game
    bool are_apart_ = false;                   // the keys are those of a keyboard, and not of a controller
    bool is_apart_ = false;                    // play_apart
    uint32_t beside_keys_ = 0;                 // a bit for each controller that nobody touched when a key was pressed
    bool invites_ = false, shows_ = false;
    int touch_ = kNone;
    int shared_ = kNone;  // on Android this slot belongs to the first player along with his controller
    int offered_ = kNone, left_ = 0;
    uint32_t seen_ = 0;  // which unused controllers have already been shown this adventure
    uint32_t used_ = 0;  // what the first one has used in this adventure: that is his, and no light asks there for a friend
    std::array<int, Controllers::kSlots> separate_{};  // presses on the first one while this one lay still
    int newcomer_ = kNone, taken_up_ = kNone;
    bool knocks_ = false;
    int quiet_ = 0;                            // for so many steps nobody has begun to press anything on what somebody has,
    int still_ = 0;                            // and no stick there has moved
    struct {
        int slot = kNone, button = 0, age = 0;
    } pressed_;  // where somebody may be
};

}  // namespace beyond
