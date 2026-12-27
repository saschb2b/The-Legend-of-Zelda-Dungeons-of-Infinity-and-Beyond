// Where the buttons on a touch screen lie: the places and sizes of the website's CSS, and what becomes of them when the player wants them larger or
// smaller. All lengths are units here, up to the moment when somebody puts a button into the window.
#include <algorithm>
#include <cmath>

#include "system/touch_controls.h"

namespace beyond {

namespace {

constexpr float kFinger = 44;    // 7 mm, see TouchControls::finger
constexpr float kApart = 6;      // so far from each other larger ones are put
constexpr float kEnough = 5.5f;  // and so far they have to be at least. A little less, or what is lost in the numbers would decide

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
    explicit Plan(const TouchScreen& screen);
    Places arrange() const;
    unsigned find_faults(const Places& places, const Places* usual) const;

    float whole = 1;                                    // in a small window everything gets smaller
    enum Group { kThumb, kRounds, kShoulders, kGroups };  // the D-pad, A to Y, L and R: what the player can change
    float sizes[kGroups] = {1, 1, 1};

    const TouchScreen& screen;
    float unit = 1;               // pixels
    float across = 0, down = 0;   // hundredths of the window: the website's vw and dvh
    bool upright = false, compact = false;
    Part game;
    float key = 0;                // the size of a round button, on which most others depend
    float left = 0, top = 0, right = 0, bottom = 0;  // the room for all of them
    float lowest = 0;             // PAUSE and BAG get down to here on an upright phone, if the others need their place
};

TouchControls::Plan::Plan(const TouchScreen& the_screen) : screen(the_screen) {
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

TouchControls::Places TouchControls::Plan::arrange() const {
    Places places;
    const auto put = [&](Control control, float x, float y, float wide, float high) {
        places.shapes[control] = {x * unit, y * unit, wide * unit, high * unit, control <= kY || control == kPad};
    };
    const float high = whole * std::clamp(0.75f * key, 40.0f, 52.0f), letters = whole * std::clamp(0.21f * key, 10.0f, 14.0f);
    const float round = grow(whole * key, sizes[kRounds]), rounds = kAround * round;
    const float pad = grow(2.72f * (whole * key) + 2, sizes[kThumb]);
    const float shoulder = grow(1.45f * (whole * key), sizes[kShoulders]), shoulder_high = grow(high, sizes[kShoulders]);

    const float rounds_left = right - rounds;
    float pad_top = upright ? (top + bottom - pad) / 2 : bottom - pad, rounds_top = upright ? (top + bottom - rounds) / 2 : bottom - rounds;
    float words = bottom - high;  // the upper edge of PAUSE and BAG
    if (upright && (sizes[kThumb] > 1 || sizes[kRounds] > 1)) {
        // They would meet in the middle, so one goes lower and the other one higher, and all of it moves down as far as L and R want that.
        const float past = way_past(left + pad / 2, pad, rounds_left, round);
        const float lower = std::max(0.0f, top + shoulder_high + kApart - std::min(pad_top + past / 2, rounds_top - past / 2));
        pad_top += lower + past / 2;
        rounds_top += lower - past / 2;
        words = std::clamp(std::max(pad_top + pad, rounds_top + rounds) + kApart, words, lowest - high);
    }
    put(kPad, left, pad_top, pad, pad);
    for (int i = kA; i <= kY; i++) put(static_cast<Control>(i), rounds_left + kRound[i].right * round, rounds_top + kRound[i].down * round, round, round);
    put(kL, left, top, shoulder, shoulder_high);
    put(kR, right - shoulder, top, shoulder, shoulder_high);

    // Those with a word are as wide as that needs: a border, then multiples of the letters' size for the edges, the picture, the
    // word.
    const float small = compact ? 10 * whole : letters, before = compact ? 0.7f : 0.85f, after = compact ? 0.7f : 1.0f;
    const float select = 2 + small * (before + 2.1f + 3.435f + after), start = 2 + small * (before + 2.1f + 2.247f + after);
    const float status = 2 + letters * (0.85f + (compact ? 0 : 2.1f) + 3.926f + 1);
    const float middle = (left + right) / 2, gap = upright ? std::max(56 * whole, 14 * across) : std::min(14 * across, 33 * down);
    const float first = middle - (select + gap + start) / 2;
    put(kSelect, first, words, select, high);
    put(kStart, first + select + gap, words, start, high);
    put(kStatus, middle + (upright ? 0 : std::min(6 * across, 10 * down)) - status / 2, top, status, high);
    places.letters[0] = places.letters[1] = small * unit;
    places.letters[2] = letters * unit;
    places.after[0] = places.after[1] = (1 + small * after) * unit;
    places.after[2] = (1 + letters) * unit;
    places.plain_status = compact;
    return places;
}

// The groups that are too large, a bit for each: every button has to lie within the safe part of the window and none on another. Larger ones also stay a little
// apart, except where they never did.
unsigned TouchControls::Plan::find_faults(const Places& places, const Places* usual) const {
    // On an upright phone they push each other, and PAUSE and BAG, so they share what room there is.
    const auto group = [&](int control) {
        if (upright) return (1u << kGroups) - 1;
        return control == kPad ? 1u << kThumb : control <= kY ? 1u << kRounds : control <= kR ? 1u << kShoulders : 0u;
    };
    constexpr float kAlmost = 0.01f;  // of a pixel, for what is lost in the numbers
    const float last = static_cast<float>(screen.width - screen.right), lower = static_cast<float>(screen.height - screen.bottom);
    unsigned faults = 0;
    for (int i = 0; i < kControls; i++) {
        const Shape& one = places.shapes[i];
        const bool outside = one.x < static_cast<float>(screen.left) - kAlmost || one.x + one.width > last + kAlmost ||
                             one.y < static_cast<float>(screen.top) - kAlmost || one.y + one.height > lower + kAlmost;
        if (outside) faults |= group(i);
        for (int j = 0; j < i; j++) {
            const float apart = usual && !usual->shapes[i].touches(usual->shapes[j], kEnough * unit) ? kEnough * unit : 0;
            if (one.touches(places.shapes[j], apart)) faults |= group(i) | group(j);
        }
    }
    return faults;
}

void TouchControls::find_places() {
    Plan plan(screen_);
    upright_ = plan.upright;
    game_ = plan.game;
    usual_ = plan.arrange();
    while (plan.find_faults(usual_, nullptr) && plan.whole > 0.1f) {
        plan.whole *= 0.95f;
        usual_ = plan.arrange();
    }
    for (float& each : plan.sizes) each = size();
    own_ = plan.arrange();
    while (const unsigned faults = plan.find_faults(own_, &usual_)) {
        bool any = false;
        for (int group = 0; group < Plan::kGroups; group++) {
            if (!(faults >> group & 1) || plan.sizes[group] <= 1) continue;
            plan.sizes[group] = std::max(1.0f, plan.sizes[group] - 0.01f);
            any = true;
        }
        if (!any) break;
        own_ = plan.arrange();
    }
    beside_words_ = own_;
    for (const int control : {kA, kB, kX, kY, kPad}) {
        Shape& one = beside_words_.shapes[control];
        const float less = std::max(0.0f, one.width - usual_.shapes[control].width);
        one = {one.x + less / 2, one.y + less / 2, one.width - less, one.height - less, one.round};
    }
}

}  // namespace beyond
