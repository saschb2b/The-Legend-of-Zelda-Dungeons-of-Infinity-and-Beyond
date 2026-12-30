#include "system/first_window.h"

#if defined(_WIN64)
#include <SDL.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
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

struct Picture {
    FirstLight light;
    std::wstring headline, detail;
    HFONT headline_font = nullptr, detail_font = nullptr;
    double unit = 1, text_alpha = 0;
    DWORD game_thread = 0;
    bool closed = false, painted = false;
};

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
    if (picture && message == WM_CLOSE) {
        picture->closed = true;
        return 0;
    }
    if (picture && message == WM_PAINT) {
        PAINTSTRUCT area;
        HDC dc = BeginPaint(window, &area);
        RECT client;
        GetClientRect(window, &client);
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
            const auto draw_line = [&](const std::wstring& text, HFONT font, int y, int r, int g, int b, double opacity) {
                if (text.empty()) return;
                const HGDIOBJ previous = font ? SelectObject(dc, font) : nullptr;
                const auto channel = [&](int value) { return static_cast<int>(std::lround(value * std::clamp(opacity, 0.0, 1.0))); };
                SetTextColor(dc, RGB(channel(r), channel(g), channel(b)));
                RECT box = {static_cast<int>(std::lround(24 * picture->unit)), y,
                            std::max(static_cast<int>(client.right - std::lround(24 * picture->unit)), 1), y + line_high};
                DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &box, DT_CENTER | DT_NOPREFIX | DT_SINGLELINE | DT_END_ELLIPSIS);
                if (previous) SelectObject(dc, previous);
            };
            // NovaCream (244, 238, 224) and NovaQuiet (206, 198, 206), matching FirstPage and NovaLoading.
            draw_line(picture->headline, picture->headline_font, top, 244, 238, 224, 0.9 * picture->text_alpha);
            draw_line(picture->detail, picture->detail_font, top + line_high, 206, 198, 206, 0.78 * picture->text_alpha);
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
    std::atomic<int> percent_{0};
    DWORD game_thread_ = 0;
    bool full_ = false, hidden_ = false;
    std::string title_, headline_, detail_;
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
    picture.headline = to_wide(headline_);
    picture.detail = to_wide(detail_);
    const auto make_font = [&](double units, int weight) {
        return CreateFontW(-std::max(12, static_cast<int>(std::lround(units * picture.unit))), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    };
    if (!picture.headline.empty()) picture.headline_font = make_font(9.5, FW_SEMIBOLD);
    if (!picture.detail.empty()) picture.detail_font = make_font(8.0, FW_NORMAL);
    picture.light.draw(width_, height_, 0, 0);
    const std::wstring name = to_wide(title_);
    HWND window = CreateWindowExW(0, type.lpszClassName, name.c_str(), style, x, y, box.right - box.left, box.bottom - box.top,
                                  nullptr, nullptr, type.hInstance, &picture);
    if (!window) {
        if (picture.headline_font) DeleteObject(picture.headline_font);
        if (picture.detail_font) DeleteObject(picture.detail_font);
        return false;
    }
    if (!stops_) {
        ShowWindow(window, SW_SHOW);
        UpdateWindow(window);
    }
    ready_ = picture.painted;
    const double began = Clock::now();
    double part = 0, last = began;
    while (!stops_ && !picture.closed && picture.painted) {
        MSG message;
        while (!stops_ && !picture.closed && PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        const double now = Clock::now();
        if (now - last >= 1.0 / 60) {
            part += (percent_ * 0.01 - part) * (1 - std::pow(0.92, (now - last) * 60));
            const double fade = std::clamp(now - began - 1.0, 0.0, 1.0);
            const double alpha = fade * fade * (3 - 2 * fade);
            const bool text_changed = std::abs(alpha - picture.text_alpha) > 0.002;
            picture.text_alpha = alpha;
            picture.light.draw(width_, height_, now - began, part);
            const RECT change = {(width_ - picture.light.width) / 2, (height_ - picture.light.height) / 2,
                                 (width_ + picture.light.width) / 2, (height_ + picture.light.height) / 2};
            InvalidateRect(window, &change, FALSE);
            if (text_changed && (!picture.headline.empty() || !picture.detail.empty())) {
                const int top = height_ / 2 + static_cast<int>(std::lround(12 * picture.unit));
                const int line_high = static_cast<int>(std::lround(16 * picture.unit));
                const RECT band = {0, top, width_, std::min(height_, top + 3 * line_high)};
                InvalidateRect(window, &band, FALSE);
            }
            UpdateWindow(window);
            last = now;
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 8, QS_ALLINPUT);
    }
    closed_ = picture.closed;
    if (picture.headline_font) DeleteObject(picture.headline_font);
    if (picture.detail_font) DeleteObject(picture.detail_font);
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

bool FirstWindow::start(const WindowSettings& settings, FirstDisplay& display, std::string headline, std::string detail) {
    state_ = std::make_shared<State>();
    state_->game_thread_ = GetCurrentThreadId();
    state_->title_ = settings.title;
    state_->headline_ = std::move(headline);
    state_->detail_ = std::move(detail);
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

void FirstWindow::show(int percent) { state_->percent_ = percent; }

bool FirstWindow::closed() const { return state_ && state_->closed_; }
bool FirstWindow::failed() const { return state_ && state_->failed_; }

void FirstWindow::stop() {
    if (state_) state_->stops_ = true;
}

}  // namespace beyond
#else
#include "system/window.h"

namespace beyond {

bool FirstWindow::start(const WindowSettings& settings, FirstDisplay& display, std::string, std::string) {
    display.width = settings.width > 0 ? settings.width : 960;
    display.height = settings.height > 0 ? settings.height : 540;
    return true;
}

void FirstWindow::show(int) {}
bool FirstWindow::closed() const { return false; }
bool FirstWindow::failed() const { return false; }
void FirstWindow::stop() {}

}  // namespace beyond
#endif
