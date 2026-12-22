// On-screen controller for touchscreens: an 8-way d-pad bottom left, the four face buttons in
// GameMaker's positions bottom right (gp_face1 at the bottom), L and R in the top corners, and
// Select / Start at the bottom centre (above the rest in portrait). Fingers can slide between buttons.
#include <algorithm>
#include <cmath>

#include "platform/sdl/Host.h"
#include "platform/sdl/Ui.h"
#include "runtime/Runner.h"

#ifdef GMR_MOBILE
#include "render/Renderer.h"
#include "util/Stb.h"
#include "Controls.h"  // the buttons' picture, made from the web player's (platforms/android/controls.py)
#endif

namespace gm::host {

namespace {

struct Control {
    int button;  // GP_*, or -1 for the d-pad
    double x, y, r;
    const char* label;
};

// inset: left, top, right, bottom edges the controls stay clear of (notch, camera, home indicator).
// Only the buttons that do something in the game (`shown`, by GP_*) are laid out.
std::vector<Control> layout(int w, int h, const double inset[4], const bool* shown) {
    // Keep the thumb clusters against the safe edges and the entry path clear.
    double s = std::min(w, h);
    double key = std::min(h * 0.145, w * 0.075);
    if (w < h) key = w * 0.145;
    double rb = key * 0.5, d = key * 0.91, R = key * 1.36;
    double left = std::max(w * 0.024, inset[0]), right = w - std::max(w * 0.024, inset[2]);
    double bottom = h - std::max(s * 0.03, inset[3]);
    double top = std::max(s * 0.025, inset[1]) + key * 0.36;
    double mid = (inset[0] + w - inset[2]) / 2;
    double fx = right - d - rb, fy = bottom - d - rb;
    double sy = bottom - key * 0.36;
    double spacing = key * 0.78 + std::min(w * 0.07, s * 0.165);
    if (w < h) { fy -= key; spacing = key * 0.95; }
    std::vector<Control> all = {
        {-1, left + R, fy, R, ""},
        {GP_FACE1, fx, fy + d, rb, "B"},
        {GP_FACE2, fx + d, fy, rb, "A"},
        {GP_FACE3, fx - d, fy, rb, "X"},
        {GP_FACE4, fx, fy - d, rb, "Y"},
        {GP_SHOULDERL, left + 0.73 * key, top, rb, "L"},
        {GP_SHOULDERR, right - 0.73 * key, top, rb, "R"},
        {GP_SELECT, mid - spacing, sy, key * 0.39, "Select"},
        {GP_START, mid + spacing, sy, key * 0.39, "Start"},
        {GP_STICKR, mid + 0.04 * s, top, key * 0.39, "Status"},
    };
    if (!shown) return all;
    std::vector<Control> cs;
    for (auto& c : all)
        if (c.button >= 0 ? shown[c.button] : shown[GP_PADU] || shown[GP_PADD] || shown[GP_PADL] || shown[GP_PADR])
            cs.push_back(c);
    return cs;
}

// Which control a point is on (generous margins: thumbs are imprecise), or -1.
int hit(const std::vector<Control>& cs, double x, double y) {
    int best = -1;
    double bestD = 1e9;
    for (size_t i = 0; i < cs.size(); i++) {
        double dx = std::abs(x - cs[i].x);
        if (cs[i].button == GP_SELECT || cs[i].button == GP_START || cs[i].button == GP_STICKR)
            dx = std::max(0.0, dx - cs[i].r);
        double dist = std::hypot(dx, y - cs[i].y);
        double reach = cs[i].r * (cs[i].button < 0 ? 1.3 : 1.35);
        if (dist < reach && dist / cs[i].r < bestD) best = static_cast<int>(i), bestD = dist / cs[i].r;
    }
    return best;
}

// The d-pad directions a point presses: 8 sectors of 45 degrees, nothing in the middle.
void dpadDirs(const Control& c, double x, double y, bool out[4]) {
    double dx = x - c.x, dy = y - c.y, dist = std::hypot(dx, dy);
    out[0] = out[1] = out[2] = out[3] = false;
    if (dist < 0.2 * c.r) return;
    out[0] = dx < -0.38 * dist;  // left
    out[1] = dx > 0.38 * dist;   // right
    out[2] = dy < -0.38 * dist;  // up
    out[3] = dy > 0.38 * dist;   // down
}

const int kDpadButtons[4] = {GP_PADL, GP_PADR, GP_PADU, GP_PADD};

}  // namespace

TouchPad::~TouchPad() = default;

bool TouchPad::handleFinger(const SDL_TouchFingerEvent& e, Runner& rt, int w, int h) {
    if (!visible) return false;
    auto cs = layout(w, h, inset, buttons ? buttons->maps[0].onScreen : nullptr);
    double x = e.x * w, y = e.y * h;
    Finger* f = nullptr;
    for (auto& fi : fingers)
        if (fi.used && fi.id == e.fingerId) f = &fi;
    if (e.type == SDL_FINGERDOWN) {
        int c = hit(cs, x, y);
        if (c < 0) return false;
        for (auto& fi : fingers)
            if (!fi.used) {
                f = &fi;
                break;
            }
        if (!f) return true;
        *f = {e.fingerId, c, true, x, y};
    }
    if (!f) return false;  // a touch that started outside the pad stays the game's
    f->x = x, f->y = y;
    if (e.type == SDL_FINGERUP) f->used = false;
    else if (e.type == SDL_FINGERMOTION && cs[static_cast<size_t>(f->control)].button >= 0) {
        int c = hit(cs, x, y);  // slide from one button onto another
        if (c >= 0 && cs[static_cast<size_t>(c)].button >= 0) f->control = c;
    }
    bool want[GP_BUTTON_COUNT] = {};
    for (size_t i = 0; i < 10; i++) {
        if (!fingers[i].used) continue;
        const Control& c = cs[static_cast<size_t>(fingers[i].control)];
        if (c.button >= 0) {
            want[c.button] = true;
        } else {
            bool dirs[4];
            dpadDirs(c, fingers[i].x, fingers[i].y, dirs);
            for (int k = 0; k < 4; k++)
                if (dirs[k]) want[kDpadButtons[k]] = true;
        }
    }
    for (int b = 0; b < GP_BUTTON_COUNT; b++)
        if (want[b] != down[b]) {
            changed[b] = SDL_GetTicks();
            animated[b] = true;
            down[b] = want[b];
            if (buttons) buttons->press(rt, Buttons::kOnScreen, b, want[b]);
        }
    return true;
}

void TouchPad::releaseAll(Runner& rt) {
    for (auto& f : fingers) f.used = false;
    for (int b = 0; b < GP_BUTTON_COUNT; b++)
        if (down[b]) {
            animated[b] = false;
            down[b] = false;
            if (buttons) buttons->press(rt, Buttons::kOnScreen, b, false);
        }
}

#ifdef GMR_MOBILE
void TouchPad::draw(Renderer& r, int w, int h) {
    if (!visible) return;
    if (!controlsTexture || painterOwner != &r) {
        int width, height, channels;
        auto pixels = stb::loadImage(controlsPng, sizeof(controlsPng), &width, &height, &channels, 4);
        if (!pixels) return;
        controlsTexture = r.createTexture(width, height, pixels);
        stb::freeImage(pixels);
        painterOwner = &r;
    }
    const uint32_t now = SDL_GetTicks();
    r.setFiltering(true);
    r.setTexture(controlsTexture);
    // Each tile is 256px. The atlas has ten idle buttons, ten lit buttons,
    // then a 3x3 grid for the direction indicator, with neutral in the middle.
    auto tile = [&](const Control& c, int index, double size, double alpha) {
        if (alpha <= 0) return;
        const float u = (index % 8) / 8.f, v = (index / 8) / 4.f;
        const float u1 = u + 0.125f, v1 = v + 0.25f;
        const float l = c.x - size / 2, t = c.y - size / 2, right = l + size, bottom = t + size;
        const uint32_t color = packColor(0xffffff, alpha);
        Vertex vertices[] = {{l,t,0,color,u,v}, {right,t,0,color,u1,v}, {right,bottom,0,color,u1,v1},
                             {l,t,0,color,u,v}, {right,bottom,0,color,u1,v1}, {l,bottom,0,color,u,v1}};
        r.add(Renderer::TRIANGLES, vertices, 6);
    };
    constexpr int keys[] = {GP_FACE2, GP_FACE1, GP_FACE3, GP_FACE4, GP_SHOULDERL,
                            GP_SHOULDERR, GP_SELECT, GP_START, GP_STICKR};
    for (const auto& c : layout(w, h, inset, buttons ? buttons->maps[0].onScreen : nullptr)) {
        const bool pad = c.button < 0;
        int button = c.button, idle, active;
        double size;
        if (pad) {
            const int dx = int(down[GP_PADR]) - int(down[GP_PADL]);
            const int dy = int(down[GP_PADD]) - int(down[GP_PADU]);
            idle = 24;
            active = idle + dx + 3 * dy;
            button = GP_PADU;
            for (int b : kDpadButtons)
                if (down[b] || (!down[button] && (now - changed[b]) < (now - changed[button]))) button = b;
            size = 2 * c.r * 256 / (2.72 * 72);
        } else {
            idle = int(std::find(std::begin(keys), std::end(keys), button) - std::begin(keys));
            active = idle + 10;
            size = c.r * 256 / ((idle < 6 ? 0.5 : 0.39) * 72 * 1.65);
        }
        // Only the visual eases. Releasing a finger stops movement immediately.
        const bool held = down[button];
        const double t = animated[button] ? std::min(1.0, (now - changed[button]) / (held ? 45.0 : 180.0)) : 1;
        const double tail = (1 - t) * (1 - t);
        const double light = held ? 1 - tail : tail;
        const double compress = held ? light : tail * (1 - 4 * t);
        size *= 1 - (pad ? 0.02 : 0.06) * compress;
        const double opacity = 0.48 + 0.52 * light;
        tile(c, held ? active : idle, size, opacity);
    }
    r.setFiltering(false);
}
#else
void TouchPad::draw(Renderer& r, int w, int h) {
    if (!visible) return;
    if (!painter || painterOwner != &r) painter = std::make_unique<Painter>(r), painterOwner = &r;
    Painter& p = *painter;
    const uint32_t white = rgb(255, 255, 255), dark = rgb(0, 0, 0);
    for (auto& c : layout(w, h, inset, buttons ? buttons->maps[0].onScreen : nullptr)) {
        if (c.button < 0) {  // d-pad: a cross on a disc, the pressed arms lit
            p.circle(c.x, c.y, c.r, dark, 0.25);
            double a = c.r * 0.34, l = c.r * 0.86;
            p.rect(c.x - l, c.y - a / 2, 2 * l, a, white, 0.30);
            p.rect(c.x - a / 2, c.y - l, a, 2 * l, white, 0.30);
            const double ax[4] = {-1, 1, 0, 0}, ay[4] = {0, 0, -1, 1};
            for (int k = 0; k < 4; k++)
                if (down[kDpadButtons[k]])
                    p.rect(c.x + ax[k] * l * 0.55 - a / 2, c.y + ay[k] * l * 0.55 - a / 2, a, a, white, 0.6);
            continue;
        }
        bool on = down[c.button];
        p.circle(c.x, c.y, c.r, on ? white : dark, on ? 0.45 : 0.25);
        p.ring(c.x, c.y, c.r, std::max(1.0, c.r * 0.08), white, 0.45);
        size_t n = std::string(c.label).size();
        double px = std::max(1.0, std::floor(std::min(c.r * 0.1, 1.5 * c.r / (6.0 * n))));
        p.textCentered(c.x, c.y, px, c.label, white, on ? 0.9 : 0.6);
    }
}
#endif

}  // namespace gm::host
