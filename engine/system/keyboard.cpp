#include "system/keyboard.h"

#include <SDL.h>

#include "core/text.h"

namespace beyond {

namespace {

// Where the characters of a key depend on the language, Windows numbers it by its place on an American keyboard. So the keys
// are found by their place, except for the letters.
struct Place {
    SDL_Scancode place;
    int key;
};
constexpr Place kPlaces[] = {
    {SDL_SCANCODE_BACKSPACE, 8}, {SDL_SCANCODE_TAB, 9}, {SDL_SCANCODE_CLEAR, 12}, {SDL_SCANCODE_RETURN, 13},
    {SDL_SCANCODE_KP_ENTER, 13}, {SDL_SCANCODE_RETURN2, 13}, {SDL_SCANCODE_PAUSE, 19}, {SDL_SCANCODE_CAPSLOCK, 20},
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
};

// 0 for a key that Windows does not know.
int key_number(const SDL_Keysym& pressed) {
    if (pressed.sym >= SDLK_a && pressed.sym <= SDLK_z) return 'A' + (pressed.sym - SDLK_a);
    const int place = pressed.scancode;
    const auto within = [&](SDL_Scancode first, SDL_Scancode last) { return place >= first && place <= last; };
    if (within(SDL_SCANCODE_1, SDL_SCANCODE_9)) return '1' + (place - SDL_SCANCODE_1);
    if (place == SDL_SCANCODE_0) return '0';
    if (within(SDL_SCANCODE_KP_1, SDL_SCANCODE_KP_9)) return 97 + (place - SDL_SCANCODE_KP_1);
    if (place == SDL_SCANCODE_KP_0) return 96;
    if (within(SDL_SCANCODE_F1, SDL_SCANCODE_F12)) return 112 + (place - SDL_SCANCODE_F1);
    if (within(SDL_SCANCODE_F13, SDL_SCANCODE_F24)) return 124 + (place - SDL_SCANCODE_F13);
    for (const Place& other : kPlaces) {
        if (other.place == place) return other.key;
    }
    // A letter on a keyboard with another alphabet.
    if (within(SDL_SCANCODE_A, SDL_SCANCODE_Z) && pressed.sym > 127) return 'A' + (place - SDL_SCANCODE_A);
    return 0;
}

// The numbers that stand for both sides, and the first of the two.
constexpr int kShift = 16, kAlt = 18, kLeftShift = 160;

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

void Keyboard::handle(const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
        const int key = key_number(event.key.keysym);
        if (key != 0) set(key, event.type == SDL_KEYDOWN);
    } else if (event.type == SDL_TEXTINPUT) {
        type(event.text.text);
    }
}

void Keyboard::set(int key, bool held) {
    keys_[key].set(held);
    if (!held) return;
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
    typed_.swap(coming_);
    coming_.clear();
}

void Keyboard::put_off() {
    for (Press& key : keys_) key.put_off();
}

bool Keyboard::take_press() {
    bool any = false;
    for (Press& key : keys_) any |= key.take_away();
    if (any) coming_.clear();
    return any;
}

void Keyboard::release_all() {
    for (Press& key : keys_) key.let_go();
}

void Keyboard::clear() {
    for (Press& key : keys_) key.clear();
    typed_.clear();
    coming_.clear();
    last_key_ = kNoKey;
}

}  // namespace beyond
