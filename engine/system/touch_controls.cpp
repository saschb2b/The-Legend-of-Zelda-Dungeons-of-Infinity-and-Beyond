#include "system/touch_controls.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace beyond {

namespace {

// The controls in the picture, in units: they were drawn as with a key of 72. A place is so many units wide, the D-pad's more.
struct Size {
    float width, height;
};
constexpr Size kDrawn[TouchControls::kControls] = {{72, 72},      {72, 72},      {72, 72},      {72, 72},      {104.4f, 52},
                                                   {104.4f, 52},  {105.39f, 52}, {88.75f, 52},  {112.27f, 52}, {197.84f, 197.84f}};
constexpr float kPlace = 256 / 1.65f, kPadPlace = 256;

// What each control stands for: gp_face2, gp_face1, gp_face3, gp_face4, gp_shoulderl, gp_shoulderr, gp_select, gp_start, gp_stickr.
constexpr uint32_t kButtons[] = {1u << 1, 1u << 0, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 8, 1u << 9, 1u << 11};

constexpr int kPressed = 10;     // so many places further, a button's picture is a pressed one
constexpr int kPadAtRest = 24;   // the place of the D-pad without a direction, in the middle of three rows of three

// Seconds. A button goes down at once and comes back slowly. One that was set aside waits before it comes back, because one message
// often follows another, and so does one that has got faint.
constexpr double kPress = 0.045, kRelease = 0.18, kFade = 0.15, kTurn = 0.05, kWait = 0.25;

// How much a faint one loses of its opacity, at rest and while it is pressed.
constexpr float kFaintAtRest = 0.7f, kFaintPressed = 0.55f;

// A curve like CSS's cubic-bezier(): from 0, 0 to 1, 1, drawn towards two points.
struct Curve {
    float x1, y1, x2, y2;
};
constexpr Curve kEaseOut = {0, 0, 0.58f, 1};
constexpr Curve kSpring = {0.2f, 1.65f, 0.4f, 1};  // goes a little too far and comes back

float follow(const Curve& curve, float time) {
    const auto at = [](float first, float second, float s) {
        const float rest = 1 - s;
        return 3 * rest * rest * s * first + 3 * rest * s * s * second + s * s * s;
    };
    if (time <= 0 || time >= 1) return time <= 0 ? 0.0f : 1.0f;
    float low = 0, high = 1;
    for (int i = 0; i < 16; i++) {
        const float middle = (low + high) / 2;
        (at(curve.x1, curve.x2, middle) < time ? low : high) = middle;
    }
    return at(curve.y1, curve.y2, (low + high) / 2);
}

// Puts parts of one picture side by side. All is counted from the middle of the button, in the window in pixels, in the picture in
// units.
struct Stamp {
    std::vector<TouchControls::Piece>& pieces;
    int place;
    float side;     // of the place, in units
    float x, y;     // the middle, in the window
    float opacity;

    struct Area {
        float left, top, right, bottom;
    };
    void put(const Area& to, const Area& from) const {
        pieces.push_back({place, x + to.left, y + to.top, to.right - to.left, to.bottom - to.top, opacity, 0.5f + from.left / side,
                          0.5f + from.top / side, 0.5f + from.right / side, 0.5f + from.bottom / side});
    }
};

}  // namespace

// --- Places ----------------------------------------------------------------------------------------------------------

bool TouchControls::Shape::contains(float at_x, float at_y) const {
    if (!round) return at_x >= x && at_x < x + width && at_y >= y && at_y < y + height;
    return std::hypot(at_x - x - width / 2, at_y - y - height / 2) <= width / 2;
}

// A circle is as far from everything as its middle, less its radius.
bool TouchControls::Shape::touches(const Shape& other) const {
    const auto gap = [](float a, float a_length, bool a_round, float b, float b_length, bool b_round) {
        const float a_cut = a_round ? a_length / 2 : 0, b_cut = b_round ? b_length / 2 : 0;
        return std::max({a + a_cut - (b + b_length - b_cut), b + b_cut - (a + a_length - a_cut), 0.0f});
    };
    const float across = gap(x, width, round, other.x, other.width, other.round);
    const float down = gap(y, height, round, other.y, other.height, other.round);
    return std::hypot(across, down) <= (round ? width / 2 : 0) + (other.round ? other.width / 2 : 0);
}

TouchControls::TouchControls() {
    arrange(1);
    rest();
}

void TouchControls::set_screen(const TouchScreen& screen) {
    const auto all = [](const TouchScreen& one) {
        return std::tie(one.width, one.height, one.density, one.left, one.top, one.right, one.bottom, one.still);
    };
    if (all(screen) == all(screen_)) return;
    release_all();  // the buttons move away from under the fingers
    screen_ = screen;
    float size = 1;
    for (arrange(size); !fits() && size > 0.1f; arrange(size)) size *= 0.95f;  // in a small window they get smaller
}

// The places and sizes of the website's CSS, in units. `across` and `down` are its vw and dvh, hundredths of the window. `size` is
// how large the controls are, compared to those of the website, in the same room.
void TouchControls::arrange(float size) {
    const float unit = std::max(0.1f, screen_.density);
    const auto units = [&](int pixels) { return static_cast<float>(pixels) / unit; };
    const auto pixels = [&](float length) { return static_cast<int>(std::lround(length * unit)); };
    const float width = units(screen_.width), height = units(screen_.height), across = width / 100, down = height / 100;
    upright_ = width <= height;
    const bool compact = width <= 360 || width <= 1.25f * height;

    // The size of a key, on which most others depend, and the room for all controls.
    float key = 0, left = 0, top = 0, right = 0, bottom = 0;
    if (upright_) {
        // The game's own picture has 4:3, so nothing beside it stays empty here.
        const float deck = std::min(52 * down, 430.0f), picture = std::min(75 * across, height - deck);
        const float above = std::max(units(screen_.top), (height - picture - deck) / 2);
        game_.width = std::min(screen_.width, pixels(picture * 4 / 3));
        game_.height = std::min(screen_.height, pixels(picture));
        game_.x = (screen_.width - game_.width) / 2;
        game_.y = pixels(above);
        key = std::min({14.5f * across, 9.5f * down, 76.0f});
        left = std::max(4 * across, units(screen_.left));
        right = width - std::max(4 * across, units(screen_.right));
        top = above + picture + 2.4f * down;
        bottom = std::min({top + 365, top + deck - 5 * down - units(screen_.bottom), height - units(screen_.bottom)});
    } else {
        game_.width = std::min(screen_.width, (16 * screen_.height + 8) / 9);
        game_.height = std::min(screen_.height, (9 * game_.width + 8) / 16);
        game_.x = (screen_.width - game_.width) / 2;
        game_.y = (screen_.height - game_.height) / 2;
        key = std::clamp(std::min(14.5f * down, 7.5f * across), 42.0f, 76.0f);
        const float edge = std::clamp(2.4f * across, 10.0f, 40.0f);
        left = std::max(edge, units(screen_.left));
        right = width - std::max(edge, units(screen_.right));
        top = std::max(2.5f * down, units(screen_.top));
        bottom = height - std::max(3 * down, units(screen_.bottom));
    }

    const auto put = [&](Control control, float x, float y, float wide, float high) {
        shapes_[control] = {x * unit, y * unit, wide * unit, high * unit, control <= kY || control == kPad};
    };
    const float high = size * std::clamp(0.75f * key, 40.0f, 52.0f), letters = size * std::clamp(0.21f * key, 10.0f, 14.0f);
    key *= size;
    const float pad = 2.72f * key + 2, face = 2.82f * key, shoulder = 1.45f * key;
    const float pad_top = upright_ ? (top + bottom - pad) / 2 : bottom - pad;
    const float face_left = right - face, face_top = upright_ ? (top + bottom - face) / 2 : bottom - face;
    put(kPad, left, pad_top, pad, pad);
    put(kA, face_left + 1.82f * key, face_top + 0.91f * key, key, key);
    put(kB, face_left + 0.91f * key, face_top + 1.82f * key, key, key);
    put(kX, face_left, face_top + 0.91f * key, key, key);
    put(kY, face_left + 0.91f * key, face_top, key, key);

    put(kL, left, top, shoulder, high);
    put(kR, right - shoulder, top, shoulder, high);

    // Those with a word are as wide as that needs: a border, then multiples of the letters' size for the edges, the picture, the
    // word.
    const float small = compact ? 10 * size : letters, before = compact ? 0.7f : 0.85f, after = compact ? 0.7f : 1.0f;
    const float select = 2 + small * (before + 2.1f + 3.435f + after), start = 2 + small * (before + 2.1f + 2.247f + after);
    const float status = 2 + letters * (0.85f + (compact ? 0 : 2.1f) + 3.926f + 1);
    const float middle = (left + right) / 2, gap = upright_ ? std::max(56 * size, 14 * across) : std::min(14 * across, 33 * down);
    const float first = middle - (select + gap + start) / 2;
    put(kSelect, first, bottom - high, select, high);
    put(kStart, first + select + gap, bottom - high, start, high);
    put(kStatus, middle + (upright_ ? 0 : std::min(6 * across, 10 * down)) - status / 2, top, status, high);
    letters_[0] = letters_[1] = small * unit;
    letters_[2] = letters * unit;
    after_[0] = after_[1] = (1 + small * after) * unit;
    after_[2] = (1 + letters) * unit;
    plain_status_ = compact;
}

// Whether every control lies within the safe part of the window and none on another.
bool TouchControls::fits() const {
    constexpr float kAlmost = 0.01f;  // of a pixel, for what is lost in the numbers
    const float right = static_cast<float>(screen_.width - screen_.right), bottom = static_cast<float>(screen_.height - screen_.bottom);
    for (int i = 0; i < kControls; i++) {
        const Shape& one = shapes_[i];
        if (one.x < static_cast<float>(screen_.left) - kAlmost || one.x + one.width > right + kAlmost) return false;
        if (one.y < static_cast<float>(screen_.top) - kAlmost || one.y + one.height > bottom + kAlmost) return false;
        for (int j = 0; j < i; j++) {
            if (one.touches(shapes_[j])) return false;
        }
    }
    return true;
}

// --- Fingers ---------------------------------------------------------------------------------------------------------

void TouchControls::hide() {
    wanted_ = false;
    release_all();
    rest();
}

void TouchControls::set_controller(bool there) {
    controller_ = there;
    if (!there) return;
    release_all();
    rest();
}

bool TouchControls::down(int64_t finger, float x, float y) {
    up(finger);  // if the end of its last touch got lost
    const bool seen = shown();
    show();
    came_ = true;
    for (int control = 0; seen && control < kControls; control++) {
        if (is_aside(control) || !shapes_[control].contains(x, y)) continue;
        fingers_.push_back({finger, control == kPad});
        point(fingers_.back(), x, y);
        return true;
    }
    beside_ = true;
    return shown() && !seen;
}

bool TouchControls::move(int64_t finger, float x, float y) {
    for (Finger& one : fingers_) {
        if (one.number != finger) continue;
        point(one, x, y);
        return true;
    }
    return false;
}

bool TouchControls::up(int64_t finger) {
    const auto found = std::find_if(fingers_.begin(), fingers_.end(), [&](const Finger& one) { return one.number == finger; });
    if (found == fingers_.end()) return false;
    fingers_.erase(found);
    update();
    return true;
}

void TouchControls::release_all() {
    fingers_.clear();
    held_ = begun_ = idle_ = 0;
}

void TouchControls::point(Finger& finger, float x, float y) {
    if (finger.on_pad) {
        finger.held = is_aside(kPad) ? 0 : direction(x, y);
        update();
        begun_ &= held_ | ~kDirections;  // a thumb may cross several directions within a step, only the last one counts
        return;
    }
    // Any other finger may slide from button to button.
    finger.held = 0;
    for (int control = 0; control < kPad; control++) {
        if (!is_aside(control) && shapes_[control].contains(x, y)) finger.held = kButtons[control];
    }
    update();
}

// Eight equal parts around a quiet middle. They go on outside of the D-pad.
uint32_t TouchControls::direction(float x, float y) const {
    const Shape& pad = shapes_[kPad];
    const float across = (x - pad.x) / pad.width - 0.5f, down = (y - pad.y) / pad.height - 0.5f;
    const float distance = std::hypot(across, down);
    if (distance < 0.09f) return 0;
    const float least = 0.3826834f * distance;  // the sine of an eighth of a half turn
    return (std::fabs(across) > least ? across < 0 ? kLeft : kRight : 0) | (std::fabs(down) > least ? down < 0 ? kUp : kDown : 0);
}

void TouchControls::update() {
    uint32_t now = 0;
    idle_ = 0;
    for (const Finger& finger : fingers_) (finger.is_idle ? idle_ : now) |= finger.held;
    begun_ |= now & ~held_;
    held_ = now;
}

void TouchControls::set_aside(Control control) {
    if (shown()) next_aside_ |= 1u << control;
}

void TouchControls::set_faint(Control control) {
    if (shown()) next_faint_ |= 1u << control;
}

// What was said since the last picture holds now. A finger that lies on such a button holds nothing any more, also when it is back.
void TouchControls::take_aside() {
    aside_ = std::exchange(next_aside_, 0);
    faint_ = std::exchange(next_faint_, 0);
    uint32_t gone = is_aside(kPad) ? kDirections : 0;
    for (int control = 0; control < kPad; control++) gone |= is_aside(control) ? kButtons[control] : 0;
    for (Finger& finger : fingers_) finger.held &= ~gone;
    update();
}

uint32_t TouchControls::all() {
    uint32_t all = kDirections;
    for (const uint32_t button : kButtons) all |= button;
    return all;
}

TouchControls::Held TouchControls::take() {
    const Held held{held_, begun_, beside_};
    begun_ = 0;
    beside_ = came_ = false;
    for (Finger& finger : fingers_) finger.is_new = false;
    return held;
}

bool TouchControls::take_press() {
    if (!came_) return false;
    beside_ = came_ = false;
    for (Finger& finger : fingers_) finger.is_idle |= std::exchange(finger.is_new, false);
    update();
    begun_ &= held_;  // it may have left again
    return true;
}

// --- Looks -----------------------------------------------------------------------------------------------------------

int TouchControls::resting_place(Control control) const { return control == kPad ? kPadAtRest : control; }

int TouchControls::present_place(Control control) const {
    const uint32_t held = held_ | idle_;
    if (control != kPad) return held & kButtons[control] ? control + kPressed : control;
    const int column = held & kRight ? 1 : held & kLeft ? -1 : 0, row = held & kDown ? 1 : held & kUp ? -1 : 0;
    return kPadAtRest + 3 * row + column;
}

void TouchControls::rest() {
    for (int i = 0; i < kControls; i++) {
        const int place = resting_place(static_cast<Control>(i));
        looks_[i] = {place, place, {1, 1, 0, 0}, {}, {}, false, false, {}, {}};
    }
    aside_ = next_aside_ = faint_ = next_faint_ = 0;
    drawn_ = false;
}

// One control in one of its pictures. `size` is smaller than 1 for a pressed one.
void TouchControls::add(Control control, int place, float size, float opacity) {
    const Shape& shape = shapes_[control];
    const float middle_x = shape.x + shape.width / 2, middle_y = shape.y + shape.height / 2;
    const Stamp stamp{pieces_, place, control == kPad ? kPadPlace : kPlace, middle_x, middle_y, opacity};
    const float edge = stamp.side / 2, high = size * shape.height / kDrawn[control].height;  // pixels for each unit
    const float right = size * shape.width / 2, end = kDrawn[control].width / 2;  // of the control, in the window and the picture
    if (shape.round) return stamp.put({-edge * high, -edge * high, edge * high, edge * high}, {-edge, -edge, edge, edge});

    // The others change their proportions with the window, but their letters do not. So they are put together from parts.
    if (control == kL || control == kR) {
        constexpr float kLetter = 20;
        const float letter = kLetter * std::min(high, 2 * right / kDrawn[control].height);
        const float outside = right + (edge - end) * (right - letter) / (end - kLetter);
        stamp.put({-outside, -edge * high, -letter, edge * high}, {-edge, -edge, -kLetter, edge});
        stamp.put({-letter, -edge * high, letter, edge * high}, {-kLetter, -edge, kLetter, edge});
        stamp.put({letter, -edge * high, outside, edge * high}, {kLetter, -edge, edge, edge});
        return;
    }

    // A button with a word has round ends, the row with its symbol and its word, and between them nothing but its colours. Its right
    // end serves for both, because it has less on it. The word was drawn with letters of 14 units.
    const int number = control - kSelect;
    const float word = size * letters_[number] / 14;  // pixels for each unit
    constexpr float kOutside = 20, kRound = 24, kRim = 5, kAfterWord = 15, kRow = 14;
    const float row = kRow * word, drawn_row = row / high, top = 26 + kOutside;
    const float outside = right + kOutside * high, corner = right - kRound * high, rim = right - kRim * high;
    const float plain = 39.5f - end;  // between symbol and word
    for (const float half : {-1.0f, 1.0f}) {
        const float y1 = half < 0 ? -top * high : row, y2 = half < 0 ? -row : top * high;
        const float v1 = half < 0 ? -top : drawn_row, v2 = half < 0 ? -drawn_row : top;
        stamp.put({-outside, y1, -corner, y2}, {end + kOutside, v1, end - kRound, v2});
        stamp.put({-corner, y1, corner, y2}, {plain, v1, plain, v2});
        stamp.put({corner, y1, outside, y2}, {end - kRound, v1, end + kOutside, v2});
    }
    const float word_end = end - kAfterWord, word_begin = (control == kStatus && plain_status_ ? 42.3f : 8.7f) - end;
    const float word_right = right - size * after_[number], word_left = word_right - (word_end - word_begin) * word;
    stamp.put({-outside, -row, -rim, row}, {end + kOutside, -drawn_row, end - kRim, drawn_row});
    stamp.put({-rim, -row, word_left, row}, {end - kRim, -drawn_row, std::max(-word_begin, word_end), drawn_row});
    stamp.put({word_left, -row, word_right, row}, {word_begin, -kRow, word_end, kRow});
    stamp.put({word_right, -row, rim, row}, {word_end, -drawn_row, end - kRim, drawn_row});
    stamp.put({rim, -row, outside, row}, {end - kRim, -drawn_row, end + kOutside, drawn_row});
}

const std::vector<TouchControls::Piece>& TouchControls::pieces(double time) {
    pieces_.clear();
    if (!shown()) return pieces_;
    take_aside();
    const auto value = [&](const Glide& glide, const Curve& curve) {
        const double passed = time - glide.begin, part = glide.seconds > 0 ? passed / glide.seconds : passed < 0 ? 0 : 1;
        return glide.from + (glide.to - glide.from) * follow(curve, static_cast<float>(part));
    };
    // What turns back half way needs only half the time, as in a browser.
    const auto go = [&](Glide& glide, const Curve& curve, float to, double seconds, double wait = 0) {
        const float from = value(glide, curve);
        glide = {from, to, time + wait, screen_.still || !drawn_ ? 0 : seconds * std::min(1.0f, std::fabs(to - from))};
    };
    for (int i = 0; i < kControls; i++) {
        const Control control = static_cast<Control>(i);
        const int place = present_place(control), resting = resting_place(control);
        Look& look = looks_[i];
        if (is_aside(i) != look.aside) {
            look.aside = is_aside(i);
            go(look.away, kEaseOut, look.aside ? 1.0f : 0.0f, kFade, look.aside ? 0 : kWait);
        }
        if (is_faint(i) != look.faint) {
            look.faint = is_faint(i);
            go(look.clear, kEaseOut, look.faint ? 1.0f : 0.0f, kFade, look.faint ? 0 : kWait);
        }
        if (place != look.place) {
            const bool pressed = place != resting, turned = pressed && look.place != resting;
            if (pressed) look.away = {};  // somebody needs it before it is back
            if (!turned) {
                go(look.opacity, kEaseOut, pressed ? 1.0f : 0.0f, pressed ? kPress : kRelease);
                go(look.size, kSpring, pressed ? 1.0f : 0.0f, pressed ? kPress : kRelease);
            }
            const float start = screen_.still ? 1 : place == look.before ? 1 - value(look.change, kEaseOut) : 0;
            look.change = {start, 1, time, (turned ? kTurn : pressed ? kPress : kFade) * (1 - start)};
            look.before = look.place;
            look.place = place;
        }

        const float there = 1 - value(look.away, kEaseOut);
        if (there <= 0) continue;
        const float clear = value(look.clear, kEaseOut), idle = (upright_ ? 0.78f : 0.48f) * (1 - kFaintAtRest * clear);
        const float opacity = there * (idle + (1 - kFaintPressed * clear - idle) * value(look.opacity, kEaseOut));
        const float smaller = screen_.still ? 0 : control == kPad ? 0.02f : 0.06f, size = 1 - smaller * value(look.size, kSpring);
        // Both pictures together are as opaque as one.
        const float change = value(look.change, kEaseOut);
        if (change < 1) add(control, look.before, size, opacity * (1 - change) / (1 - opacity * change));
        add(control, look.place, size, opacity * change);
    }
    drawn_ = true;
    return pieces_;
}

}  // namespace beyond
