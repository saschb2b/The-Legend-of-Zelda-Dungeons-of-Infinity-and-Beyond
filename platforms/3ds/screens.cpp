#include "system/flat_surface.h"

#include <3ds.h>
#include <SDL.h>

#include "accelerator.h"
#include "panel.h"
#include "welcome.h"
#include "welcome_bin.h"

namespace beyond {

namespace {

aptHookCookie hook;
ctr::Panel panel;
ctr::PanelPicture picture;
bool visible = false, redraw = true, legend = false;

// SDL calls aptMainLoop in its event pump. Forward the transitions there, on the game thread.
// The window's event watch settles saves and the audio watch parks the mixer before sleep.
void transition(APT_HookType type, void*) {
    SDL_Event event{};
    switch (type) {
        case APTHOOK_ONSUSPEND:
        case APTHOOK_ONSLEEP: event.type = SDL_APP_WILLENTERBACKGROUND; break;
        case APTHOOK_ONRESTORE:
        case APTHOOK_ONWAKEUP:
            event.type = SDL_APP_DIDENTERFOREGROUND;
            redraw = true;
            break;
        default: return;  // SDL itself sends quit on exit
    }
    SDL_PushEvent(&event);
}

template <gfxScreen_t lcd>
void present(const uint32_t* pixels, int width, int pitch) {
    auto* out = reinterpret_cast<uint32_t*>(gfxGetFramebuffer(lcd, GFX_LEFT, nullptr, nullptr));
    ctr::rotate<lcd == GFX_TOP>(out, pixels, width, pitch);
    GSPGPU_FlushDataCache(out, static_cast<u32>(width * ctr::kHeight * 4));
    gfxScreenSwapBuffers(lcd, false);
}

}  // namespace

SDL_Surface* flat_surface(int& width, int& height) {
    // SDL's video driver already owns gfxInit and gfxExit.
    width = ctr::kTop;
    height = ctr::kHeight;
    SDL_Surface* screen = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGBA32);
    if (screen) {
        gfxSet3D(false);
        ctr::open_room(screen);
        aptHook(&hook, transition, nullptr);
        ctr::clear_panel(panel);
        picture.reset();
        visible = legend = false;
        redraw = true;
    }
    return screen;
}

const uint8_t* ctr::welcome_data() {
    static_assert(welcome_bin_size == kWelcomeBytes);
    return welcome_bin;
}

void ctr::show_legend() {
    if (legend) return;
    welcome(panel, welcome_data(), Page::Legend, 0);
    picture.reset();
    legend = visible = redraw = true;
}

void ctr::show_panel(const Explored& map, Status status) {
    legend = false;
    if (!picture.update(panel, map, status)) return;
    visible = redraw = true;
}

void ctr::hide_panel() {
    if (visible) {
        ctr::clear_panel(panel);
        picture.reset();
        visible = legend = false;
        redraw = true;
    }
}

void present_flat_surface(SDL_Surface* screen) {
    const bool native = ctr::present_room();
    // During App::start the launcher owns the lower LCD. Never exchange buffers with it.
    // Through the initial black frames keep the forest on top and move the diamond below.
    if (!native && ctr::cover != ctr::Cover::None) {
        if (ctr::cover == ctr::Cover::Waiting) {
            static int previous = -1;
            const int tick = static_cast<int>((osGetTime() / 250) % 8);
            if (tick != previous || redraw) {
                ctr::welcome(panel, ctr::welcome_data(), ctr::Page::Opening, tick);
                present<GFX_BOTTOM>(panel.data(), ctr::kBottom, ctr::kBottom);
                visible = true;
                previous = tick;
                redraw = false;
            }
        }
        gspWaitForVBlank();
        return;
    }
    if (!native) present<GFX_TOP>(static_cast<const uint32_t*>(screen->pixels), screen->w, screen->pitch / 4);
    if (redraw) {
        present<GFX_BOTTOM>(panel.data(), ctr::kBottom, ctr::kBottom);
        redraw = false;
    }
    if (!native) gspWaitForVBlank();
}

void close_flat_surface(SDL_Surface* screen) {
    ctr::close_room();
    aptUnhook(&hook);
    SDL_FreeSurface(screen);
}

}  // namespace beyond
