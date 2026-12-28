// Where the buttons on a touch screen lie: the places and sizes of the website's CSS, and what becomes of them when the player wants them larger or
// smaller, or has moved them. All lengths are units here, up to the moment when somebody puts a button into the window.
#include <algorithm>
#include <cmath>
#include <utility>

#include "system/touch_controls.h"

namespace beyond {

namespace {

constexpr float kFinger = 44;    // 7 mm, see TouchControls::finger
constexpr float kApart = 6;      // so far from each other larger ones are put
constexpr float kEnough = 5.5f;  // and so far they have to be at least. A little less, or what is lost in the numbers would decide
constexpr float kAlmost = 0.01f;  // of a pixel, for the same
constexpr float kStep = 4;       // so fine room is looked for
constexpr float kInwards = 40;   // so much further to the middle than always one may lie during a message

// What the player can choose for each, compared to always.
constexpr float kSmallest = 0.8f, kLargest = 1.5f;

// Nothing gets smaller than a finger needs it, except what always was.
float grow(float length, float size) { return size >= 1 ? size * length : std::max(size * length, std::min(length, kFinger)); }

// The four round buttons, in sizes of one of them from the upper left corner of the square around all of them.
struct Place {
    float right, down;
};
constexpr Place kRound[] = {{1.82f, 0.91f}, {0.91f, 1.82f}, {0, 0.91f}, {0.91f, 0}};
constexpr float kAround = 2.82f;  // the side of that square

// So much lower than the four round buttons the D-pad has to lie, so that it can pass them. 0 if it does not reach so far to the right.
float way_past(float pad_middle, float pad, float round_left, float key) {
    const float reach = (pad + key) / 2 + kApart;
    float way = 0;
    for (const Place& place : kRound) {
        const float across = round_left + (place.right + 0.5f) * key - pad_middle;
        if (across < reach) way = std::max(way, (place.down + 0.5f - kAround / 2) * key + std::sqrt(reach * reach - across * across));
    }
    return way;
}

bool has_word(int control) { return control == TouchControls::kSelect || control == TouchControls::kStart || control == TouchControls::kStatus; }

// How high the row with hearts and counters is that the game's scripts put above a picture of this height: NovaStatusAbove and NovaStatus_Scale.
float status_row(int picture) {
    const float fits = static_cast<float>(picture) / 224;
    return 37 * std::max(std::min(fits, 2.0f), 0.75f * fits) + 1;
}

}  // namespace

float TouchControls::Shape::away(float at_x, float at_y) const {
    const float across = std::fabs(at_x - x - width / 2), down = std::fabs(at_y - y - height / 2);
    if (round) return std::hypot(across, down) - width / 2;
    const float right = across - width / 2, below = down - height / 2;
    return std::max(right, below) <= 0 ? std::max(right, below) : std::hypot(std::max(right, 0.0f), std::max(below, 0.0f));
}

// A circle is as far from everything as its middle, less its radius.
bool TouchControls::Shape::touches(const Shape& other, float apart) const {
    const auto gap = [](float a, float a_length, bool a_round, float b, float b_length, bool b_round) {
        const float a_cut = a_round ? a_length / 2 : 0, b_cut = b_round ? b_length / 2 : 0;
        return std::max({a + a_cut - (b + b_length - b_cut), b + b_cut - (a + a_length - a_cut), 0.0f});
    };
    const float across = gap(x, width, round, other.x, other.width, other.round);
    const float down = gap(y, height, round, other.y, other.height, other.round);
    return std::hypot(across, down) <= (round ? width / 2 : 0) + (other.round ? other.width / 2 : 0) + apart;
}

// What the window says about all of them, and how large they are to be, compared to those of the website in the same window.
struct TouchControls::Plan {
    Plan(const TouchScreen& screen, const Words& words, bool swapped);
    struct Size {
        float width = 0, height = 0;
        float letters = 0, after = 0;  // of a word
    };
    Size measure(int control, float size) const { return measure(control, size, has_word(control) ? words[static_cast<size_t>(control - kSelect)].width : 0); }
    Size measure(int control, float size, float word) const;
    float english_width(int control) const { return measure(control, 1, has_word(control) ? kEnglish[control - kSelect] : 0).width; }
    bool has(int control) const { return shoulders || group(control) != kShoulders; }
    void put(Places& places, int control, float x, float y, const Size& size) const;
    Places arrange() const;
    unsigned find_faults(const Places& places, const Places* usual) const;

    float whole = 1;                                    // in a small window everything gets smaller
    enum Group { kThumb, kRounds, kShoulders, kGroups };  // the D-pad, A to Y, L and R: what the player can change
    float sizes[kGroups] = {1, 1, 1};
    static Group group(int control) { return control == kPad ? kThumb : control <= kY ? kRounds : control <= kR ? kShoulders : kGroups; }

    bool shoulders = true;        // L and R are there, in the upper corners
    bool corners = false;         // PAUSE and BAG have those, and L and R lie below them

    const TouchScreen& screen;
    const Words& words;
    const bool swapped;           // the D-pad is on the right
    float unit = 1;               // pixels
    float across = 0, down = 0;   // hundredths of the window: the website's vw and dvh
    bool upright = false, compact = false;
    Part game;
    float key = 0;                // the size of a round button, on which most others depend
    float left = 0, top = 0, right = 0, bottom = 0;  // the room for all of them
    float lowest = 0;             // PAUSE and BAG get down to here on an upright phone, if the others need their place
};

TouchControls::Plan::Plan(const TouchScreen& the_screen, const Words& the_words, bool is_swapped) : screen(the_screen), words(the_words), swapped(is_swapped) {
    unit = std::max(0.1f, screen.density);
    const auto units = [&](int pixels) { return static_cast<float>(pixels) / unit; };
    const auto pixels = [&](float length) { return static_cast<int>(std::lround(length * unit)); };
    const float width = units(screen.width), height = units(screen.height);
    across = width / 100, down = height / 100;
    upright = width <= height;
    compact = width <= 360 || width <= 1.25f * height;
    if (upright) {
        // The game's own picture has 4:3, so nothing beside it stays empty here. Above it hearts and counters have a row, where that takes nothing from
        // the buttons.
        const float deck = std::min(52 * down, 430.0f), picture = std::min(75 * across, height - deck);
        const float apart = 2.4f * down, used = std::min(365.0f, deck - 5 * down - units(screen.bottom));
        const float row = units(screen.top) + status_row(pixels(picture)) / unit;
        const bool has_row = row + picture + apart + used + 2 * down + units(screen.bottom) <= height;
        const float above = std::max({units(screen.top), (height - picture - deck) / 2, has_row ? row : 0});
        game.width = std::min(screen.width, pixels(picture * 4 / 3));
        game.height = std::min(screen.height, pixels(picture));
        game.x = (screen.width - game.width) / 2;
        game.y = pixels(above);
        key = std::min({14.5f * across, 9.5f * down, 76.0f});
        left = std::max(4 * across, units(screen.left));
        right = width - std::max(4 * across, units(screen.right));
        top = above + picture + apart;
        bottom = std::min(top + used, height - units(screen.bottom));
        lowest = std::max(bottom, height - units(screen.bottom) - 2 * down);
    } else {
        game.width = std::min(screen.width, (16 * screen.height + 8) / 9);
        game.height = std::min(screen.height, (9 * game.width + 8) / 16);
        game.x = (screen.width - game.width) / 2;
        game.y = (screen.height - game.height) / 2;
        key = std::clamp(std::min(14.5f * down, 7.5f * across), 42.0f, 76.0f);
        const float edge = std::clamp(2.4f * across, 10.0f, 40.0f);
        left = std::max(edge, units(screen.left));
        right = width - std::max(edge, units(screen.right));
        top = std::max(2.5f * down, units(screen.top));
        bottom = height - std::max(3 * down, units(screen.bottom));
    }
    // A window may be a single pixel for a moment, while somebody pulls it or the system moves it. The game has a picture all the same.
    game.width = std::max(1, game.width);
    game.height = std::max(1, game.height);
    game.y = std::clamp(game.y, 0, std::max(0, screen.height - game.height));
}

// How large one is, in units. `word` is the width of its word, in sizes of its letters.
TouchControls::Plan::Size TouchControls::Plan::measure(int control, float size, float word) const {
    const float high = whole * std::clamp(0.75f * key, 40.0f, 52.0f), round = grow(whole * key, size), pad = grow(2.72f * (whole * key) + 2, size);
    if (control <= kY) return {round, round};
    if (control == kPad) return {pad, pad};
    if (control <= kR) return {grow(1.45f * (whole * key), size), grow(high, size)};
    // Those with a word are as wide as that needs: a border, then multiples of the letters' size for the edges, the picture, the
    // word.
    const float letters = whole * std::clamp(0.21f * key, 10.0f, 14.0f), small = compact ? 10 * whole : letters;
    const float before = compact ? 0.7f : 0.85f, after = compact ? 0.7f : 1.0f;
    if (control == kStatus) return {size * (2 + letters * (0.85f + (compact ? 0 : 2.1f) + word + 1)), size * high, size * letters, size * (1 + letters)};
    return {size * (2 + small * (before + 2.1f + word + after)), size * high, size * small, size * (1 + small * after)};
}

// Its upper left corner goes there.
void TouchControls::Plan::put(Places& places, int control, float x, float y, const Size& size) const {
    places.shapes[control] = {x * unit, y * unit, size.width * unit, size.height * unit, control <= kY || control == kPad};
    if (!has_word(control)) return;
    places.letters[control - kSelect] = size.letters * unit;
    places.after[control - kSelect] = size.after * unit;
}

TouchControls::Places TouchControls::Plan::arrange() const {
    Places places;
    places.plain_status = compact;
    const Size pad = measure(kPad, sizes[kThumb]), round = measure(kA, sizes[kRounds]), shoulder = measure(kL, sizes[kShoulders]);
    const Size select = measure(kSelect, 1), start = measure(kStart, 1), status = measure(kStatus, 1);
    const float rounds = kAround * round.width;
    float pad_top = upright ? (top + bottom - pad.height) / 2 : bottom - pad.height, rounds_top = upright ? (top + bottom - rounds) / 2 : bottom - rounds;
    float low = bottom - select.height;  // the upper edge of PAUSE and BAG
    const bool are_larger = sizes[kThumb] > 1 || sizes[kRounds] > 1;
    if (upright && (are_larger || corners)) {
        // Larger ones would meet in the middle, so one goes lower and the other one higher. And all of it moves down as far as those above want that.
        const float past = are_larger ? way_past(left + pad.width / 2, pad.width, right - rounds, round.width) : 0;
        const float above = corners ? select.height : shoulder.height;
        const float lower = std::max(0.0f, top + above + kApart - std::min(pad_top + past / 2, rounds_top - past / 2));
        pad_top += lower + past / 2;
        rounds_top += lower - past / 2;
        low = std::clamp(std::max(pad_top + pad.height, rounds_top + rounds) + kApart, low, lowest - select.height);
    }
    const float rounds_left = swapped ? left : right - rounds, shoulders_top = corners && shoulders ? top + select.height + kApart : top;
    put(places, kPad, swapped ? right - pad.width : left, pad_top, pad);
    for (int i = kA; i <= kY; i++) put(places, i, rounds_left + kRound[i].right * round.width, rounds_top + kRound[i].down * round.width, round);
    put(places, kL, left, shoulders_top, shoulder);
    put(places, kR, right - shoulder.width, shoulders_top, shoulder);
    const float middle = (left + right) / 2, gap = upright ? std::max(56 * whole, 14 * across) : std::min(14 * across, 33 * down);
    // The gap in the middle lies where it does in English, because the page in the browser has a button there.
    const float before = middle - (english_width(kSelect) + gap + english_width(kStart)) / 2 + english_width(kSelect);
    put(places, kSelect, corners ? left : before - select.width, corners ? top : low, select);
    put(places, kStart, corners ? right - start.width : before + gap, corners ? top : low, start);
    put(places, kStatus, middle + (upright ? 0 : std::min(6 * across, 10 * down)) - status.width / 2, top, status);
    return places;
}

// The groups that are too large, a bit for each: every button has to lie within the safe part of the window and none on another. Larger ones also stay a little
// apart, except where they never did.
unsigned TouchControls::Plan::find_faults(const Places& places, const Places* usual) const {
    // On an upright phone they push each other, and PAUSE and BAG, so they share what room there is.
    const auto bits = [&](int control) { return upright ? (1u << kGroups) - 1 : (1u << group(control)) & ((1u << kGroups) - 1); };
    const float last = static_cast<float>(screen.width - screen.right), lower = static_cast<float>(screen.height - screen.bottom);
    unsigned faults = 0;
    for (int i = 0; i < kControls; i++) {
        if (!has(i)) continue;
        const Shape& one = places.shapes[i];
        const bool outside = one.x < static_cast<float>(screen.left) - kAlmost || one.x + one.width > last + kAlmost ||
                             one.y < static_cast<float>(screen.top) - kAlmost || one.y + one.height > lower + kAlmost;
        if (outside) faults |= bits(i);
        for (int j = 0; j < i; j++) {
            if (!has(j)) continue;
            const float apart = usual && !usual->shapes[i].touches(usual->shapes[j], kEnough * unit) ? kEnough * unit : 0;
            if (one.touches(places.shapes[j], apart)) faults |= bits(i) | bits(j);
        }
    }
    return faults;
}

void TouchControls::find_places() {
    const TouchLayout& layout = layouts_[screen_.width <= screen_.height];
    is_swapped_ = layout.is_swapped;
    Plan plan = plan_usual(is_swapped_);
    upright_ = plan.upright;
    game_ = plan.game;
    plan.shoulders = has_shoulders_;
    plan.corners = !has_shoulders_;
    std::fill(std::begin(plan.sizes), std::end(plan.sizes), size());
    own_ = plan.arrange();
    while (const unsigned faults = plan.find_faults(own_, &usual_)) {
        bool any = false;
        for (int group = 0; group < Plan::kGroups; group++) {
            if (!(faults >> group & 1) || plan.sizes[group] <= 1) continue;
            plan.sizes[group] = std::max(1.0f, plan.sizes[group] - 0.01f);
            any = true;
        }
        if (!any && !std::exchange(plan.corners, false)) break;
        if (!any) std::fill(std::begin(plan.sizes), std::end(plan.sizes), size());  // In a tiny window PAUSE and BAG stay below, as on a page
        own_ = plan.arrange();
    }
    home_ = own_;
    is_own_ = false;
    for (int i = 0; i < kControls; i++) is_own_ |= layout.places[i].is_own && in_game(i);
    if (is_own_ && !settle(plan, layout, own_)) {
        own_ = home_;
        is_own_ = false;
    }
    if (is_own_) {
        // Pages have the D-pad on the side to which somebody has brought it.
        const Shape pad = around(own_.shapes, 1u << kPad), rounds = around(own_.shapes, kRoundOnes);
        const float middle = static_cast<float>(screen_.width) / 2, pad_x = pad.x + pad.width / 2, rounds_x = rounds.x + rounds.width / 2;
        if (is_swapped_ ? pad_x < middle && rounds_x > middle : pad_x > middle && rounds_x < middle) plan_usual(is_swapped_ = !is_swapped_);
    }
    find_places_on_pages(plan);
    find_places_beside_words();
}

// How they always are, and the plan for that.
TouchControls::Plan TouchControls::plan_usual(bool swapped) {
    Plan plan(screen_, words_, swapped);
    usual_ = plan.arrange();
    while (plan.find_faults(usual_, nullptr) && plan.whole > 0.1f) {
        plan.whole *= 0.95f;
        usual_ = plan.arrange();
    }
    for (int i = 0; i < kControls; i++) limits_[i] = {plan.measure(i, has_word(i) ? 1 : kSmallest).width * plan.unit, plan.measure(i, kLargest).width * plan.unit};
    whole_ = plan.whole;
    return plan;
}

void TouchControls::Places::take(int control, const Places& other) {
    shapes[control] = other.shapes[control];
    if (!has_word(control)) return;
    letters[control - kSelect] = other.letters[control - kSelect];
    after[control - kSelect] = other.after[control - kSelect];
}

// Whoever has opened a page with a tap closes it on the same place, so PAUSE and BAG do not move when it opens. L and R, which the game has no use for, come beside them.
void TouchControls::find_places_on_pages(const Plan& plan) {
    on_pages_ = usual_;
    if (upright_ ? !find_places_below_pages(plan) : !plan.corners || !find_places_around_pages()) return;
    for (const int control : {kL, kR}) {
        if (!in_game(control)) own_.take(control, on_pages_);  // nobody sees them in the game, and there they come
    }
}

// Held across, a page lies between them. They are there as if the player had chosen nothing, with L below PAUSE and R below BAG. False if there is no room for that.
bool TouchControls::find_places_around_pages() {
    Plan plan(screen_, words_, is_swapped_);
    plan.whole = whole_;
    plan.corners = true;
    const Places places = plan.arrange();
    if (plan.find_faults(places, &usual_)) return false;
    on_pages_ = places;
    return true;
}

// Held upright a page ends above them, and they all stay where they are in the game. L and R come between PAUSE and BAG, and what the player has put up to where a page is goes
// home. False if there is no room for that.
bool TouchControls::find_places_below_pages(const Plan& plan) {
    Places places = own_;
    Edges within = safe_part();
    within.top = page_end();
    uint32_t others = in_game(), gone = 0;  // bits by Control: those that have their place, and those that go home
    if (plan.corners) others &= ~(1u << kStatus);
    for (int i = 0; i < kControls; i++) {
        if (others >> i & 1 && places.shapes[i].y < within.top - kAlmost) gone |= 1u << i;
    }
    others &= ~gone;
    // Each of them where it is, or as near to that as there is room
    const auto place = [&](uint32_t group) {
        Shift way;
        if (find_meeting(places, others | group) & group && !make_room(places.shapes, group, others, within, way)) return false;
        for (int i = 0; i < kControls; i++) {
            if (group >> i & 1) places.shapes[i].x += way.x, places.shapes[i].y += way.y;
        }
        others |= group;
        return true;
    };
    for (int i = 0; i < kControls; i++) {
        if (!(gone >> i & 1)) continue;
        places.take(i, home_);
        if (!place(1u << i)) return false;
    }
    // STATUS makes way for L and R and goes down to where PAUSE and BAG would be without their corners. If there is no room for it, it stays, with L and R on both sides of it.
    const bool is_moved = layouts_[true].places[kStatus].is_own && places.shapes[kStatus].y >= within.top - kAlmost;
    const auto add_shoulders = [&](bool status_stays) {
        const Shape &pause = home_.shapes[kSelect], &bag = home_.shapes[kStart], &status = home_.shapes[kStatus];
        const float gap = kApart * plan.unit, from = pause.x + pause.width + gap, to = bag.x - gap, usual = usual_.shapes[kL].width, least = std::min(finger(), usual);
        const float room = status_stays ? std::min(status.x - from, to - status.x - status.width) - gap : (to - from - gap) / 2;
        if (status_stays && room < least) return false;
        const float wide = std::clamp(room, least, usual), between = status_stays ? status.width + 2 * gap : gap, both = 2 * wide + between;
        const float left = status_stays ? status.x - gap - wide : std::max(from, std::min((static_cast<float>(screen_.width) - both) / 2, to - both));
        for (const int control : {kL, kR}) {
            Shape& one = places.shapes[control];
            one = usual_.shapes[control];
            one.width = wide;
            one.x = control == kL ? left : left + wide + between;
        }
        if (!is_moved) places.take(kStatus, home_);
        if (!is_moved && !status_stays) places.shapes[kStatus].y = usual_.shapes[kSelect].y;
        if (status_stays && !place(1u << kStatus)) return false;
        if (!place(1u << kL | 1u << kR) && !(place(1u << kL) && place(1u << kR))) return false;
        return status_stays || place(1u << kStatus);
    };
    if (plan.corners) {
        const Places before = places;
        const uint32_t there = others;
        if (!add_shoulders(false)) {
            places = before;
            others = there;
            if (!add_shoulders(true)) return false;
        }
    } else if (!has_shoulders_ && !place(1u << kL | 1u << kR) && !(place(1u << kL) && place(1u << kR))) {
        return false;  // in a tiny window PAUSE and BAG lie below, and those two have the corners, unless the player has put something there
    }
    on_pages_ = places;
    return true;
}

// During a message each of them has its middle where it is in the game, but is not larger than always. If the player has moved one to where the words stand, all are as on a page.
void TouchControls::find_places_beside_words() {
    beside_words_ = own_;
    for (const int control : {kA, kB, kX, kY, kPad}) {
        Shape& one = beside_words_.shapes[control];
        const float less = std::max(0.0f, one.width - usual_.shapes[control].width);
        one = {one.x + less / 2, one.y + less / 2, one.width - less, one.height - less, one.round};
    }
    if (!is_own_) return;
    const float middle = static_cast<float>(screen_.width) / 2, inwards = kInwards * screen_.density;
    Shape words = {static_cast<float>(game_.x), static_cast<float>(game_.y), static_cast<float>(game_.width), static_cast<float>(game_.height)};
    if (!upright_) {
        float from = 0, to = static_cast<float>(screen_.width);
        for (const int control : {kA, kB, kX, kY, kPad}) {
            const Shape& one = usual_.shapes[control];
            if (one.x + one.width / 2 < middle) from = std::max(from, one.x + one.width + inwards);
            else to = std::min(to, one.x - inwards);
        }
        words.x = from;
        words.width = std::max(1.0f, to - from);
    }
    const TouchLayout& layout = layouts_[upright_];
    for (int i = kL; i <= kStatus; i++) {
        if (layout.places[i].is_own) beside_words_.take(i, usual_);
    }
    bool is_clear = !find_meeting(beside_words_, in_game());
    for (const int control : {kA, kB, kX, kY, kPad}) is_clear &= !beside_words_.shapes[control].touches(words);
    if (!is_clear) beside_words_ = usual_;
}

// The buttons that the player has moved go to their places, in a window that may be another one than then. What is larger than always gets smaller if there is no
// room for it, and what still lies on something goes out of its way. False if there is no room for all of them.
bool TouchControls::settle(Plan& plan, const TouchLayout& layout, Places& places) const {
    const float width = static_cast<float>(screen_.width) / plan.unit, height = static_cast<float>(screen_.height) / plan.unit;
    float own[kControls] = {};  // so large they are, compared to always. 0 for all others
    for (int i = 0; i < kControls; i++) {
        const TouchLayout::Place& place = layout.places[i];
        if (!place.is_own || !in_game(i)) continue;
        const float wanted = (place.wide > 0 ? place.wide / plan.english_width(i) : 1) * (has_word(i) ? 1 : size());
        own[i] = std::clamp(wanted, has_word(i) ? 1 : kSmallest, kLargest);
    }
    for (;;) {
        places = plan.arrange();
        for (int i = 0; i < kControls; i++) {
            if (own[i] <= 0) continue;
            const TouchLayout::Place& place = layout.places[i];
            const Plan::Size size = plan.measure(i, own[i]);
            const float x = place.is_right ? width - place.across : place.across, y = place.is_lower ? height - place.down : place.down;
            plan.put(places, i, x - size.width / 2, y - size.height / 2, size);
            safe_part().take_in(places.shapes[i]);
        }
        const uint32_t meeting = find_meeting(places, in_game());
        if (!meeting) return true;
        bool any = false;
        for (int i = 0; i < kControls; i++) {
            const int group = Plan::group(i);
            float* const size = own[i] > 0 ? &own[i] : group < Plan::kGroups ? &plan.sizes[group] : nullptr;
            if (!(meeting >> i & 1) || !size || *size <= 1) continue;
            *size = std::max(1.0f, *size - 0.01f);
            any = true;
        }
        if (!any) break;
    }
    for (int i = 0; i < kControls; i++) {
        if (own[i] <= 0 || !(find_meeting(places, in_game()) >> i & 1)) continue;
        Shift way;
        if (!make_room(places.shapes, 1u << i, way)) return false;
        places.shapes[i].x += way.x;
        places.shapes[i].y += way.y;
    }
    return !find_meeting(places, in_game());
}

TouchControls::Edges TouchControls::safe_part() const {
    return {static_cast<float>(screen_.left), static_cast<float>(screen_.top), static_cast<float>(screen_.width - screen_.right), static_cast<float>(screen_.height - screen_.bottom)};
}

void TouchControls::Edges::take_in(Shape& shape) const {
    shape.x = std::max(std::min(shape.x, right - shape.width), left);
    shape.y = std::max(std::min(shape.y, bottom - shape.height), top);
}

// So far two of them have to be from each other. Some never were.
float TouchControls::apart(int one, int other, float wanted) const {
    return usual_.shapes[one].touches(usual_.shapes[other], kEnough * screen_.density) ? 0 : wanted * screen_.density;
}

// Those that lie on another one or too near to it, a bit for each.
uint32_t TouchControls::find_meeting(const Places& places, uint32_t of) const {
    uint32_t meeting = 0;
    for (int i = 0; i < kControls; i++) {
        for (int j = 0; j < i; j++) {
            if (!(of >> i & of >> j & 1)) continue;
            if (places.shapes[i].touches(places.shapes[j], apart(i, j, kEnough))) meeting |= 1u << i | 1u << j;
        }
    }
    return meeting;
}

bool TouchControls::make_room(const Shapes& shapes, uint32_t group, Shift& way) const { return make_room(shapes, group, in_game(), safe_part(), way); }

bool TouchControls::make_room(const Shapes& shapes, uint32_t group, uint32_t others, const Edges& within, Shift& way) const {
    const auto [left, top, right, bottom] = within;
    float first_x = -1e9f, last_x = 1e9f, first_y = -1e9f, last_y = 1e9f;
    for (int i = 0; i < kControls; i++) {
        if (!(group >> i & 1)) continue;
        first_x = std::max(first_x, left - shapes[i].x), last_x = std::min(last_x, right - shapes[i].x - shapes[i].width);
        first_y = std::max(first_y, top - shapes[i].y), last_y = std::min(last_y, bottom - shapes[i].y - shapes[i].height);
    }
    if (first_x > last_x + kAlmost || first_y > last_y + kAlmost) return false;
    const auto fits = [&](const Shift& by) {
        if (by.x < first_x - kAlmost || by.x > last_x + kAlmost || by.y < first_y - kAlmost || by.y > last_y + kAlmost) return false;
        for (int i = 0; i < kControls; i++) {
            if (!(group >> i & 1)) continue;
            Shape one = shapes[i];
            one.x += by.x;
            one.y += by.y;
            for (int j = 0; j < kControls; j++) {
                if ((others & ~group) >> j & 1 && one.touches(shapes[j], apart(i, j, kApart))) return false;
            }
        }
        return true;
    };
    way = {std::max(std::min(way.x, last_x), first_x), std::max(std::min(way.y, last_y), first_y)};
    return find_nearest(way, kStep * screen_.density, std::hypot(right - left, bottom - top), fits);
}

bool TouchControls::find_free(Shape& place, const Part& within, float apart, std::initializer_list<Shape> others) const {
    Edges edges = safe_part();
    edges.left = std::max(edges.left, static_cast<float>(within.x)), edges.right = std::min(edges.right, static_cast<float>(within.x + within.width));
    edges.top = std::max(edges.top, static_cast<float>(within.y)), edges.bottom = std::min(edges.bottom, static_cast<float>(within.y + within.height));
    edges.take_in(place);
    const Shapes& all = places().shapes;
    const auto fits = [&](const Shift& by) {
        Shape one = place;
        one.x += by.x;
        one.y += by.y;
        if (one.x < edges.left - kAlmost || one.x + one.width > edges.right + kAlmost || one.y < edges.top - kAlmost || one.y + one.height > edges.bottom + kAlmost) return false;
        for (const Shape& other : others) {
            if (other.width > 0 && other.touches(one, apart)) return false;
        }
        for (int i = 0; i < kControls; i++) {
            if (has(static_cast<Control>(i)) && all[i].touches(one, apart)) return false;
        }
        return true;
    };
    Shift way;
    if (!find_nearest(way, kStep * screen_.density, static_cast<float>(screen_.width + screen_.height), fits)) return false;
    place.x += way.x;
    place.y += way.y;
    return true;
}

TouchControls::Shape TouchControls::with_width(Control control, float width) const {
    Plan plan(screen_, words_, false);
    plan.whole = whole_;
    const Plan::Size size = plan.measure(control, width / usual_.shapes[control].width);
    return {0, 0, size.width * plan.unit, size.height * plan.unit, usual_.shapes[control].round};
}

TouchLayout::Place TouchControls::place_of(const Shape& shape, float wide) const {
    const float unit = std::max(0.1f, screen_.density), width = static_cast<float>(screen_.width) / unit, height = static_cast<float>(screen_.height) / unit;
    const float x = (shape.x + shape.width / 2) / unit, y = (shape.y + shape.height / 2) / unit;
    const bool is_right = x > width / 2, is_lower = y > height / 2;
    return {true, is_right, is_lower, TouchLayout::round(is_right ? width - x : x), TouchLayout::round(is_lower ? height - y : y), wide};
}

float TouchControls::wide_of(Control control, float width) const {
    Plan plan(screen_, words_, false);
    plan.whole = whole_;
    const float chosen = has_word(control) ? 1 : size(), always = plan.measure(control, chosen).width, now = width / plan.unit;
    return std::fabs(now - always) < 0.002f * always ? 0 : TouchLayout::round(now / chosen * plan.english_width(control) / plan.measure(control, 1).width);
}

TouchControls::Shape TouchControls::around(const Shapes& shapes, uint32_t group) {
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    for (int i = 0; i < kControls; i++) {
        if (!(group >> i & 1)) continue;
        left = std::min(left, shapes[i].x), right = std::max(right, shapes[i].x + shapes[i].width);
        top = std::min(top, shapes[i].y), bottom = std::max(bottom, shapes[i].y + shapes[i].height);
    }
    return left > right ? Shape{} : Shape{left, top, right - left, bottom - top};
}

}  // namespace beyond
