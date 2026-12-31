#include "system/first_window.h"

#if defined(_WIN64) && !defined(BEYOND_XBOX)
#include <SDL.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <string>

#include "system/clock.h"
#include "system/window.h"
#include "system/windows_parts.h"

namespace beyond {

namespace {

std::wstring to_wide(const std::string& utf8) {
    if (utf8.empty()) return {};
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (length <= 0) return {};
    std::wstring wide(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), length);
    return wide;
}

std::string replace_token(std::string text, const std::string& token, const std::string& value) {
    for (size_t pos = text.find(token); pos != std::string::npos; pos = text.find(token, pos + value.size())) {
        text.replace(pos, token.size(), value);
    }
    return text;
}

struct Picture {
    FirstLight light;
    FirstBackdrop backdrop;
    HDC mem_dc = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ old_bmp = nullptr;
    uint32_t* dib_bits = nullptr;
    std::wstring headline, progress_line, detail;
    HFONT headline_font = nullptr, progress_font = nullptr, detail_font = nullptr;
    double unit = 1, text_alpha = 0;
    DWORD game_thread = 0;
    bool closed = false, painted = false;
};

void draw_shadowed_line(HDC dc, const std::wstring& text, HFONT font, RECT box, int r, int g, int b, double opacity) {
    if (text.empty() || opacity <= 0.01) return;
    const HGDIOBJ previous = font ? SelectObject(dc, font) : nullptr;
    const auto channel = [&](int value) { return static_cast<int>(std::lround(value * std::clamp(opacity, 0.0, 1.0))); };
    // Soft 1px dark offset for crisp legibility over the stormy vignette.
    RECT shadow = {box.left, box.top + 1, box.right, box.bottom + 1};
    SetTextColor(dc, RGB(4, 6, 12));
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &shadow, DT_CENTER | DT_NOPREFIX | DT_SINGLELINE | DT_END_ELLIPSIS);
    SetTextColor(dc, RGB(channel(r), channel(g), channel(b)));
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &box, DT_CENTER | DT_NOPREFIX | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (previous) SelectObject(dc, previous);
}

void compose_backdrop_frame(Picture& picture, int width, int height) {
    if (!picture.mem_dc || !picture.dib_bits) return;
    const size_t count = static_cast<size_t>(width) * static_cast<size_t>(height);
    if (picture.backdrop.pixels.size() == count) {
        std::memcpy(picture.dib_bits, picture.backdrop.pixels.data(), count * sizeof(uint32_t));
    }
    if (picture.text_alpha <= 0.01) return;
    SetBkMode(picture.mem_dc, TRANSPARENT);
    const int margin = static_cast<int>(std::lround(24 * picture.unit));
    const int right = std::max(width - margin, margin + 1);
    const int head_h = static_cast<int>(std::lround(15 * picture.unit));
    const int sub_h = static_cast<int>(std::lround(12 * picture.unit));
    const int gap = std::max(3, static_cast<int>(std::lround(4 * picture.unit)));
    // Headline above the bar, live progress count right below, quiet reassurance below that.
    const RECT head_box = {margin, std::max(0, picture.backdrop.bar_y - head_h - gap), right, picture.backdrop.bar_y - gap};
    const int below = picture.backdrop.bar_y + picture.backdrop.bar_h + gap;
    const RECT prog_box = {margin, below, right, std::min(height, below + sub_h)};
    const RECT detail_box = {margin, below + sub_h + std::max(1, gap / 4), right, std::min(height, below + 2 * sub_h + gap)};
    // NovaCream (244, 238, 224) and NovaQuiet (206, 198, 206), matching FirstPage and NovaLoading.
    draw_shadowed_line(picture.mem_dc, picture.headline, picture.headline_font, head_box, 244, 238, 224, 0.96 * picture.text_alpha);
    draw_shadowed_line(picture.mem_dc, picture.progress_line, picture.progress_font, prog_box, 244, 238, 224, 0.88 * picture.text_alpha);
    draw_shadowed_line(picture.mem_dc, picture.detail, picture.detail_font, detail_box, 206, 198, 206, 0.78 * picture.text_alpha);
}

LRESULT CALLBACK paint(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_NCCREATE) {
        const auto* const creation = reinterpret_cast<CREATESTRUCTW*>(l);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
    }
    auto* const picture = reinterpret_cast<Picture*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_SETCURSOR && LOWORD(l) == HTCLIENT) {
        SetCursor(nullptr);
        return TRUE;
    }
    if (picture && message == WM_ERASEBKGND && picture->backdrop.ready()) {
        return 1;  // The offscreen DIB covers the whole client area with zero flicker.
    }
    if (picture && message == WM_CLOSE) {
        picture->closed = true;
        return 0;
    }
    if (picture && message == WM_PAINT) {
        PAINTSTRUCT area;
        HDC dc = BeginPaint(window, &area);
        RECT client;
        GetClientRect(window, &client);
        if (picture->backdrop.ready() && picture->mem_dc) {
            picture->painted = BitBlt(dc, 0, 0, client.right, client.bottom, picture->mem_dc, 0, 0, SRCCOPY) != FALSE;
        } else {
            const FirstLight& light = picture->light;
            BITMAPINFO info = {};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = light.width;
            info.bmiHeader.biHeight = -light.height;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            const int rows = SetDIBitsToDevice(dc, (client.right - light.width) / 2, (client.bottom - light.height) / 2, static_cast<DWORD>(light.width),
                                               static_cast<DWORD>(light.height), 0, 0, 0, static_cast<UINT>(light.height), light.pixels.data(), &info, DIB_RGB_COLORS);
            picture->painted = rows > 0;
            if (picture->text_alpha > 0.01 && (!picture->headline.empty() || !picture->detail.empty())) {
                const int top = client.bottom / 2 + static_cast<int>(std::lround(12 * picture->unit));
                const int line_high = static_cast<int>(std::lround(16 * picture->unit));
                RECT band = {0, top, client.right, std::min(static_cast<int>(client.bottom), top + 3 * line_high)};
                FillRect(dc, &band, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
                SetBkMode(dc, TRANSPARENT);
                const int margin = static_cast<int>(std::lround(24 * picture->unit));
                const int right = std::max(static_cast<int>(client.right) - margin, margin + 1);
                draw_shadowed_line(dc, picture->headline, picture->headline_font, {margin, top, right, top + line_high}, 244, 238, 224, 0.92 * picture->text_alpha);
                draw_shadowed_line(dc, picture->detail, picture->detail_font, {margin, top + line_high, right, top + 2 * line_high}, 206, 198, 206, 0.78 * picture->text_alpha);
            }
        }
        EndPaint(window, &area);
        return 0;
    }
    // Stay in front of our own OpenGL window until it has a picture, but let the player switch to another app.
    if (picture && message == WM_ACTIVATEAPP) {
        // Windows sends this even when activation merely passes to the game's thread.
        const bool ours = w || static_cast<DWORD>(l) == picture->game_thread;
        SetWindowPos(window, ours ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    return DefWindowProcW(window, message, w, l);
}

}  // namespace

// Do not make the game wait for a window thread inside Windows, even when it closes.
// It owns its copy of everything it needs until the last window message has gone.
struct FirstWindow::State {
    static int run(void* data);
    bool open();
    std::atomic<bool> ready_{false}, failed_{false}, stops_{false}, closed_{false};
    std::atomic<int> percent_{0}, done_{0}, total_{0};
    DWORD game_thread_ = 0;
    bool full_ = false, hidden_ = false;
    std::string title_;
    FirstScene scene_;
    int width_ = 0, height_ = 0;
};

bool FirstWindow::State::open() {
    // Match Window::open without changing the DPI awareness of the game's thread.
    const HMODULE user = GetModuleHandleW(L"user32.dll");
    const auto set_dpi = function_of<HANDLE(WINAPI*)(HANDLE)>(user, "SetThreadDpiAwarenessContext");
    if (set_dpi) set_dpi(reinterpret_cast<HANDLE>(-4));  // per monitor V2
    MONITORINFO screen = {};
    screen.cbSize = sizeof screen;
    if (!GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &screen)) return false;
    const RECT& place = screen.rcMonitor;
    if (full_) {
        width_ = place.right - place.left;
        height_ = place.bottom - place.top;
    } else if (width_ <= 0 || height_ <= 0) {
        width_ = (screen.rcWork.right - screen.rcWork.left) * 3 / 4;
        height_ = (screen.rcWork.bottom - screen.rcWork.top) * 3 / 4;
    }
    if (width_ <= 0 || height_ <= 0 || width_ > 65536 || height_ > 65536) return false;
    if (hidden_) {
        ready_ = true;
        return true;
    }

    WNDCLASSW type = {};
    type.hInstance = GetModuleHandleW(nullptr);
    type.lpszClassName = L"BeyondFirstLight";
    type.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    type.hIcon = LoadIconW(type.hInstance, MAKEINTRESOURCEW(1));
    type.lpfnWndProc = paint;
    if (!RegisterClassW(&type)) return false;
    const DWORD style = full_ ? WS_POPUP : WS_OVERLAPPEDWINDOW;
    RECT box = {0, 0, width_, height_};
    const auto adjust = function_of<BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT)>(user, "AdjustWindowRectExForDpi");
    const auto dpi = function_of<UINT(WINAPI*)()>(user, "GetDpiForSystem");
    if (!full_ && (!adjust || !dpi || !adjust(&box, style, FALSE, 0, dpi())) && !AdjustWindowRectEx(&box, style, FALSE, 0)) return false;
    const int x = place.left + (place.right - place.left - width_) / 2 + box.left;
    const int y = place.top + (place.bottom - place.top - height_) / 2 + box.top;
    Picture picture;
    picture.game_thread = game_thread_;
    picture.unit = std::min(width_ / 400.0, height_ / 300.0);
    picture.headline = to_wide(scene_.headline);
    const std::wstring base_detail = to_wide(scene_.detail);
    const std::wstring stall_detail = to_wide(scene_.still_working);
    picture.detail = base_detail;
    const auto make_font = [&](double units, int weight) {
        return CreateFontW(-std::max(12, static_cast<int>(std::lround(units * picture.unit))), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    };
    picture.headline_font = make_font(10.5, FW_SEMIBOLD);
    picture.progress_font = make_font(8.8, FW_MEDIUM);
    picture.detail_font = make_font(8.0, FW_NORMAL);

    const bool has_backdrop = picture.backdrop.prepare(width_, height_, scene_.scene, scene_.title, scene_.calm);
    if (has_backdrop) {
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = width_;
        info.bmiHeader.biHeight = -height_;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        picture.mem_dc = CreateCompatibleDC(nullptr);
        void* bits = nullptr;
        picture.dib = picture.mem_dc ? CreateDIBSection(picture.mem_dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
        if (picture.mem_dc && picture.dib && bits) {
            picture.old_bmp = SelectObject(picture.mem_dc, picture.dib);
            picture.dib_bits = static_cast<uint32_t*>(bits);
            picture.backdrop.draw(0, 0, 0);
            compose_backdrop_frame(picture, width_, height_);
        } else {
            if (picture.dib) DeleteObject(picture.dib);
            if (picture.mem_dc) DeleteDC(picture.mem_dc);
            picture.dib = nullptr;
            picture.mem_dc = nullptr;
            picture.backdrop = {};
        }
    }
    if (!picture.backdrop.ready()) picture.light.draw(width_, height_, 0, 0);

    const std::wstring name = to_wide(title_);
    HWND window = CreateWindowExW(0, type.lpszClassName, name.c_str(), style, x, y, box.right - box.left, box.bottom - box.top,
                                  nullptr, nullptr, type.hInstance, &picture);
    const auto cleanup = [&] {
        if (picture.mem_dc && picture.old_bmp) SelectObject(picture.mem_dc, picture.old_bmp);
        if (picture.dib) DeleteObject(picture.dib);
        if (picture.mem_dc) DeleteDC(picture.mem_dc);
        if (picture.headline_font) DeleteObject(picture.headline_font);
        if (picture.progress_font) DeleteObject(picture.progress_font);
        if (picture.detail_font) DeleteObject(picture.detail_font);
    };
    if (!window) {
        cleanup();
        return false;
    }
    if (!stops_) {
        ShowWindow(window, SW_SHOW);
        UpdateWindow(window);
    }
    ready_ = picture.painted;
    const double began = Clock::now();
    double part = 0, last = began, last_change = began;
    int last_done = -1, last_percent = -1;
    while (!stops_ && !picture.closed && picture.painted) {
        MSG message;
        while (!stops_ && !picture.closed && PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        const double now = Clock::now();
        if (now - last >= 1.0 / 60) {
            const double dt = now - last;
            const int pct = std::clamp(percent_.load(), 0, 100);
            const int done = done_.load();
            const int total = total_.load();
            if (done != last_done || pct != last_percent) {
                last_done = done;
                last_percent = pct;
                last_change = now;
            }
            const double target = pct * 0.01;
            const double stall_seconds = now - last_change;
            // Ease smoothly toward real progress; if a single heavy shader pauses progress >2.5s, creep gently within +2.5% so the bar feels alive without lying.
            const double ceiling = pct < 95 && stall_seconds > 2.5 ? std::min(0.98, target + 0.025) : target;
            if (part < target) {
                part += (target - part) * (1 - std::pow(0.90, dt * 60));
            } else if (part < ceiling) {
                part = std::min(ceiling, part + 0.002 * dt);
            }
            const double elapsed = now - began;
            const double fade_in = picture.backdrop.ready() ? std::clamp((elapsed - 0.25) / 0.65, 0.0, 1.0) : std::clamp(elapsed - 1.0, 0.0, 1.0);
            const double alpha = fade_in * fade_in * (3 - 2 * fade_in);
            const bool text_changed = std::abs(alpha - picture.text_alpha) > 0.002;
            picture.text_alpha = alpha;

            if (total > 0 && !scene_.count_format.empty()) {
                std::string formatted = replace_token(scene_.count_format, "{percent}", std::to_string(pct));
                formatted = replace_token(std::move(formatted), "{done}", std::to_string(std::min(done, total)));
                formatted = replace_token(std::move(formatted), "{all}", std::to_string(total));
                picture.progress_line = to_wide(formatted);
            } else if (pct > 0) {
                picture.progress_line = to_wide(std::to_string(pct) + "%");
            } else {
                picture.progress_line.clear();
            }
            picture.detail = (!stall_detail.empty() && stall_seconds >= 12.0 && pct < 100) ? stall_detail : base_detail;

            if (picture.backdrop.ready()) {
                picture.backdrop.draw(elapsed, part, alpha);
                compose_backdrop_frame(picture, width_, height_);
                InvalidateRect(window, nullptr, FALSE);
            } else {
                picture.light.draw(width_, height_, elapsed, part);
                const RECT change = {(width_ - picture.light.width) / 2, (height_ - picture.light.height) / 2,
                                     (width_ + picture.light.width) / 2, (height_ + picture.light.height) / 2};
                InvalidateRect(window, &change, FALSE);
                if (text_changed && (!picture.headline.empty() || !picture.detail.empty())) {
                    const int top = height_ / 2 + static_cast<int>(std::lround(12 * picture.unit));
                    const int line_high = static_cast<int>(std::lround(16 * picture.unit));
                    const RECT band = {0, top, width_, std::min(height_, top + 3 * line_high)};
                    InvalidateRect(window, &band, FALSE);
                }
            }
            UpdateWindow(window);
            last = now;
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 8, QS_ALLINPUT);
    }
    closed_ = picture.closed;
    cleanup();
    DestroyWindow(window);
    UnregisterClassW(type.lpszClassName, type.hInstance);
    return picture.painted;
}

int FirstWindow::State::run(void* data) {
    const std::shared_ptr<State> self = *static_cast<std::shared_ptr<State>*>(data);
    delete static_cast<std::shared_ptr<State>*>(data);
    if (!self->open()) self->failed_ = true;
    return 0;
}

bool FirstWindow::start(const WindowSettings& settings, FirstDisplay& display, FirstScene scene) {
    state_ = std::make_shared<State>();
    state_->game_thread_ = GetCurrentThreadId();
    state_->title_ = settings.title;
    state_->scene_ = std::move(scene);
    state_->full_ = settings.full_screen;
    state_->hidden_ = settings.hidden;
    state_->width_ = settings.width;
    state_->height_ = settings.height;
    auto* const shared = new std::shared_ptr<State>(state_);
    SDL_Thread* const thread = SDL_CreateThread(State::run, "opening light", shared);
    if (!thread) {
        delete shared;
        return false;
    }
    SDL_DetachThread(thread);
    const double until = Clock::now() + 2;
    while (!state_->ready_ && !state_->failed_ && Clock::now() < until) Clock::sleep(0.005);
    if (!state_->ready_) {
        stop();
        return false;
    }
    display.width = state_->width_;
    display.height = state_->height_;
    return true;
}

void FirstWindow::show(int percent, int done, int total) {
    state_->percent_ = percent;
    state_->done_ = done;
    state_->total_ = total;
}

bool FirstWindow::closed() const { return state_ && state_->closed_; }
bool FirstWindow::failed() const { return state_ && state_->failed_; }

void FirstWindow::stop() {
    if (state_) state_->stops_ = true;
}

}  // namespace beyond
#else
#include "system/window.h"

namespace beyond {

bool FirstWindow::start(const WindowSettings& settings, FirstDisplay& display, FirstScene) {
    display.width = settings.width > 0 ? settings.width : 960;
    display.height = settings.height > 0 ? settings.height : 540;
    return true;
}

void FirstWindow::show(int, int, int) {}
bool FirstWindow::closed() const { return false; }
bool FirstWindow::failed() const { return false; }
void FirstWindow::stop() {}

}  // namespace beyond
#endif
