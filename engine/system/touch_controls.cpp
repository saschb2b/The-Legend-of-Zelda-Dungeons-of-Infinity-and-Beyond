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
// So much there is around one at rest and around the others. Beyond that lie the letters
constexpr float kShadow = 5, kGlow = 15;

// What each control stands for: gp_face2, gp_face1, gp_face3, gp_face4, gp_shoulderl, gp_shoulderr, gp_select, gp_start, gp_stickr.
constexpr uint32_t kButtons[] = {1u << 1, 1u << 0, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 8, 1u << 9, 1u << 11};

constexpr int kPressed = 10;     // so many places further, a button's picture is a pressed one
constexpr int kPadAtRest = 24;   // the place of the D-pad without a direction, in the middle of three rows of three
constexpr int kRing = 9, kKnob = 29, kLight = 31;  // of the stick. One place further is the knob that is pressed

// While the game is played: a finger may come down so far beside a button, in parts of its smaller side. That is 3 mm for a round one. PAUSE, BAG and STATUS
// open something, so they hear a little less far.
constexpr float kReach = 0.4f, kReachOfWords = 1 / 3.0f;
constexpr float kHold = 1.5f;    // units. So much nearer a finger that slides has to be to the next one
// A thumb steers so far around a D-pad or a stick that somebody has moved, in parts of its size.
constexpr float kAroundOwn = 0.75f;

// The D-pad: its quiet middle, in parts of its size.
constexpr float kQuiet = 0.09f;
// So far from the last tap, in the same parts, the next one means the same.
constexpr float kAgain = 0.25f;
// While the game is played its middle gives way. Once a thumb has gone one way for so many steps, that comes slowly to where it would be if the thumb pressed just
// that way: in each step by this part of what is missing, and never nearer to the thumb than this part of the way to the rim. tests/system_touch_thumb.cpp says
// how much that helps.
constexpr int kSteady = 15;
constexpr float kSettles = 0.06f, kPresses = 0.57f;
constexpr float kYields = 14;    // units. So far its picture goes along

// The stick, in parts of the D-pad's size: so far the thumb gets from its middle before that comes along. In parts of that: so far it has to go until something
// happens, and so far back until that ends. In eighths of a turn: so far it has to go past the border between two directions. The same thumb found them.
constexpr float kRim = 0.3f, kBegins = 0.28f, kEnds = 0.19f, kPast = 0.09f;
// Its ring, its knob and the light on the ring: how wide they are in parts of the D-pad's size, and in their places of the picture in units.
constexpr float kRingSize = 0.76f, kRingDrawn = 198, kKnobSize = 0.32f, kKnobDrawn = 150, kLightSize = 0.11f, kLightDrawn = 70;
// In parts of the D-pad's size, too: so far the light stays ahead of the knob's middle, and so far its corners are from its own.
constexpr float kLightAhead = 0.28f, kLightHalf = 0.063f;
// So many steps a thumb has to rest on the ring until it presses that, and so far from its middle, in parts of the D-pad's size: from half way to the ring to a
// little outside of it.
constexpr int kRests = 8;
constexpr float kRingBegins = 0.19f, kRingEnds = 0.6f;

// Seconds. A button goes down at once and comes back slowly. One that was set aside waits before it comes back, because one message
// often follows another, and so does one that has got faint, and one that grows again after a message.
constexpr double kPress = 0.045, kRelease = 0.18, kFade = 0.15, kTurn = 0.05, kWait = 0.25;
// The light around one that has something new.
constexpr double kLights = 1.6;

// How much a faint one loses of its opacity, at rest and while it is pressed.
constexpr float kFaintAtRest = 0.7f, kFaintPressed = 0.55f;

// So large they are on an upright phone while nobody has chosen a size: nothing else needs the room there, and a large thumb misses fewer of them. A tablet
// is as wide as this at least, in units. Everything is larger there anyway.
constexpr float kUprightSize = 1.3f, kTablet = 600;

// How opaque they are if the player hardly wants to see them.
constexpr float kHardlyAtRest = 0.1f, kHardlyPressed = 0.45f;

// Seconds, too: into another layout. The D-pad and the ring follow the thumb and go home, the knob goes back to the middle: after this time they have made two
// thirds of the way.
constexpr double kMove = 0.16;
// One that goes further than so many times its own width does not fly across the picture.
constexpr float kFar = 1.5f;
constexpr float kFollow = 0.04f, kGoHome = 0.07f, kKnobBack = 0.03f;

float mix(float from, float to, float part) { return from + (to - from) * part; }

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

TouchControls::TouchControls() {
    find_places();
    rest();
}

bool TouchScreen::operator==(const TouchScreen& other) const {
    const auto all = [](const TouchScreen& one) {
        return std::tie(one.width, one.height, one.density, one.left, one.top, one.right, one.bottom, one.still);
    };
    return all(*this) == all(other);
}

void TouchControls::set_screen(const TouchScreen& screen) {
    if (screen == screen_) return;
    release_all();  // the buttons move away from under the fingers
    tap_ = {};
    screen_ = screen;
    find_places();
    shown_ = scene();  // nothing glides there
}

void TouchControls::choose(const Choice& choice) {
    const auto all = [](const Choice& one) { return std::tie(one.stick, one.size, one.clear); };
    if (all(choice) == all(choice_)) return;
    if (choice.size != choice_.size && (use() != kPage || upright_)) keep_held();
    choice_ = choice;
    find_places();
}

void TouchControls::name(const Words& words) {
    if (use() != kPage) keep_held();
    words_ = words;
    for (TouchWord& word : words_) {
        if (word.width <= kWidest) continue;
        word.size = kWidest / word.width;
        word.width = kWidest;
    }
    find_places();
}

void TouchControls::use_shoulders(bool on) {
    if (has_shoulders_ == on) return;
    if (use() != kPage || upright_) keep_held();
    has_shoulders_ = on;
    find_places();
}

void TouchControls::put(bool upright, const TouchLayout& layout, bool at_once) {
    if (layouts_[upright] == layout) return;
    layouts_[upright] = layout;
    if (upright != upright_) return;
    if (use() != kPage || upright_) keep_held();
    find_places();
    is_carried_ |= at_once;
}

float TouchControls::size() const {
    if (choice_.size > 0) return choice_.size;
    return upright_ && static_cast<float>(screen_.width) < kTablet * screen_.density ? kUprightSize : 1;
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
    int control = seen ? find(x, y) : kControls;
    const bool on_sign = seen && means_sign(x, y, control);
    if (on_sign) control = sign_.control;
    if (control == kControls) {
        beside_ = true;
        return shown() && !seen;
    }
    if (control == kPad) take_pad(x, y);
    fingers_.push_back({finger, control});
    Finger& one = fingers_.back();
    if (on_sign) {
        one.held = kButtons[control];
        one.on_sign = one.stays = true;
        update();
    }
    if (control == kPad) {
        // The stick is where the thumb comes down. But a page that lies around it has a place for it, and there it is pushed at once, like the D-pad.
        const Shape& pad = shape(kPad);
        const bool again = is_again(x, y);
        one.is_beside = !again && !pad.contains(x, y);
        one.middle = stick_follows() ? Point{x, y} : again ? tap_.middle : Point{pad.x + pad.width / 2, pad.y + pad.height / 2};
        one.ring = again ? tap_.ring : pad;
        one.rests = use() == kPlay && knows_stick_ ? kRests + 1 : 0;
    }
    point(one, x, y);
    return true;
}

// What a finger means that comes down there: a button, the D-pad or kControls for none of them.
int TouchControls::find(float x, float y) const {
    const int button = find_button(x, y, is_free(y), true, kControls);
    if (is_aside(kPad)) return button;
    if (is_again(x, y) && (use() == kShow || button == kControls || shape(static_cast<Control>(button)).away(x, y) > 0)) return kPad;
    const float away = shape(kPad).away(x, y);
    if (away <= 0) return kPad;
    if (!is_free(y) || !is_corner(x, y)) return button;
    return button == kControls || away < shape(static_cast<Control>(button)).away(x, y) ? kPad : button;
}

// Whether a finger that comes down there means the sign and not what it would press `otherwise`. A sign is small, so it has as much around it as a finger needs, up
// to where a button is nearer. Only one that lies right there comes before it, and not the corner in which a thumb steers.
bool TouchControls::means_sign(float x, float y, int otherwise) const {
    if (use() != kPlay || sign_.control == kControls || is_aside(sign_.control)) return false;
    const Shape& sign = sign_.shape;
    const float more = std::max(0.0f, 9 * finger() / 7 - sign.width) / 2, higher = std::max(0.0f, finger() - sign.height) / 2;
    const Shape around = {sign.x - more, sign.y - higher, sign.width + 2 * more, sign.height + 2 * higher};
    return around.contains(x, y) && (otherwise == kControls || std::max(0.0f, sign.away(x, y)) < shape(static_cast<Control>(otherwise)).away(x, y));
}

// Whether a thumb taps on the same place again. Whoever changes the size with the D-pad does that, on the page that shows how large it gets, and there the D-pad
// moves away from under the thumb. An upright page has it as large afterwards.
bool TouchControls::is_again(float x, float y) const {
    const bool may_have_moved = use() == kShow || (upright_ && use() == kPage);
    return may_have_moved && tap_.is_there && std::hypot(x - tap_.at.x, y - tap_.at.y) < kAgain * usual_.shapes[kPad].width;
}

// The button that a finger lies on, or with `near` the nearest one that is not too far away. `comes` says whether it has just come: one that slides has to get
// right onto PAUSE, BAG or STATUS. What it has `held` so far it keeps a little longer, so that nothing flickers between two of them.
int TouchControls::find_button(float x, float y, bool near, bool comes, int held) const {
    int found = kControls;
    float nearest = 0;
    for (int control = 0; control < kPad; control++) {
        if (is_aside(control)) continue;
        const Shape& one = places().shapes[control];
        const bool has_word = control >= kSelect;
        const float reach = near && (comes || !has_word || control == held) ? (has_word ? kReachOfWords : kReach) * std::min(one.width, one.height) : 0;
        const float away = one.away(x, y) - (near && control == held ? kHold * screen_.density : 0);
        if (away > reach || (found != kControls && away >= nearest)) continue;
        found = control;
        nearest = away;
    }
    return found;
}

// The part of the screen in which a thumb steers wherever it comes down: on the D-pad's side, below where L is on a page and up to where PAUSE is there, or half of an
// upright phone.
// If somebody has moved the D-pad it is as much around that. Not beside a thumb that already lies on it: that is a palm.
bool TouchControls::is_corner(float x, float y) const {
    for (const Finger& finger : fingers_) {
        if (finger.control == kPad && !finger.is_beside && !finger.stays) return false;
    }
    const Shape& pad = shape(kPad);
    if (is_own_ && layouts_[upright_].places[kPad].is_own && pad.same(own_.shapes[kPad])) return pad.away(x, y) < kAroundOwn * pad.width;
    const Shape &above = home_.shapes[is_swapped_ ? kR : kL], &word = usual_.shapes[is_swapped_ ? kStart : kSelect];
    if (y < above.y + above.height) return false;
    const float middle = static_cast<float>(screen_.width) / 2;
    if (is_swapped_) return x > std::min(upright_ ? middle : word.x + word.width, pad.x);
    return x < std::max(upright_ ? middle : word.x, pad.x + pad.width);
}

// A thumb comes that steers. Two of them can press two directions of the D-pad together, as long as both lie on it. Otherwise the last one counts.
void TouchControls::take_pad(float x, float y) {
    const bool is_on = !choice_.stick && (is_again(x, y) || shape(kPad).contains(x, y));
    for (Finger& other : fingers_) {
        if (other.control != kPad || (is_on && !other.is_beside)) continue;
        other.held = 0;
        other.stays = true;
    }
}

// The one that steers. nullptr if there is none.
const TouchControls::Finger* TouchControls::thumb() const {
    for (auto finger = fingers_.rbegin(); finger != fingers_.rend(); ++finger) {
        if (finger->control == kPad && !finger->stays) return &*finger;
    }
    return nullptr;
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
    if (found->control == kPad && !found->stays) {
        if (use() != kPlay && may_press_ring(*found)) press_ring(*found);  // one step
        tap_ = {use() != kPlay && !found->is_beside && (found->presses_ring || !stick_follows()), found->at, found->middle, found->ring};
    }
    fingers_.erase(found);
    update();
    return true;
}

void TouchControls::release_all() {
    fingers_.clear();
    held_ = begun_ = idle_ = 0;
}

void TouchControls::point(Finger& finger, float x, float y) {
    finger.at = {x, y};
    if (finger.stays) return;
    if (finger.control == kPad) return steer(finger, x, y);
    // Any other finger may slide from button to button.
    finger.is_near |= is_free(y);
    finger.control = find_button(x, y, finger.is_near, false, finger.control);
    finger.held = finger.control == kControls ? 0 : kButtons[finger.control];
    update();
}

// While the game is played, and on a page above them, the D-pad and the ring of the stick give way: when the thumb gets past the rim, the middle comes along. So the
// way back is never longer than from there, however far the thumb has gone.
void TouchControls::steer(Finger& finger, float x, float y) {
    const float across = x - finger.middle.x, down = y - finger.middle.y, far = std::hypot(across, down);
    const float rim = shape(kPad).width * (choice_.stick ? kRim : 0.5f);
    if (is_free() && far > rim) {
        finger.middle.x += across * (1 - rim / far);
        finger.middle.y += down * (1 - rim / far);
    }
    finger.held = is_aside(kPad) ? 0 : direction(finger);
    update();
    begun_ &= held_ | ~kDirections;  // a thumb may cross several directions within a step, only the last one counts
}

// Eight equal parts around a quiet middle. They go on outside of the D-pad. The stick has something to hold on to at each border.
uint32_t TouchControls::direction(const Finger& finger) const {
    const float across = finger.at.x - finger.middle.x, down = finger.at.y - finger.middle.y, far = std::hypot(across, down), size = shape(kPad).width;
    if (!choice_.stick) {
        if (far < kQuiet * size) return 0;
        const float least = 0.3826834f * far;  // the sine of an eighth of a half turn
        return (std::fabs(across) > least ? across < 0 ? kLeft : kRight : 0) | (std::fabs(down) > least ? down < 0 ? kUp : kDown : 0);
    }
    constexpr uint32_t kAround[] = {kRight, kRight | kDown, kDown, kDown | kLeft, kLeft, kLeft | kUp, kUp, kUp | kRight};
    if (far < (finger.held ? kEnds : kBegins) * kRim * size) return 0;
    const float turn = std::atan2(down, across) * 1.2732395f;  // in eighths of a whole one, from right over down
    for (int i = 0; i < 8; i++) {
        if (kAround[i] == finger.held && std::fabs(std::remainder(turn - static_cast<float>(i), 8.0f)) < 0.5f + kPast) return finger.held;
    }
    return kAround[(static_cast<int>(std::lround(turn)) + 8) % 8];
}

// The buttons move away from under the fingers. What they hold they go on holding until they leave, and press nothing else on the way.
void TouchControls::keep_held() {
    for (Finger& finger : fingers_) finger.stays |= finger.control != kPad;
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

void TouchControls::set_sign(Control control, const Shape& shape) {
    if (shown() && control < kPad) next_sign_ = {control, shape};
}

void TouchControls::set_thing(Control control, int surface) {
    if (shown() && control <= kY) next_things_[control] = surface;
}

void TouchControls::light_up(Control control) {
    if (shown() && control <= kY) lights_ |= 1u << control;
}

bool TouchControls::is_on_sign() const {
    return std::any_of(fingers_.begin(), fingers_.end(), [](const Finger& finger) { return finger.on_sign; });
}

// What was said since the last picture holds now. A finger that lies on a button that goes lets go of it, and one that lies where it comes back does not press
// it. Nor does one that holds nothing when the game goes on, for a near miss counts from then on.
void TouchControls::begin_picture() {
    const Use before = use_;
    use_ = static_cast<Use>(std::max(0, std::exchange(next_use_, -1)));
    const bool goes_on = use_ == kPlay && before != kPlay;
    turns_ = (use_ == kPage) != (before == kPage);
    const Places &was = places(before), &now = places();
    if (!std::equal(std::begin(was.shapes), std::end(was.shapes), now.shapes, [](const Shape& a, const Shape& b) { return a.same(b); })) keep_held();
    if (use_ != kPage && !has_shoulders_) next_aside_ |= 1u << kL | 1u << kR;
    const uint32_t gone = next_aside_ & ~aside_, back = aside_ & ~next_aside_;
    aside_ = std::exchange(next_aside_, 0);
    faint_ = std::exchange(next_faint_, 0);
    sign_ = std::exchange(next_sign_, {});
    std::copy(std::begin(next_things_), std::end(next_things_), things_);
    std::fill(std::begin(next_things_), std::end(next_things_), -1);
    uint32_t away = is_aside(kPad) ? kDirections : 0;
    for (int control = 0; control < kPad; control++) away |= is_aside(control) ? kButtons[control] : 0;
    for (Finger& finger : fingers_) {
        finger.held &= ~away;
        if (finger.control == kPad) continue;
        const int below = find_button(finger.at.x, finger.at.y, finger.is_near || is_free(finger.at.y), false, finger.control);
        finger.stays |= (gone >> finger.control & 1) || (back >> below & 1) || (goes_on && finger.control == kControls);
    }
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
    beside_ = came_ = is_said_ = false;
    for (Finger& finger : fingers_) {
        finger.is_new = false;
        settle(finger);
    }
    return held;
}

// A thumb feels no edge, so with each turn it lies a little more beside where it believes to be, until "up" is "up and left". While it goes on one way it means
// that way, so the middle comes quietly to where it belongs. What is held does not change by that. The stick has no need of it, its ring is small.
void TouchControls::settle(Finger& finger) {
    if (finger.control != kPad || finger.stays || !is_free()) return;
    if (choice_.stick) return rest_on_stick(finger);
    if (!finger.held || finger.held != std::exchange(finger.last, finger.held)) finger.steady = 0;
    if (++finger.steady <= kSteady) return;
    const float right = finger.held & kRight ? 1.0f : finger.held & kLeft ? -1.0f : 0.0f, down = finger.held & kDown ? 1.0f : finger.held & kUp ? -1.0f : 0.0f;
    const float far = std::hypot(finger.at.x - finger.middle.x, finger.at.y - finger.middle.y);
    const float part = std::min(far, kPresses * shape(kPad).width / 2) / std::hypot(right, down);
    finger.middle.x = mix(finger.middle.x, finger.at.x - right * part, kSettles);
    finger.middle.y = mix(finger.middle.y, finger.at.y - down * part, kSettles);
}

// Whoever has never used a stick presses "up" on its ring as on a D-pad, and waits. So a thumb that rests there goes that way after a moment, until somebody pushes the
// stick for the first time. From then on a thumb may rest there. Who comes down near the middle wants to push it. On a page nobody rests: there the ring is a D-pad
// for everybody who does not push it, and a tap on it is one step.
void TouchControls::rest_on_stick(Finger& finger) {
    if (finger.presses_ring) return;
    if (finger.held) {
        knows_stick_ |= use() == kPlay;
        finger.rests = kRests + 1;
    }
    if (finger.rests > kRests) return;
    const bool may_press = may_press_ring(finger);
    if (++finger.rests > kRests && may_press) press_ring(finger);
}

// Whether that may still come. Until then the ring stays where it is.
bool TouchControls::may_press_ring(const Finger& finger) const {
    if (finger.held || finger.rests > kRests || !stick_follows() || (knows_stick_ && use() == kPlay)) return false;
    const Shape& ring = finger.ring;
    const float far = std::hypot(finger.at.x - ring.x - ring.width / 2, finger.at.y - ring.y - ring.height / 2) / ring.width;
    return far > kRingBegins && far < kRingEnds;
}

void TouchControls::press_ring(Finger& finger) {
    finger.middle = {finger.ring.x + finger.ring.width / 2, finger.ring.y + finger.ring.height / 2};
    finger.presses_ring = true;
    steer(finger, finger.at.x, finger.at.y);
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

int TouchControls::resting_place(Control control) const { return control != kPad ? control : choice_.stick ? kRing : kPadAtRest; }

int TouchControls::present_place(Control control) const {
    const uint32_t held = held_ | idle_;
    if (control != kPad) return held & kButtons[control] ? control + kPressed : control;
    if (choice_.stick) return thumb() ? kRing + kPressed : kRing;
    const int column = held & kRight ? 1 : held & kLeft ? -1 : 0, row = held & kDown ? 1 : held & kUp ? -1 : 0;
    return kPadAtRest + 3 * row + column;
}

void TouchControls::rest() {
    for (int i = 0; i < kControls; i++) {
        looks_[i] = {};
        looks_[i].place = looks_[i].before = resting_place(static_cast<Control>(i));
        looks_[i].change = {1, 1, 0, 0};
    }
    aside_ = next_aside_ = faint_ = next_faint_ = lights_ = 0;
    sign_ = next_sign_ = {};
    for (int* const things : {things_, next_things_}) std::fill(things, things + kY + 1, -1);
    drawn_ = false;
}

float TouchControls::Curve::at(float time) const {
    const auto way = [](float first, float second, float s) {
        const float rest = 1 - s;
        return 3 * rest * rest * s * first + 3 * rest * s * s * second + s * s * s;
    };
    if (time <= 0 || time >= 1) return time <= 0 ? 0.0f : 1.0f;
    float low = 0, high = 1;
    for (int i = 0; i < 16; i++) {
        const float middle = (low + high) / 2;
        (way(x1, x2, middle) < time ? low : high) = middle;
    }
    return way(y1, y2, (low + high) / 2);
}

float TouchControls::Glide::at(double time, const Curve& curve) const {
    const double passed = time - begin, part = seconds > 0 ? passed / seconds : passed < 0 ? 0 : 1;
    return from + (to - from) * curve.at(static_cast<float>(part));
}

// How the buttons have to look now, whatever is pressed.
TouchControls::Scene TouchControls::scene() const {
    Scene scene;
    scene.use = use();
    std::copy(std::begin(places().shapes), std::end(places().shapes), scene.shapes);
    std::fill(std::begin(scene.there), std::end(scene.there), 1.0f);
    std::copy(std::begin(places().letters), std::end(places().letters), scene.letters);
    std::copy(std::begin(places().after), std::end(places().after), scene.after);
    const float usual = upright_ ? 0.78f : 0.48f, clear = use() == kPage ? 0.5f : std::clamp(choice_.clear, 0.0f, 1.0f);
    scene.resting = clear < 0.5f ? mix(kHardlyAtRest, usual, 2 * clear) : mix(usual, 1, 2 * clear - 1);
    scene.pressed = clear < 0.5f ? mix(kHardlyPressed, 1, 2 * clear) : 1;
    return scene;
}

// Everything moves on to where it has to be at this time: into the layout of a page or of the game, and with the thumb.
void TouchControls::glide(double time) {
    const Scene now = scene();
    const float passed = static_cast<float>(std::max(0.0, time - time_));
    time_ = time;
    const auto same = [](const Shape& a, const Shape& b) { return a.same(b); };
    if (!std::equal(std::begin(now.shapes), std::end(now.shapes), to_.shapes, same) ||
        std::tie(now.resting, now.pressed) != std::tie(to_.resting, to_.pressed)) {
        const double wait = drawn_ && to_.use == kMessage && now.use == kPlay ? kWait : 0;
        from_ = shown_;
        to_ = now;
        way_ = {0, 1, time + wait, screen_.still || !drawn_ || is_carried_ ? 0 : kMove};
    }
    is_carried_ = false;
    to_.use = now.use;
    const float part = way_.at(time);
    for (int i = 0; i < kControls; i++) {
        const Shape &from = from_.shapes[i], &to = to_.shapes[i];
        const bool is_far = std::hypot(to.x + to.width / 2 - from.x - from.width / 2, to.y + to.height / 2 - from.y - from.height / 2) > kFar * to.width;
        const float way = !is_far ? part : part < 0.5f ? 0.0f : 1.0f;
        shown_.there[i] = !is_far ? mix(from_.there[i], 1, part) : part < 0.5f ? from_.there[i] * (1 - 2 * part) : 2 * part - 1;
        shown_.shapes[i] = {mix(from.x, to.x, way), mix(from.y, to.y, way), mix(from.width, to.width, way), mix(from.height, to.height, way), to.round};
        if (i < kSelect || i > kStatus) continue;
        const int word = i - kSelect;
        shown_.letters[word] = mix(from_.letters[word], to_.letters[word], way);
        shown_.after[word] = mix(from_.after[word], to_.after[word], way);
    }
    shown_.resting = mix(from_.resting, to_.resting, part);
    shown_.pressed = mix(from_.pressed, to_.pressed, part);

    // The D-pad only yields a little to the thumb, but the ring is where the thumb has it, and the knob is below the thumb.
    const Finger* const finger = thumb();
    const Shape& pad = choice_.stick ? shown_.shapes[kPad] : to_.shapes[kPad];
    const auto limit = [](Point way, float most) {
        const float far = std::hypot(way.x, way.y);
        return far > most ? Point{way.x * most / far, way.y * most / far} : way;
    };
    const auto approach = [&](Point& point, const Point& to, float seconds) {
        const float left = screen_.still || !drawn_ || seconds <= 0 ? 0 : std::exp(-passed / seconds);
        point = {to.x + (point.x - to.x) * left, to.y + (point.y - to.y) * left};
        if (std::hypot(point.x - to.x, point.y - to.y) < 0.1f) point = to;
    };
    const bool has_middle = finger && !may_press_ring(*finger);
    const Point away = has_middle ? Point{finger->middle.x - pad.x - pad.width / 2, finger->middle.y - pad.y - pad.height / 2} : Point{};
    if (choice_.stick) {
        approach(pad_, away, finger ? 0 : kGoHome);
        approach(knob_, finger ? limit({finger->at.x - finger->middle.x, finger->at.y - finger->middle.y}, kRim * pad.width) : Point{}, finger ? 0 : kKnobBack);
    } else {
        approach(pad_, screen_.still ? Point{} : limit(away, kYields * screen_.density), finger ? kFollow : kGoHome);
        knob_ = {};
    }
}

TouchControls::Shape TouchControls::visible_part(Control control, const Shape& shape) const {
    if (control != kPad || !choice_.stick) return shape;
    const float wide = shape.width * kRingSize, beside = (shape.width - wide) / 2;
    return {shape.x + beside, shape.y + beside, wide, wide, shape.round};
}

TouchControls::Shape TouchControls::seen(Control control) const {
    Shape shape = visible_part(control, drawn_ ? shown_.shapes[control] : this->shape(control));
    if (control == kPad) shape.x += pad_.x, shape.y += pad_.y;
    return shape;
}

// All that is in a place, with the shadow or the light around it. Its middle goes there. What is `drawn` units wide in it gets `wide` pixels.
void TouchControls::add_whole(int place, Point middle, float wide, float drawn, float side, float opacity) {
    const float around = place < kPressed ? kShadow : kGlow, part = std::min(0.5f, (drawn / 2 + around) / side), half = part * side * wide / drawn;
    pieces_.push_back({place, middle.x - half, middle.y - half, 2 * half, 2 * half, opacity, 0.5f - part, 0.5f - part, 0.5f + part, 0.5f + part});
}

// One control in one of its pictures. `size` is smaller than 1 for a pressed one.
void TouchControls::add(Control control, int place, float size, float opacity) {
    const Shape& shape = shown_.shapes[control];
    const float middle_x = shape.x + shape.width / 2, middle_y = shape.y + shape.height / 2;
    if (control == kPad) {
        const bool is_ring = place == kRing || place == kRing + kPressed;
        const float wide = shape.width * (is_ring ? kRingSize : size), drawn = is_ring ? kRingDrawn : kDrawn[kPad].width;
        return add_whole(place, {middle_x + pad_.x, middle_y + pad_.y}, wide, drawn, kPadPlace, opacity);
    }
    if (shape.round) return add_whole(place, {middle_x, middle_y}, size * shape.width, kDrawn[control].width, kPlace, opacity);

    // The others change their proportions with the window, but their letters do not. So they are put together from parts.
    const Stamp stamp{pieces_, place, kPlace, middle_x, middle_y, opacity};
    constexpr float kOutside = 20, edge = kPlace / 2, top = kDrawn[kL].height / 2 + kOutside;  // the shadow or the light is on so much of what is outside
    const float high = size * shape.height / kDrawn[control].height;  // pixels for each unit
    const float right = size * shape.width / 2, end = kDrawn[control].width / 2;  // of the control, in the window and the picture
    if (control == kL || control == kR) {
        constexpr float kLetter = 20;
        const float letter = kLetter * std::min(high, 2 * right / kDrawn[control].height);
        const float outside = right + (edge - end) * (right - letter) / (end - kLetter);
        stamp.put({-outside, -top * high, -letter, top * high}, {-edge, -top, -kLetter, top});
        stamp.put({-letter, -top * high, letter, top * high}, {-kLetter, -top, kLetter, top});
        stamp.put({letter, -top * high, outside, top * high}, {kLetter, -top, edge, top});
        return;
    }

    // A button with a word has round ends, the row with its symbol and its word, and between them nothing but its colours. Its right
    // end serves for both, because it has less on it. The symbol was drawn for letters of 14 units.
    const int number = control - kSelect;
    const TouchWord& word = words_[static_cast<size_t>(number)];
    const float letters = size * shown_.letters[number], symbol = letters / 14;  // the second one is pixels for each unit
    constexpr float kRound = 24, kEdge = 5, kSymbol = 8.7f, kAfterSymbol = 42.3f, kAfterWord = 15, kRow = 14;
    const float row = kRow * symbol, drawn_row = row / high;
    const float outside = right + kOutside * high, corner = right - kRound * high, rim = right - kEdge * high;
    const float plain = 39.5f - end;  // beside the symbol
    for (const float half : {-1.0f, 1.0f}) {
        const float y1 = half < 0 ? -top * high : row, y2 = half < 0 ? -row : top * high;
        const float v1 = half < 0 ? -top : drawn_row, v2 = half < 0 ? -drawn_row : top;
        stamp.put({-outside, y1, -corner, y2}, {end + kOutside, v1, end - kRound, v2});
        stamp.put({-corner, y1, corner, y2}, {plain, v1, plain, v2});
        stamp.put({corner, y1, outside, y2}, {end - kRound, v1, end + kOutside, v2});
    }
    const bool has_symbol = control != kStatus || !places().plain_status;
    const float word_right = right - size * shown_.after[number], word_left = word_right - word.width * letters;
    const float symbol_left = has_symbol ? word_left - (kAfterSymbol - kSymbol) * symbol : word_left;
    stamp.put({-outside, -row, -rim, row}, {end + kOutside, -drawn_row, end - kEdge, drawn_row});
    stamp.put({-rim, -row, symbol_left, row}, {end - kEdge, -drawn_row, end - (has_symbol ? kSymbol : kAfterWord), drawn_row});
    if (has_symbol) stamp.put({symbol_left, -row, word_left, row}, {kSymbol - end, -kRow, kAfterSymbol - end, kRow});
    stamp.put({word_left, -row, word_right, row}, {plain, -drawn_row, plain, drawn_row});
    stamp.put({word_right, -row, rim, row}, {end - kAfterWord, -drawn_row, end - kEdge, drawn_row});
    stamp.put({rim, -row, outside, row}, {end - kEdge, -drawn_row, end + kOutside, drawn_row});
    add_word(word, {middle_x + word_left, middle_y}, letters, opacity);
}

// It begins at `from`, which is as high as the middle of its capitals, with letters of this size.
void TouchControls::add_word(const TouchWord& word, Point from, float size, float opacity) {
    constexpr float kSide = 256, kCapitals = 0.714f;  // a place of the picture, in its pixels, and how high capitals are, in sizes of letters
    size *= word.size;
    const float pixel = size / TouchLetters::kSize, wide = TouchLetters::kWidth * pixel, high = TouchLetters::kHeight * pixel;
    const float top = from.y + kCapitals / 2 * size - TouchLetters::kLine * pixel;
    for (const TouchWord::Letter& letter : word.letters) {
        const int x = letter.cell % TouchLetters::kInRow * TouchLetters::kWidth, y = TouchLetters::kRows[letter.cell / TouchLetters::kInRow];
        const float u = static_cast<float>(x % 256) / kSide, v = static_cast<float>(y) / kSide;
        pieces_.push_back({x / 256, from.x + letter.middle * size - wide / 2, top, wide, high, opacity, u, v, u + TouchLetters::kWidth / kSide,
                           v + TouchLetters::kHeight / kSide, true});
    }
}

// The knob, and the light for the direction in which it goes. That is on the ring until the knob comes, which pushes it along, because nobody sees what is
// below a thumb. `held` is how much the thumb is there, 0 to 1.
void TouchControls::add_knob(float held, float opacity) {
    const Shape& pad = shown_.shapes[kPad];
    const Point ring = {pad.x + pad.width / 2 + pad_.x, pad.y + pad.height / 2 + pad_.y}, middle = {ring.x + knob_.x, ring.y + knob_.y};
    const uint32_t way = held_ | idle_;
    const float right = way & kRight ? 1.0f : way & kLeft ? -1.0f : 0.0f, down = way & kDown ? 1.0f : way & kUp ? -1.0f : 0.0f;
    if (right != 0 || down != 0) {
        const float slant = std::hypot(right, down), along = (knob_.x * right + knob_.y * down) / slant, edge = kLightHalf * pad.width;
        const float far = std::max(kRingSize / 2 * pad.width, along + kLightAhead * pad.width) / slant;
        // A window may be a single pixel for a moment. Where the light has no room, it lies at the left or the upper edge.
        const auto inside = [edge](float at, int size) { return std::max(std::min(at, static_cast<float>(size) - edge), edge); };
        const Point light = {inside(ring.x + right * far, screen_.width), inside(ring.y + down * far, screen_.height)};
        add_whole(kLight, light, kLightSize * pad.width, kLightDrawn, kPadPlace, opacity);
    }
    if (held < 1) add_whole(kKnob, middle, kKnobSize * pad.width, kKnobDrawn, kPadPlace, opacity * (1 - held) / (1 - opacity * held));
    if (held > 0) add_whole(kKnob + 1, middle, kKnobSize * pad.width, kKnobDrawn, kPadPlace, opacity * held);
}

const std::vector<TouchControls::Piece>& TouchControls::pieces(double time, bool is_new) {
    pieces_.clear();
    discs_.clear();
    if (!shown()) return pieces_;
    if (is_new) {
        is_told_ |= next_use_ >= 0 || next_aside_;
        begin_picture();
    }
    glide(time);
    // The first rooms of the program say nothing, and the title after them has no use for any. So nobody should have seen them until then.
    if (!is_told_) return pieces_;
    // What turns back half way needs only half the time, as in a browser.
    const auto go = [&](Glide& glide, const Curve& curve, float to, double seconds, double wait = 0) {
        const float from = glide.at(time, curve);
        glide = {from, to, time + wait, screen_.still || !drawn_ ? 0 : seconds * std::min(1.0f, std::fabs(to - from))};
    };
    for (int i = 0; i < kControls; i++) {
        const Control control = static_cast<Control>(i);
        const int place = present_place(control), resting = resting_place(control);
        Look& look = looks_[i];
        if (is_aside(i) != look.aside) {
            look.aside = is_aside(i);
            go(look.away, kEaseOut, look.aside ? 1.0f : 0.0f, kFade, look.aside || turns_ ? 0 : kWait);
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
            const float start = screen_.still || !drawn_ ? 1 : place == look.before ? 1 - look.change.at(time) : 0;
            look.change = {start, 1, time, (turned ? kTurn : pressed ? kPress : kFade) * (1 - start)};
            look.before = look.place;
            look.place = place;
        }

        const bool has_thing = i <= kY && things_[i] >= 0;
        if (has_thing) look.thing = things_[i];
        if (has_thing != std::exchange(look.has_thing, has_thing)) go(look.picture, kEaseOut, has_thing ? 1.0f : 0.0f, kFade);
        if (lights_ >> i & 1) look.light = {0, 1, time + kWait, kLights};

        const float there = (1 - look.away.at(time)) * shown_.there[i];
        if (there <= 0) continue;
        const float clear = look.clear.at(time), held = look.opacity.at(time);
        const float opacity = there * mix(shown_.resting * (1 - kFaintAtRest * clear), shown_.pressed * (1 - kFaintPressed * clear), held);
        const float smaller = screen_.still ? 0 : control == kPad ? 0.02f : 0.06f, size = 1 - smaller * look.size.at(time, kSpring);
        const float picture = look.picture.at(time);
        if (picture > 0) {
            const Shape& shape = shown_.shapes[i];
            discs_.push_back({control, look.thing, shape.x + shape.width / 2, shape.y + shape.height / 2, size * shape.width / 2, opacity * picture, held, look.light.at(time, kEven)});
            if (picture >= 1) continue;
        }
        // Two pictures together are as opaque as one.
        const float below = opacity * (1 - picture) / (1 - opacity * picture), change = look.change.at(time);
        if (change < 1) add(control, look.before, size, below * (1 - change) / (1 - below * change));
        add(control, look.place, size, below * change);
        if (control == kPad && choice_.stick) add_knob(held, below);
    }
    lights_ = 0;
    drawn_ = true;
    return pieces_;
}

}  // namespace beyond
