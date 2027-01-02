#if defined(BEYOND_SDL_FLAT)

#include "app/screen.h"

#include <SDL.h>

#if defined(BEYOND_CTR_GRAPHICS)
#include "../platforms/3ds/accelerator.h"
#endif

namespace beyond {

namespace {

SDL_Renderer* display() { return static_cast<SDL_Renderer*>(Window::find_function("SDL_Renderer")); }

}  // namespace

bool Screen::start(Window& window, std::string& error) {
    window_ = &window;
    if (display()) return true;
    error = "No SDL display";
    return false;
}

void Screen::stop() { *this = {}; }

bool Screen::renew(std::string& error) { return start(*window_, error); }

std::string Screen::text(uint32_t what) const {
    if (what == gl::kVendor) return "SDL";
    SDL_version version;
    SDL_GetVersion(&version);
    return std::to_string(version.major) + "." + std::to_string(version.minor) + "." + std::to_string(version.patch);
}

std::string Screen::chip() const {
    SDL_RendererInfo info{};
    return SDL_GetRendererInfo(display(), &info) == 0 ? info.name : "SDL";
}

void Screen::begin() { SDL_SetRenderTarget(display(), nullptr); }

void Screen::clear() {
    begin();
    SDL_RenderSetClipRect(display(), nullptr);
    SDL_SetRenderDrawColor(display(), 0, 0, 0, 255);
    SDL_RenderClear(display());
}

Pixels Screen::read() {
    begin();
#if defined(BEYOND_CTR_GRAPHICS)
    ctr::resolve(0, nullptr);
#endif
    Pixels pixels{window_->whole_width(), window_->whole_height(), {}};
    pixels.rgba.resize(4 * static_cast<size_t>(pixels.width) * static_cast<size_t>(pixels.height));
    SDL_RenderReadPixels(display(), nullptr, SDL_PIXELFORMAT_RGBA32, pixels.rgba.data(), pixels.width * 4);
    for (size_t i = 3; i < pixels.rgba.size(); i += 4) pixels.rgba[i] = 255;
    return pixels;
}

void Screen::show() { window_->swap(); }
bool Screen::show_again() { return false; }
void Screen::wait() { SDL_RenderFlush(display()); }
void Screen::start_chip() { SDL_RenderFlush(display()); }

}  // namespace beyond
#endif
