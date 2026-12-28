// Tries that a button is on the glass when it has a use: L and R only on pages, while PAUSE and BAG keep the upper corners, and the thing in hand on the button that uses it.
// The rest of how the buttons work try the other ones, system_touch_controls.cpp, system_touch_play.cpp and system_touch_layout.cpp.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system/touch_editor.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Controls = TouchControls;
using Control = Controls::Control;
using Shape = Controls::Shape;
constexpr const char* kNames[] = {"A", "B", "X", "Y", "L", "R", "PAUSE", "BAG", "STATUS", "D-pad"};
constexpr uint32_t kBits[] = {1u << 1, 1u << 0, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 8, 1u << 9, 1u << 11};

const TouchScreen kPhone{2400, 1080, 3, 90, 0, 90, 63}, kUpright{1080, 2400, 3, 0, 90, 0, 63}, kTablet{2048, 1536, 2, 0, 0, 0, 0};

float middle_x(const Shape& one) { return one.x + one.width / 2; }
float middle_y(const Shape& one) { return one.y + one.height / 2; }

std::string name_of(const TouchScreen& screen) {
    std::string name = std::to_string(screen.width) + " x " + std::to_string(screen.height) + " at " + std::to_string(screen.density);
    for (const int edge : {screen.left, screen.top, screen.right, screen.bottom}) name += " " + std::to_string(edge);
    return name;
}

struct Rig {
    Controls touch;
    Controls::Use use = Controls::kPlay;
    double time = 0;
    int thing = -1;  // on X

    explicit Rig(const TouchScreen& screen = kPhone, float size = 1, bool shoulders = false) {
        touch.set_screen(screen);
        touch.show();
        touch.choose({true, size, 0.5f});
        touch.use_shoulders(shoulders);
        draw();
    }
    const std::vector<Controls::Piece>& draw(double seconds = 0) {
        time += seconds;
        touch.set_use(use);
        if (thing >= 0) touch.set_thing(Controls::kX, thing);
        return touch.pieces(time);
    }
    void go(Controls::Use next) {  // and wait until everything is where it belongs
        use = next;
        for (int i = 0; i < 60; i++) draw(0.02);
    }
    const Shape& shape(int control) const { return touch.shape(static_cast<Control>(control)); }
    // The pictures of a button in the last picture: how opaque they are together, and where.
    struct Seen {
        float opacity = 0, x = 0, y = 0;
        size_t pieces = 0;
    };
    Seen see(int control, double seconds = 0) {
        Seen seen;
        for (const Controls::Piece& piece : draw(seconds)) {
            if (piece.place != control && piece.place != control + 10) continue;
            seen.opacity = std::max(seen.opacity, piece.opacity);
            seen.x += piece.x + piece.width / 2;
            seen.y += piece.y + piece.height / 2;
            seen.pieces++;
        }
        if (seen.pieces) seen.x /= static_cast<float>(seen.pieces), seen.y /= static_cast<float>(seen.pieces);
        return seen;
    }
    bool down(int64_t finger, const Shape& there) { return touch.down(finger, middle_x(there), middle_y(there)); }
    uint32_t held() { return touch.take().now; }
};

// --- Places ----------------------------------------------------------------------------------------------------------

// An upright page takes no button away from under a thumb. L and R come between PAUSE and BAG, and STATUS makes way for them or stays in the middle. In a window that is
// smaller than any phone there may be no room for that, and then all lie as `always`, with L and R in the corners.
void check_upright_page(const Controls& touch, const Controls& always, const std::string& name) {
    const TouchScreen& screen = touch.screen();
    const auto on_page = [&](int control) { return touch.shape(static_cast<Control>(control), Controls::kPage); };
    const float right = static_cast<float>(screen.width - screen.right) + 0.02f, bottom = static_cast<float>(screen.height - screen.bottom) + 0.02f, finger = 44 * screen.density;
    const bool is_phone = static_cast<float>(screen.width) >= 320 * screen.density && static_cast<float>(screen.height) >= 480 * screen.density;
    bool stay = true, are_as_always = true;
    for (int i = 0; i < Controls::kControls; i++) {
        const Shape one = on_page(i);
        const std::string what = name + ": " + kNames[i] + " on a page";
        check(one.x >= static_cast<float>(screen.left) - 0.02f && one.x + one.width <= right && one.y + one.height <= bottom, what + " lies in the safe part");
        check(one.y >= static_cast<float>(touch.part().y + touch.part().height), what + " is below the page");
        for (int j = 0; j < i; j++) check(!one.touches(on_page(j)), what + " and " + kNames[j] + " are apart");
        are_as_always &= one.same(always.shape(static_cast<Control>(i), Controls::kPlay));
        if (i == Controls::kL || i == Controls::kR || i == Controls::kStatus) continue;
        const bool stays = one.same(touch.shape(static_cast<Control>(i), Controls::kPlay));
        stay &= stays;
        if (is_phone) check(stays, what + " lies where it is in the game");
    }
    if (!is_phone) return check(stay || are_as_always, name + ": they lie where they are in the game, or as always");
    const Shape l = on_page(Controls::kL), r = on_page(Controls::kR), pause = on_page(Controls::kSelect), bag = on_page(Controls::kStart);
    check(l.y == pause.y && r.y == pause.y && l.x > pause.x + pause.width && r.x > l.x + l.width && bag.x > r.x + r.width, name + ": PAUSE, L, R and BAG are a row");
    check(l.width >= finger && l.width == r.width && l.height == r.height, name + ": L and R are a pair");
    const Shape status = on_page(Controls::kStatus);
    const bool stays = status.same(touch.shape(Controls::kStatus, Controls::kPlay));
    check(stays ? status.x > l.x + l.width && r.x > status.x + status.width : status.y > l.y + l.height, name + ": STATUS stays between them or is below");
}

// Nor does one that is held across. L comes below PAUSE and R below BAG, and all others are as large as always. `before`: with L and R in the corners.
void check_page_across(const Controls& touch, const Controls& before, const std::string& name) {
    const TouchScreen& screen = touch.screen();
    const auto on_page = [&](int control) { return touch.shape(static_cast<Control>(control), Controls::kPage); };
    const float left = static_cast<float>(screen.left) - 0.02f, right = static_cast<float>(screen.width - screen.right) + 0.02f;
    const float top = static_cast<float>(screen.top) - 0.02f, bottom = static_cast<float>(screen.height - screen.bottom) + 0.02f;
    const Shape l = on_page(Controls::kL), r = on_page(Controls::kR), pause = on_page(Controls::kSelect), bag = on_page(Controls::kStart);
    const bool has_room = bottom - top >= 230 * screen.density && static_cast<float>(screen.width) >= 240 * screen.density, is_kept = l.y > pause.y;
    check(is_kept || !has_room, name + ": L lies below PAUSE");
    for (int i = 0; i < Controls::kControls; i++) {
        const Shape one = on_page(i), always = before.shape(static_cast<Control>(i), Controls::kPage);
        const std::string what = name + ": " + kNames[i] + " on a page";
        const bool is_beside = i >= Controls::kL && i <= Controls::kStart;
        check(touch.has(static_cast<Control>(i), Controls::kPage), what + " is there");
        check(is_kept && is_beside ? one.width == always.width && one.height == always.height : one.same(always), what + " is as always");
        if (!is_kept) continue;
        check(one.x >= left && one.y >= top && one.x + one.width <= right && one.y + one.height <= bottom, what + " lies in the safe part");
        for (int j = 0; j < i; j++) check(!one.touches(on_page(j)), what + " and " + kNames[j] + " are apart");
    }
    if (!is_kept) return;
    for (const Control control : {Controls::kSelect, Controls::kStart}) check(on_page(control).same(touch.shape(control, Controls::kPlay)), name + ": " + kNames[control] + " stays where it is");
    check(l.x == pause.x && std::fabs(r.x + r.width - bag.x - bag.width) < 0.02f && r.y == l.y, name + ": L lies below PAUSE, and R below BAG");
}

void check_window(const TouchScreen& screen, float size) {
    const std::string name = name_of(screen) + ", size " + std::to_string(static_cast<int>(std::lround(100 * size)));
    const Rig rig(screen, size), before(screen, size, true), always(screen, 1);
    const float left = static_cast<float>(screen.left) - 0.02f, right = static_cast<float>(screen.width - screen.right) + 0.02f;
    const float top = static_cast<float>(screen.top) - 0.02f, bottom = static_cast<float>(screen.height - screen.bottom) + 0.02f, finger = 44 * screen.density;
    for (const Controls::Use use : {Controls::kPlay, Controls::kMessage, Controls::kShow}) {
        const auto shape = [&](int control) { return rig.touch.shape(static_cast<Control>(control), use); };
        for (int i = 0; i < Controls::kControls; i++) {
            const bool is_there = i != Controls::kL && i != Controls::kR;
            check(rig.touch.has(static_cast<Control>(i), use) == is_there, name + ": " + kNames[i] + (is_there ? " is there" : " is not there"));
            if (!is_there) continue;
            const Shape one = shape(i), usual = always.touch.shape(static_cast<Control>(i), Controls::kPage);
            const std::string what = name + ": " + kNames[i];
            check(one.x >= left && one.y >= top && one.x + one.width <= right && one.y + one.height <= bottom, what + " lies in the safe part");
            check(one.width >= std::min(finger, usual.width) - 0.02f && one.height >= std::min(finger, usual.height) - 0.02f, what + " is large enough for a finger");
            for (int j = 0; j < i; j++) check(j == Controls::kL || j == Controls::kR || !one.touches(shape(j)), what + " and " + kNames[j] + " are apart");
            if (rig.touch.upright()) check(one.y >= static_cast<float>(rig.touch.part().y + rig.touch.part().height), what + " is below the game");
            // What the thumbs rest on stays where it is, whether L and R are needed or not. Only larger ones have more room without.
            if (i > Controls::kY && i != Controls::kPad) continue;
            const Shape with = before.touch.shape(static_cast<Control>(i), use);
            const bool is_low = rig.touch.upright() && one.y > with.y;  // PAUSE and BAG need more room above than L and R in a small window
            if (rig.touch.size() <= 1 && !is_low) check(one.same(with), what + " stays where it is");
            if (rig.touch.size() <= 1) check(one.x == with.x && one.width == with.width && one.y - with.y < 30 * screen.density, what + " only gets a little lower");
            check(one.width >= with.width - 0.02f, what + " gets no smaller");
        }
        if (static_cast<float>(screen.width) < 240 * screen.density) continue;  // too narrow for three words in a row
        const Shape l = before.touch.shape(Controls::kL, Controls::kPage), r = before.touch.shape(Controls::kR, Controls::kPage), pause = shape(Controls::kSelect), bag = shape(Controls::kStart);
        check(std::fabs(pause.x - l.x) < 0.02f && std::fabs(pause.y - l.y) < 0.02f, name + ": PAUSE has L's corner");
        check(std::fabs(bag.x + bag.width - r.x - r.width) < 0.02f && std::fabs(bag.y - r.y) < 0.02f, name + ": BAG has R's corner");
    }
    if (rig.touch.upright()) check_upright_page(rig.touch, Rig(screen, 1, true).touch, name);
    else check_page_across(rig.touch, before.touch, name);
}

void check_windows() {
    constexpr int kSizes[][2] = {{640, 360},   {640, 480},   {720, 480},   {854, 480},   {960, 540},   {1024, 768},  {1280, 720},  {1280, 800}, {1600, 720},
                                 {1920, 1080}, {2048, 1536}, {2160, 1080}, {2388, 1668}, {2400, 1080}, {2532, 1170}, {2796, 1290}, {2732, 2048}};
    for (const auto& [wide, high] : kSizes) {
        for (const float density : {1.0f, 1.5f, 2.0f, 2.625f, 3.0f, 4.0f}) {
            const int notch = static_cast<int>(40 * density), bar = static_cast<int>(21 * density);
            const TouchScreen screens[] = {{wide, high, density, 0, 0, 0, 0}, {wide, high, density, notch, 0, notch, bar}, {high, wide, density, 0, 0, 0, 0}, {high, wide, density, 0, notch, 0, bar}};
            for (const TouchScreen& screen : screens) for (const float size : {0.0f, 0.8f, 1.0f, 1.3f, 1.5f}) check_window(screen, size);
        }
    }
}

// Another language may have longer words for PAUSE, BAG and STATUS.
void check_long_words() {
    const TouchWord longest = {{}, 20};
    for (const TouchScreen& screen : {kPhone, kTablet, kUpright, TouchScreen{1136, 640, 2, 0, 0, 0, 0}, TouchScreen{640, 360, 1, 0, 0, 0, 0}, TouchScreen{360, 640, 1, 0, 0, 0, 0}, TouchScreen{640, 1136, 2, 0, 40, 0, 0}}) {
        const std::string name = name_of(screen) + ", with long words";
        Rig rig(screen), before(screen, 1, true);
        const float usual = rig.shape(Controls::kStart).width;
        for (Rig* one : {&rig, &before}) one->touch.name({longest, longest, longest});
        check(rig.shape(Controls::kStart).width > 1.2f * usual, name + ": BAG is wider");
        if (rig.touch.upright()) check_upright_page(rig.touch, before.touch, name);
        else check_page_across(rig.touch, before.touch, name);
    }
}

// --- Fingers ---------------------------------------------------------------------------------------------------------

// The same place opens a page and closes it, and what L and R need is nowhere under a finger that opens one. Held across, a page has A, B, X and Y as large as always, so those
// are not asked for.
void check_fingers() {
    for (const TouchScreen& screen : {kPhone, kTablet, TouchScreen{1136, 640, 2, 0, 0, 0, 0}, kUpright, TouchScreen{640, 1136, 2, 0, 40, 0, 0}, TouchScreen{1440, 3200, 3.5f, 0, 120, 0, 84}}) {
        for (const float size : {0.0f, 0.8f, 1.5f}) {
            const std::string name = name_of(screen) + ", size " + std::to_string(size);
            Rig rig(screen, size);
            check(rig.touch.is_away(Controls::kL) && rig.touch.is_away(Controls::kR) && !rig.touch.is_away(Controls::kSelect), name + ": L and R are away in the game");
            for (int i = 0; i < Controls::kStatus; i++) {
                if (i == Controls::kL || i == Controls::kR || (i < Controls::kSelect && !rig.touch.upright())) continue;
                const Shape there = rig.shape(i);
                rig.down(1, there);
                check(rig.held() == kBits[i], name + ": " + kNames[i] + " opens something");
                rig.use = Controls::kPage;
                rig.draw(0.02);
                Controls::Held held = rig.touch.take();
                check(held.now == kBits[i] && !held.begun, name + ": " + kNames[i] + " is still held, and nothing else");
                rig.touch.up(1);
                rig.draw(0.3);
                rig.down(1, there);
                held = rig.touch.take();
                check(held.now == kBits[i] && held.begun == kBits[i], name + ": " + kNames[i] + " again closes it");
                rig.use = Controls::kPlay;
                rig.draw(0.02);
                rig.touch.up(1);
                check(!rig.touch.take().begun, name + ": and that is all");
                rig.draw(0.3);
            }
            for (const int control : {Controls::kL, Controls::kR}) {
                rig.go(Controls::kPage);
                rig.down(1, rig.shape(control));
                check(rig.held() == kBits[control], name + ": " + kNames[control] + " turns a leaf");
                rig.go(Controls::kPlay);
                check(!rig.held() && !rig.touch.take().begun, name + ": and is nothing when the game goes on");
                const Shape beside = rig.shape(control == Controls::kL ? Controls::kSelect : Controls::kStart);
                rig.touch.move(1, middle_x(beside), middle_y(beside));
                check(!rig.held() && !rig.touch.take().begun, name + ": not even if it slips");
                rig.touch.up(1);
            }
        }
    }
}

// The player puts something on L, or stands at a machine that asks for it.
void check_shoulders() {
    Rig rig;
    const Shape corner = rig.shape(Controls::kSelect);
    rig.down(1, rig.shape(Controls::kStart));
    check(rig.held() == kBits[Controls::kStart], "BAG is held");
    rig.touch.use_shoulders(true);
    check(rig.held() == kBits[Controls::kStart], "and stays so while it goes to its place on a page");
    rig.draw(0.02);
    check(rig.held() == kBits[Controls::kStart], "in the next picture, too");
    rig.touch.up(1);
    const Rig always(kPhone, 1, true);
    for (int i = 0; i < Controls::kControls; i++) check(rig.shape(i).same(always.shape(i)) && !rig.touch.is_away(static_cast<Control>(i)), std::string(kNames[i]) + " lies as on a page");
    rig.go(Controls::kPlay);
    rig.down(1, rig.shape(Controls::kL));
    check(rig.held() == kBits[Controls::kL] && rig.see(Controls::kL).opacity > 0, "L works in the game");
    rig.touch.use_shoulders(false);
    rig.draw(0.02);
    check(rig.held() == 0 && rig.shape(Controls::kSelect).same(corner), "until it is not needed any more");
    rig.draw(0.3);
    check(!rig.see(Controls::kL).pieces && rig.see(Controls::kSelect).pieces, "then it fades away");
}

// The page in a browser has a button of its own only while this says no.
void check_in_game() {
    Rig rig;
    for (const auto use : {Controls::kPlay, Controls::kMessage, Controls::kShow}) {
        rig.go(use);
        check(rig.touch.is_in_game(), "the glass belongs to the game, use " + std::to_string(use));
        rig.go(Controls::kPage);
        check(!rig.touch.is_in_game(), "but not on a page");
    }
    rig.go(Controls::kPlay);
    rig.touch.hide();
    check(!rig.touch.is_in_game(), "nor with a mouse");
}

// --- Looks -----------------------------------------------------------------------------------------------------------

// Whoever has put PAUSE to the lower edge has it far from there on a page. It does not fly across the picture.
void check_far() {
    for (const TouchScreen& screen : {kPhone, kTablet}) {
        const std::string name = name_of(screen);
        Rig rig(screen);
        TouchLayout layout;
        layout.places[Controls::kSelect] = {true, false, true, 330, 60, 0};
        rig.touch.put(false, layout);
        rig.go(Controls::kPlay);
        const float all = rig.see(Controls::kSelect).opacity;
        for (const Controls::Use next : {Controls::kPage, Controls::kPlay}) {
            const Shape from = rig.shape(Controls::kSelect);
            rig.use = next;
            rig.draw();
            const Shape to = rig.shape(Controls::kSelect);
            check(std::hypot(middle_x(to) - middle_x(from), middle_y(to) - middle_y(from)) > 100, name + ": it goes far");
            bool was_there = false;
            float least = 1;
            for (int i = 0; i < 20; i++) {
                const Rig::Seen seen = rig.see(Controls::kSelect, 0.01);
                if (!seen.pieces) continue;
                const float before = std::hypot(seen.x - middle_x(from), seen.y - middle_y(from)), after = std::hypot(seen.x - middle_x(to), seen.y - middle_y(to));
                least = std::min(least, seen.opacity);
                check(std::min(before, after) < 0.1f * from.width, name + ": it is here or there");
                check(!was_there || after < before, name + ": and never goes back");
                was_there = after < before;
            }
            check(was_there && least < 0.5f * all && std::fabs(rig.see(Controls::kSelect).opacity - all) < 0.01f, name + ": it has faded on the way: " + std::to_string(least) + " " + std::to_string(all));
        }
        // Back half way.
        rig.use = Controls::kPage;
        rig.see(Controls::kSelect, 0.02);
        float last = rig.see(Controls::kSelect, 0.05).opacity;
        rig.use = Controls::kPlay;
        for (int i = 0; i < 20; i++) {
            const float now = rig.see(Controls::kSelect, 0.005).opacity;
            check(std::fabs(now - last) < 0.2f * all, name + ": without a jump: " + std::to_string(last) + " " + std::to_string(now));
            last = now;
        }
    }
    // Everywhere else nothing moves. L and R come where they stay.
    for (const TouchScreen& screen : {kPhone, kTablet, kUpright}) {
        const std::string name = name_of(screen);
        Rig still(screen);
        still.go(Controls::kPlay);
        const Rig::Seen pause = still.see(Controls::kSelect);
        still.use = Controls::kPage;
        Rig::Seen first;
        for (int i = 0; i < 40; i++) {
            const Rig::Seen now = still.see(Controls::kSelect, 0.01), l = still.see(Controls::kL);
            check(now.pieces && std::hypot(now.x - pause.x, now.y - pause.y) < 0.02f, name + ": PAUSE stays where it is");
            if (!l.pieces) continue;
            if (!first.pieces) first = l;
            check(std::hypot(l.x - first.x, l.y - first.y) < 0.02f, name + ": L comes where it stays");
        }
        check(first.pieces > 0, name + ": L has come");
    }
    // L is there as soon as a page opens, and does not wait as it does after a message.
    Rig rig;
    rig.go(Controls::kPlay);
    check(!rig.see(Controls::kL).pieces, "there is no L in the game");
    rig.use = Controls::kPage;
    rig.draw();
    check(rig.see(Controls::kL, 0.1).opacity > 0.2f, "but at once on a page");
    rig.use = Controls::kPlay;
    rig.draw();
    check(!rig.see(Controls::kL, 0.2).pieces, "and it goes with it");
    // BAG has no use on that page, and comes back together with PAUSE. After a message it waits, for another one may follow.
    for (const Controls::Use from : {Controls::kPage, Controls::kMessage}) {
        rig.use = from;
        for (int i = 0; i < 60; i++) {
            rig.touch.set_aside(Controls::kStart);
            rig.draw(0.02);
        }
        rig.use = Controls::kPlay;
        rig.draw();
        check((rig.see(Controls::kStart, 0.12).pieces > 0) == (from == Controls::kPage), "BAG comes back at once from a page alone");
        check(rig.see(Controls::kStart, 1).pieces > 0, "at last it is there");
    }
}

void check_things() {
    Rig rig;
    rig.go(Controls::kPlay);
    check(rig.touch.discs().empty() && rig.see(Controls::kX).pieces == 1, "X has its letter while there is nothing for it");
    const float rest = rig.see(Controls::kX).opacity;
    rig.thing = 7;
    rig.draw();
    const Rig::Seen half = rig.see(Controls::kX, 0.05);
    check(rig.touch.discs().size() == 1 && half.pieces == 1, "the letter goes over into the thing");
    const float both = 1 - (1 - half.opacity) * (1 - rig.touch.discs().front().opacity);
    check(std::fabs(both - rest) < 0.005f, "both together are as opaque as one: " + std::to_string(both));
    check(!rig.see(Controls::kX, 0.2).pieces && rig.touch.discs().size() == 1, "then only the thing is there");
    const Controls::Disc disc = rig.touch.discs().front();
    const Shape x = rig.shape(Controls::kX);
    check(disc.control == Controls::kX && disc.thing == 7 && std::fabs(disc.x - middle_x(x)) < 0.01f && std::fabs(disc.y - middle_y(x)) < 0.01f && std::fabs(disc.radius - x.width / 2) < 0.01f, "where X lies");
    check(std::fabs(disc.opacity - rest) < 0.001f && disc.held == 0 && disc.light == 0, "as opaque as all others");

    rig.down(1, x);
    check(rig.held() == kBits[Controls::kX], "it works as before");
    rig.draw(0.01);
    rig.draw(0.1);
    const Controls::Disc pressed = rig.touch.discs().front();
    check(pressed.held == 1 && pressed.opacity == 1 && pressed.radius < 0.95f * disc.radius, "and one sees that it is pressed");
    rig.touch.up(1);
    rig.go(Controls::kPlay);

    // A new one lights up, once.
    rig.touch.light_up(Controls::kX);
    rig.draw();
    float light = rig.touch.discs().front().light;
    check(light == 0, "the light waits as long as one that has been away");
    int lit = 0;
    for (int i = 0; i < 200; i++) {
        rig.draw(0.02);
        const float now = rig.touch.discs().front().light;
        check(now >= light, "it goes on");
        lit += now > 0 && now < 1;
        light = now;
    }
    check(light == 1 && lit > 60 && lit < 100, "and ends after a while: " + std::to_string(lit));

    // On a page it is X.
    rig.use = Controls::kPage;
    rig.thing = -1;
    rig.draw();
    check(rig.see(Controls::kX, 0.05).pieces == 1 && rig.touch.discs().size() == 1 && rig.touch.discs().front().thing == 7, "on a page the letter comes back");
    check(rig.see(Controls::kX, 0.2).pieces == 1 && rig.touch.discs().empty(), "without the thing");

    // Before the first thing it is away.
    Rig first;
    for (int i = 0; i < 30; i++) {
        first.touch.set_aside(Controls::kX);
        first.draw(0.02);
    }
    check(!first.see(Controls::kX).pieces && first.touch.discs().empty(), "X is not there before the first thing");
    first.go(Controls::kPlay);
    for (int i = 0; i < 30; i++) {
        first.touch.set_aside(Controls::kX);
        first.draw(0.02);
    }
    first.thing = 3;
    first.touch.light_up(Controls::kX);
    int letters = 0;
    for (int i = 0; i < 60; i++) letters += static_cast<int>(first.see(Controls::kX, 0.02).pieces);
    check(!letters && first.touch.discs().size() == 1, "then it comes with that, and nobody sees its letter: " + std::to_string(letters));

    // Only the round ones have room for one.
    first.touch.set_thing(Controls::kPad, 5);
    first.touch.set_thing(Controls::kStatus, 5);
    first.draw(0.02);
    check(first.touch.discs().size() == 1, "nothing lies on the D-pad");
    first.touch.hide();
    first.draw(0.02);
    check(first.touch.discs().empty(), "without buttons there is none");
    first.touch.show();
    first.thing = -1;
    first.draw(0.02);
    first.draw(0.02);
    check(first.touch.discs().empty(), "and what was there is forgotten");
}

// --- The editor ------------------------------------------------------------------------------------------------------

void check_editor() {
    Rig rig;
    TouchEditor editor(rig.touch);
    editor.start();
    const Shape l = rig.touch.shape(Controls::kL, Controls::kPage), pause = rig.shape(Controls::kSelect);
    check(!editor.down(1, middle_x(l), middle_y(l)) && !editor.picked(), "nothing is there where L lies on a page");
    editor.up(1);
    check(editor.down(1, middle_x(pause), middle_y(pause)) && editor.picked() == 1u << Controls::kSelect, "PAUSE is picked above it");
    editor.move(1, middle_x(pause) + 100, middle_y(pause) + 100);
    editor.move(1, middle_x(pause) + 400, middle_y(pause) + 200);
    editor.up(1);
    check(rig.touch.is_own() && rig.shape(Controls::kSelect).x > pause.x + 200, "and carried away");
    check(!editor.down(1, middle_x(pause), middle_y(pause)), "nothing is left there");
    editor.up(1);
    // It may lie where L is only on pages, and come back.
    for (const Shape& to : {l, pause}) {
        const Shape now = rig.shape(Controls::kSelect);
        editor.down(1, middle_x(now), middle_y(now));
        editor.move(1, middle_x(now) - 40, middle_y(now));
        editor.move(1, middle_x(to) - 40, middle_y(to));
        editor.up(1);
        check(rig.shape(Controls::kSelect).touches(to) && rig.shape(Controls::kSelect).y < to.y + 40, "it can go there");
    }
    check(!rig.touch.is_own() && rig.shape(Controls::kSelect).same(pause), "and at home it is as always");

    // Where somebody has put L, that means nothing as long as it is not needed.
    TouchLayout layout;
    layout.places[Controls::kL] = {true, false, false, 300, 100, 0};
    rig.touch.put(false, layout);
    check(!rig.touch.is_own() && rig.shape(Controls::kSelect).same(pause), "nobody sees where L was put");
    rig.touch.use_shoulders(true);
    check(rig.touch.is_own() && std::fabs(middle_x(rig.shape(Controls::kL)) - 900) < 1, "until it is needed");
}

}  // namespace

int main() {
    check_windows();
    check_long_words();
    check_fingers();
    check_shoulders();
    check_in_game();
    check_far();
    check_things();
    check_editor();
    return result();
}
