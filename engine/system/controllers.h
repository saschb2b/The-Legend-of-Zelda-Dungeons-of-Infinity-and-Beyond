// Up to eight controllers, as GameMaker's gamepad_* functions see them. They may come and go at any time.
//
// Buttons and axes have GameMaker's numbers. The game calls gp_face1 to gp_face4 B, A, X and Y, and here they are the buttons with these letters,
// wherever those lie, or with what stands in their place on a PlayStation's (system/controller_kinds.h). A player can have them by their places instead.
// Small numbers from 0 on mean the device's own buttons and axes in the order of its maker.
// Every function may be asked for any slot and any number, also for those that do not exist.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "system/controller_kinds.h"
#include "system/press.h"
#include "system/steam_pads.h"
#include "system/touch_controls.h"

struct _SDL_GameController;
union SDL_Event;

namespace beyond {

// A button of a controller that a test plays: held in the steps begin <= step < end. Or a key of its keyboard, by GameMaker's number.
struct ScriptedPress {
    static constexpr int kOff = 16;  // no button: the controller is switched off
    int64_t begin = 0;
    int button = 0;  // 0 for gp_face1, 1 for gp_face2 and so on up to 15 for gp_padr
    int64_t end = 0;
};

// The same for one way of a stick: left x, left y, right x or right y, from -1 to 1. Up and left are negative.
struct ScriptedPush {
    int64_t begin = 0;
    int axis = 0;
    double value = 0;
    int64_t end = 0;
};

class Controllers {
public:
    static constexpr int kSlots = 8;
    // GameMaker's numbers.
    static constexpr int kFirstButton = 32769, kLeftTrigger = 32775, kRightTrigger = 32776, kSelect = 32777, kLastButton = 32784;
    static constexpr int kLeftStick = 32779, kRightStick = 32780;  // pressed like a button
    static constexpr int kFirstAxis = 32785, kLastAxis = 32788;  // left x, left y, right x, right y
    static constexpr int kGuide = 32799, kLastExtra = 32808;
    // In the place of a slot: the controller that the player misses (miss). kind(), place() and has() still know it.
    static constexpr int kMissing = -2;

    bool connected(int slot) const { return get(slot) != nullptr; }
    bool is_touch(int slot) const { return connected(slot) && slots_[slot].touched; }
    // Texts for a slot without a controller are those that GameMaker gives.
    std::string name(int slot) const;
    std::string mapping(int slot) const;
    // Of the device itself.
    int button_count(int slot) const;
    int axis_count(int slot) const;
    int hat_count(int slot) const;
    // 1 for up, 2 for right, 4 for down and 8 for left, added up.
    int hat(int slot, int hat) const;
    // Whether it has this button or this axis at all. Small controllers have no sticks, and neither have many handhelds. The touch screen has no ZL and
    // ZR either.
    bool has(int slot, int button) const;

    // In the present step. Triggers count as pressed from half way.
    bool down(int slot, int button) const;
    bool pressed(int slot, int button) const;
    bool released(int slot, int button) const;
    // Any button there but those that belong to the system. And B on any of them, with which players go back, but not that on the touch screen.
    bool anything_pressed(int slot) const;
    // So many buttons are down there, and one more if a stick is pushed.
    int count_down(int slot) const;
    bool back_pressed() const;
    // 0 to 1. Only triggers know values in between.
    double value(int slot, int button) const;
    // -1 to 1, for a trigger 0 to 1. Up and left are negative.
    double axis(int slot, int axis) const;
    // Within the dead zone a stick gives 0, and from there on it goes up from 0 again.
    void set_dead_zone(int slot, double zone);
    double dead_zone(int slot) const;

    // "Xbox Wireless Controller 045e:0b13", for a player who tells us about it. "no controller" if there is none, nothing for those without a device.
    std::string about(int slot) const;
    // What stands on it, and where one of the buttons gp_face1 to gp_face4 lies there: a ButtonPlace.
    ControllerKind kind(int slot) const;
    int place(int slot, int button) const;
    // What stands on a controller that nobody has connected yet: a handheld has its own, everybody else probably the usual one.
    ControllerKind usual_kind() const;
    // The player's choice: whose letters the controllers have, and whether their buttons go by the places.
    void choose(ControllerFamily family, bool by_place);
    // How SDL's first buttons counted before they went by the letters, for players who had changed them: by the places, by the letters, or by
    // the letters with A and B in each other's place, as on some handhelds.
    enum class Former { kPlaces, kLetters, kExchanged };
    Former former() const;

    // The strength of the two motors, 0 to 1, until something else is said or `seconds` are over. For the buttons on the touch
    // screen the phone shakes once, and longer the stronger it is.
    void rumble(int slot, double left, double right, double seconds = 1e9);
    void shine(int slot, int red, int green, int blue);  // its light, 0 to 255 each

    // For Input. Without `devices` there is only the scripted controller.
    bool start(bool devices);
    // On a handheld start() begins with this: the list of controllers that PortMaster brings, from the variable SDL_GAMECONTROLLERCONFIG or, where
    // that is empty, from the file that SDL_GAMECONTROLLERCONFIG_FILE names. SDL gets the text and does not look into the file any more.
    static void take_list();
    void stop();
    // What only one controller has of all that are alike, or nothing. By that two of the same kind that both fell asleep find back to whoever held them. A test
    // has numbers of its own.
    using OwnNumber = std::string (*)(_SDL_GameController*);
    void tell_apart_by(OwnNumber own_number) { own_number_ = own_number; }
    // The Steam Controllers among these are read here as long as nobody else makes gamepads of them. start() takes those of the system.
    void read_ourselves(std::unique_ptr<RawDevices> devices);
    bool reads_ourselves() const { return steam_ != nullptr; }  // whether this system has any such
    // Connects a controller called "Script" that presses these buttons, which are gp_face1 and so on whatever stands on them. A small one has
    // neither sticks nor lower shoulders, like that of the SNES.
    void add_script(std::vector<ScriptedPress> presses, ControllerKind kind = ControllerKind::kNintendo, bool is_small = false, int slot = 0);
    void push_sticks(std::vector<ScriptedPush> pushes, int slot = 0) { slots_[slot].pushes = std::move(pushes); }  // of that one
    // Whether there is any but the buttons on the touch screen.
    bool any() const;
    // Whether the device has buttons of its own, so that there is no keyboard: a handheld or a phone.
    bool are_built_in() const { return has_own_; }
    // A touch screen on Android belongs to the player of the first controller, even while both are in use.
    void share_touch() { shared_touch_ = true; }
    bool shares_touch() const { return shared_touch_; }
    // A new physical press or push, excluding the extra step of a press when the player changes devices.
    bool starts(int slot) const { return connected(slot) && slots_[slot].starts; }
    // On the way to the touch screen, let go of what the player still holds on the controller until he presses again.
    void put_down(int slot);
    // Before each step: those buttons, a controller called "Touch" in a free slot, kept at rest while hidden on Android.
    void set_touch(bool there, const TouchControls::Held& held);
    // A key of a gamepad that Android knows no device of, as it numbers them, or below 0 when it is let go (take_pad_keys). They make a controller of their own, until
    // somebody touches the glass: nothing says when it has gone.
    void press_key(int key);
    void forget_keys();
    // Asks those that are read here what has happened, and then for each thing that SDL reports of all of them:
    void look();
    void handle(const SDL_Event& event, bool focused);
    void tap(int slot, int button);  // is pressed and let go again
    void begin_step(int64_t step, bool focused);
    // Whether the player has begun to press a button there in this step, or to push a stick.
    bool begun(int slot) const;
    // Whether somebody has begun to walk there, with a stick or with the cross. And whether a stick is on its way, be it slowly.
    bool walks(int slot) const;
    bool moves(int slot) const;
    // Whether there is one that keys and clicks come of as well, whether some may come now, and whether at least the mouse may move by it (Echoes).
    bool any_types() const;
    bool may_type() const;
    bool may_point() const;
    // Whether there is a Steam Controller of which nothing but such keys come, because this program may not read it, and whether the system has made a
    // gamepad of it that sleeps.
    enum class Locked { kNot, kLocked, kSleeps };
    Locked locked() const;
    // The player has taken this one up. What was pressed in this step is put off to the next one (Press::put_off), and a stick only shows then that it is
    // pushed: the game's input library takes no notice of one that somebody pushes slowly, unless it jumps.
    void take_up(int slot);
    // The one that was in this slot has gone while the player had it in hand. False if none has gone from there.
    bool miss(int slot);
    // The slot in which that one is back, kMissing as long as it is not.
    int find_missing() const;
    // Of buttons and sticks, that the game has not seen yet (Press::take_away). A stick has to come back to the middle first. A test keeps all that it
    // presses, and the buttons on the touch screen are asked themselves.
    bool take_press(bool focused);
    void release_all();

private:
    static constexpr int kButtons = kLastButton - kFirstButton + 1;
    static_assert(kButtons == ScriptedPress::kOff);
    static constexpr int kExtras = kLastExtra - kGuide + 1;

    struct Slot {
        _SDL_GameController* device = nullptr;
        bool scripted = false;      // one that a test plays (add_script),
        std::vector<ScriptedPress> script;  // what it presses,
        std::vector<ScriptedPush> pushes;   // where its sticks are,
        bool is_small = false;      // and whether it is a small one
        bool touched = false;       // the buttons on the touch screen
        bool keyed = false;         // only keys come of it (press_key)
        int32_t instance = -1;      // SDL's number for the device as long as it is connected
        std::string name, guid, mapping, number;  // the last one is its own (OwnNumber), and the log never gets it
        ControllerKind kind = ControllerKind::kNintendo;
        ButtonPlaces places = {kLowerButton, kRightButton, kLeftButton, kUpperButton};  // of SDL's a, b, x and y
        ControllerFacts::Listed listed = ControllerFacts::Listed::kNot;
        std::string about;          // its name and numbers
        std::string story;          // what the log says about it as soon as it counts
        Press buttons[kButtons + kExtras];
        double axes[kLastAxis - kFirstAxis + 1] = {};
        double slow_axes[kLastAxis - kFirstAxis + 1] = {};  // where they have been a moment ago
        bool moves = false;
        bool starts = false;
        bool first_read = true;     // also after a loss of focus: a stick already away from the middle is no new push
        Press stick;                // either of them, pushed away from the middle
        int hides = 0;              // for so many steps scripts see both in the middle (take_up)
        bool types = false;         // keys as well (may_type)
        bool sleeps = false;        // the system's gamepad of a Steam Controller, of which nothing has come yet (locked)
        double used_at = -1;        // the time in seconds, if it does
        bool rolls = false;         // a thumb has been on the pad since before the last step (take_press)
        double triggers[2] = {};
        bool speaks[2] = {};        // each of them has said something since the controller is there, and counts
        std::vector<Press> own_buttons;
        std::vector<double> own_axes;
        std::vector<int> hats;
        double dead_zone = 0.5;     // the manual does not say what GameMaker begins with. The game itself sets 0
        double left = 0, right = 0;  // motors
        double rumble_end = 0;       // time in seconds
        double renew_at = -1;        // the same. Below 0 while the motors stand still
        bool has_gone = false;       // nobody is here any more. Its guid, its number and its kind stay,
        uint32_t lacks = 0;          // and a bit for each button and axis that it has not got, from kFirstButton on
        bool was_missed = false;     // one like this was missing when it came

        bool is_free() const { return !device && !scripted && !touched && !keyed; }
    };

    static std::string number_of(_SDL_GameController* device);
    const Slot* get(int slot) const;
    const Slot* know(int slot) const { return slot == kMissing ? &missing_ : get(slot); }
    static void make(Slot& slot, const char* name);
    static bool any_button(const Slot& slot);
    void stop_pulse();
    Slot* find(int32_t instance);
    const Press* press(int slot, int button) const;
    void connect(int device);
    void recognise(Slot& slot);
    void disconnect(Slot& slot);
    uint32_t find_lacks(int slot) const;
    void play_script(int slot, int64_t step);
    void learn(Slot& slot, bool is_guessed);
    int find_button(const Slot& slot, int button) const;
    void say(Slot& slot);
    void say(const std::string& line);
    void read(Slot& slot, bool focused);
    static bool is_pushed(const Slot& slot);
    static bool is_in_use(const Slot& slot);
    void renew_rumble(Slot& slot, bool focused);

    Slot slots_[kSlots];
    Slot before_[kSlots];            // the one that was in each slot before that which is there now
    Slot missing_;
    OwnNumber own_number_ = number_of;
    std::unique_ptr<SteamPads> steam_;
    double touched_at_ = -1;         // when somebody had a thumb on the pads of one of these
    int pause_ = 0;                  // steps until the touch screen may take the first slot
    bool shared_touch_ = false;
    bool pulsing_ = false;           // the phone
    bool devices_ = false;
    ControllerFamily family_ = ControllerFamily::kAutomatic;
    bool by_place_ = false;
    std::string handheld_;           // the name of the device, empty on a computer
    bool has_own_ = false;           // buttons, with Nintendo's letters: a handheld, or a touch screen
    bool told_locked_ = false;       // the log knows locked()
    int lines_ = 60;                 // that the log may still get. One that comes and goes all the time would fill it
};

}  // namespace beyond
