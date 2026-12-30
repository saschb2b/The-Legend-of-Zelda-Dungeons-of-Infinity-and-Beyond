#include "system/keyboard.h"

#include <SDL.h>
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

#include <algorithm>
#include <iterator>

#include "core/text.h"

namespace beyond {

namespace {

// Where the characters of a key depend on the language, Windows numbers it by its place on an American keyboard. So the keys
// are found by their place, except for the letters.
struct Place {
    SDL_Scancode place;
    int key;
};
constexpr Place kSingle[] = {
    {SDL_SCANCODE_BACKSPACE, 8}, {SDL_SCANCODE_TAB, 9}, {SDL_SCANCODE_CLEAR, 12}, {SDL_SCANCODE_RETURN, 13},
    {SDL_SCANCODE_KP_ENTER, 13}, {SDL_SCANCODE_RETURN2, 13}, {SDL_SCANCODE_SELECT, 13}, {SDL_SCANCODE_PAUSE, 19}, {SDL_SCANCODE_CAPSLOCK, 20},
    {SDL_SCANCODE_ESCAPE, 27}, {SDL_SCANCODE_SPACE, 32}, {SDL_SCANCODE_PAGEUP, 33},
    {SDL_SCANCODE_PAGEDOWN, 34}, {SDL_SCANCODE_END, 35}, {SDL_SCANCODE_HOME, 36}, {SDL_SCANCODE_LEFT, 37},
    {SDL_SCANCODE_UP, 38}, {SDL_SCANCODE_RIGHT, 39}, {SDL_SCANCODE_DOWN, 40}, {SDL_SCANCODE_PRINTSCREEN, 44},
    {SDL_SCANCODE_INSERT, 45}, {SDL_SCANCODE_DELETE, 46}, {SDL_SCANCODE_HELP, 47}, {SDL_SCANCODE_LGUI, 91},
    {SDL_SCANCODE_RGUI, 92}, {SDL_SCANCODE_APPLICATION, 93}, {SDL_SCANCODE_KP_MULTIPLY, 106}, {SDL_SCANCODE_KP_PLUS, 107},
    {SDL_SCANCODE_KP_MINUS, 109}, {SDL_SCANCODE_KP_PERIOD, 110}, {SDL_SCANCODE_KP_DIVIDE, 111},
    {SDL_SCANCODE_NUMLOCKCLEAR, 144}, {SDL_SCANCODE_SCROLLLOCK, 145}, {SDL_SCANCODE_LSHIFT, 160}, {SDL_SCANCODE_RSHIFT, 161},
    {SDL_SCANCODE_LCTRL, 162}, {SDL_SCANCODE_RCTRL, 163}, {SDL_SCANCODE_LALT, 164}, {SDL_SCANCODE_RALT, 165},
    {SDL_SCANCODE_SEMICOLON, 186}, {SDL_SCANCODE_EQUALS, 187}, {SDL_SCANCODE_COMMA, 188}, {SDL_SCANCODE_MINUS, 189},
    {SDL_SCANCODE_PERIOD, 190}, {SDL_SCANCODE_SLASH, 191}, {SDL_SCANCODE_GRAVE, 192}, {SDL_SCANCODE_LEFTBRACKET, 219},
    {SDL_SCANCODE_BACKSLASH, 220}, {SDL_SCANCODE_NONUSHASH, 220}, {SDL_SCANCODE_RIGHTBRACKET, 221},
    {SDL_SCANCODE_APOSTROPHE, 222}, {SDL_SCANCODE_NONUSBACKSLASH, 226},
#if defined(__ANDROID__)
    // SYM, FN and three others of a phone with real keys, as GameActivity.carrierOf() sends them. Windows has nothing at these numbers.
    {SDL_SCANCODE_INTERNATIONAL3, 230}, {SDL_SCANCODE_INTERNATIONAL4, 231}, {SDL_SCANCODE_INTERNATIONAL5, 232}, {SDL_SCANCODE_LANG3, 233}, {SDL_SCANCODE_LANG5, 234},
#endif
};

// The numbers that follow each other like their places.
struct Row {
    SDL_Scancode first, last;
    int key;
};
constexpr Row kRows[] = {
    {SDL_SCANCODE_A, SDL_SCANCODE_Z, 'A'}, {SDL_SCANCODE_1, SDL_SCANCODE_9, '1'}, {SDL_SCANCODE_0, SDL_SCANCODE_0, '0'}, {SDL_SCANCODE_KP_1, SDL_SCANCODE_KP_9, 97},
    {SDL_SCANCODE_KP_0, SDL_SCANCODE_KP_0, 96}, {SDL_SCANCODE_F1, SDL_SCANCODE_F12, 112}, {SDL_SCANCODE_F13, SDL_SCANCODE_F24, 124},
};

// What the key at a place is on an American keyboard. 0 if Windows does not know it.
int american_key(SDL_Scancode place) {
    for (const Row& row : kRows) {
        if (place >= row.first && place <= row.last) return row.key + (place - row.first);
    }
    for (const Place& other : kSingle) {
        if (other.place == place) return other.key;
    }
    return 0;
}

SDL_Scancode find_place(int american) {
    for (const Row& row : kRows) {
        if (american >= row.key && american <= row.key + (row.last - row.first)) return static_cast<SDL_Scancode>(row.first + (american - row.key));
    }
    for (const Place& other : kSingle) {
        if (other.key == american) return other.place;
    }
    return SDL_SCANCODE_UNKNOWN;
}

bool is_letter(int key) { return key >= 'A' && key <= 'Z'; }

#if defined(__EMSCRIPTEN__)

// What is written on the keys where Americans have A to Z, 0 for what nobody has said yet. SDL only knows the American keyboard here. But a key says it
// with each press, and some browsers tell it of all of them at once.
int32_t written_on_letters[26];

EM_JS(void, ask_for_letters, (int32_t* letters, int count), {
    if (typeof navigator === "undefined" || !navigator.keyboard || !navigator.keyboard.getLayoutMap) return;
    navigator.keyboard.getLayoutMap().then(keys => {
        for (let i = 0; i < count; i++) {
            const written = keys.get("Key" + String.fromCharCode(65 + i));
            if (written) HEAP32[(letters >> 2) + i] = written.codePointAt(0);
        }
    }).catch(() => {});
});

#endif

// What is written on the key at a place. SDL's codes are the characters themselves
SDL_Keycode written_at(SDL_Scancode place) {
#if defined(__EMSCRIPTEN__)
    const int american = american_key(place);
    if (is_letter(american) && written_on_letters[american - 'A'] != 0) return written_on_letters[american - 'A'];
#endif
    return SDL_GetKeyFromScancode(place);
}

// The number of a key with this written on it. 0 for a sign where Americans have a letter, because it has none that is the same everywhere.
int key_number(SDL_Scancode place, SDL_Keycode written) {
    if (written >= SDLK_a && written <= SDLK_z) return 'A' + (written - SDLK_a);
    const int american = american_key(place);
    const bool is_sign = written > 0 && written < 128;  // more are other alphabets, and 0 is a system that does not say
    return is_letter(american) && is_sign ? 0 : american;
}

// The numbers that stand for both sides, and the first of the two.
constexpr int kShift = 16, kControl = 17, kAlt = 18, kLeftShift = 160;
// What the system has for itself: its logo on both sides, and the key for a picture of the screen.
constexpr int kLogo = 91, kOtherLogo = 92, kPrintScreen = 44;

template <typename Asks>
bool ask(const Press* keys, int count, int key, Asks asks) {
    if (key >= kShift && key <= kAlt) {
        const int left = kLeftShift + 2 * (key - kShift);
        return asks(keys[left]) || asks(keys[left + 1]);
    }
    if (key == Keyboard::kAnyKey || key == Keyboard::kNoKey) {
        for (int i = 0; i < count; i++) {
            if (asks(keys[i])) return key == Keyboard::kAnyKey;
        }
        return key == Keyboard::kNoKey;
    }
    return key > 0 && key < count && asks(keys[key]);
}

}  // namespace

bool Keyboard::down(int key) const { return ask(keys_, kKeys, key, [](const Press& one) { return one.down(); }); }
bool Keyboard::pressed(int key) const { return ask(keys_, kKeys, key, [](const Press& one) { return one.pressed(); }); }
bool Keyboard::released(int key) const { return ask(keys_, kKeys, key, [](const Press& one) { return one.released(); }); }

bool Keyboard::anything_pressed() const {
    if (was_alt_alone_) return true;
    if (down(kAlt) || down(kLogo) || down(kOtherLogo)) return false;
    return pressed(kAnyKey) && !pressed(kPrintScreen);
}

bool Keyboard::plays(bool begins) const {
    const auto is_played = [](int key) {  // on an American keyboard
        return is_letter(key) || (key >= '0' && key <= '9') || (key >= 37 && key <= 40) || key == 13 || key == 32 || (key >= kLeftShift && key < kLeftShift + 4);
    };
    bool any = false;
    for (int key = 0; key < kPlaces; key++) {
        const Press& one = keys_[kPlaces + key];
        if (!one.down()) continue;
        if (!is_played(key)) return false;
        any |= !begins || one.pressed();
    }
    return any;
}

bool Keyboard::walks() const {
    constexpr int ways[] = {37, 38, 39, 40, 'W', 'A', 'S', 'D'};
    return plays() && std::any_of(std::begin(ways), std::end(ways), [&](int way) { return pressed(kPlaces + way); });
}

// Many keyboards write with Control and Alt together, and some systems report both for the Alt at the right.
void Keyboard::follow_alt() {
    if (pressed(kAlt)) is_alt_alone_ = true;
    for (int key = 0; key < kKeys && is_alt_alone_; key++) {
        const int one = key % kPlaces;  // whichever of its two numbers it is
        const bool is_with_it = one >= kLeftShift + 2 * (kControl - kShift) && one < kLeftShift + 2 * (kAlt - kShift) + 2;
        if (keys_[key].pressed() && !is_with_it) is_alt_alone_ = false;
    }
    was_alt_alone_ = is_alt_alone_ && released(kAlt) && !down(kAlt);
    if (!down(kAlt)) is_alt_alone_ = false;
}

void Keyboard::release(int key) {
    if (key >= kShift && key <= kAlt) {
        const int left = kLeftShift + 2 * (key - kShift);
        keys_[left].release();
        keys_[left + 1].release();
    } else if (key > kAnyKey && key < kKeys) {
        keys_[key].release();
    }
}

void Keyboard::show_on_screen(bool on) {
    if (!SDL_HasScreenKeyboardSupport()) return;
    if (on) SDL_StartTextInput();
    else SDL_StopTextInput();
}

bool Keyboard::on_screen() const { return SDL_HasScreenKeyboardSupport() && SDL_IsTextInputActive(); }

void Keyboard::start() {
#if defined(__EMSCRIPTEN__)
    SDL_StopTextInput();  // The game only wants keys. So SDL keeps them all from the browser, which would go back with ALT and an arrow
    ask_for_letters(written_on_letters, 26);
#endif
}

int Keyboard::key_at(int place) const {
    const SDL_Scancode there = find_place(place - kPlaces);
    const int key = key_number(there, written_at(there));
    return key == 0 ? place : key;
}

std::string Keyboard::name_at(int place) const {
    const int american = place - kPlaces;
    const SDL_Keycode written = written_at(find_place(american));
    if (written >= SDLK_a && written <= SDLK_z) return std::string(1, static_cast<char>('A' + (written - SDLK_a)));
    if (written > ' ' && written < 127) return std::string(1, static_cast<char>(written));
    return is_letter(american) ? std::string(1, static_cast<char>(american)) : "";
}

void Keyboard::handle(const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
        const SDL_Keysym& key = event.key.keysym;
        const int american = american_key(key.scancode);
#if defined(__EMSCRIPTEN__)
        if (is_letter(american)) written_on_letters[american - 'A'] = key.sym;
#endif
        press(key_number(key.scancode, key.sym), american, event.type == SDL_KEYDOWN);
    } else if (event.type == SDL_TEXTINPUT) {
        type(event.text.text);
    }
}

void Keyboard::set(int key, bool held) { press(key, key, held); }

// 0 is none. A key stays the one that was pressed until it is let go, whatever is written on it by then: players change over to another alphabet
// with a key of the game held down.
void Keyboard::press(int key, int american, bool held) {
    if (american != 0) {
        int& pressed = pressed_as_[american];
        if (pressed != 0) key = pressed;
        pressed = held ? key : 0;
        keys_[kPlaces + american].set(held);
    }
    if (key != 0) keys_[key].set(held);
    else if (american != 0) key = kPlaces + american;
    if (!held || key == 0) return;
    last_key_ = key < kLeftShift || key >= kLeftShift + 6 ? key : kShift + (key - kLeftShift) / 2;
    if (key == 8) type("\b");
}

void Keyboard::tap(int key) {
    keys_[key].tap();
    last_key_ = key;
}

void Keyboard::type(const std::string& text) {
    if (text.empty()) return;
    coming_ += text;
    size_t last = text.size() - 1;
    while (last > 0 && continues_character(text[last])) last--;
    last_character_ = text.substr(last);
}

void Keyboard::begin_step() {
    for (Press& key : keys_) key.begin_step();
    follow_alt();
    typed_.swap(coming_);
    coming_.clear();
}

void Keyboard::put_off() {
    for (Press& key : keys_) key.put_off();
}

bool Keyboard::take_press() {
    bool any = false;
    for (Press& key : keys_) any |= key.take_away();
    if (any) coming_.clear(), take_alt();
    return any;
}

void Keyboard::release_all() {
    for (Press& key : keys_) key.let_go();
    std::fill(std::begin(pressed_as_), std::end(pressed_as_), 0);
    take_alt();
}

void Keyboard::clear() {
    for (Press& key : keys_) key.clear();
    is_alt_alone_ = was_alt_alone_ = false;
    typed_.clear();
    coming_.clear();
    last_key_ = kNoKey;
}

}  // namespace beyond
