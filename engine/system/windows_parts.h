// What the files for Windows' own displays have in common: pointers to its objects that let go by themselves, and functions that are looked for while the
// program runs, because it also starts on a Windows that lacks them.
#pragma once

#if defined(_WIN32)

#include <windows.h>

#include <utility>

struct SDL_Window;

namespace beyond {

template <class Kind>
class Com {
public:
    Com() = default;
    ~Com() { reset(); }
    Com(Com&& other) noexcept : held_(std::exchange(other.held_, nullptr)) {}
    Com& operator=(Com&& other) noexcept {
        std::swap(held_, other.held_);
        return *this;
    }
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;

    void reset() {
        if (Kind* const old = std::exchange(held_, nullptr)) old->Release();
    }
    Kind* get() const { return held_; }
    Kind* operator->() const { return held_; }
    explicit operator bool() const { return held_ != nullptr; }
    // Where a function of Windows puts a new one.
    Kind** put() {
        reset();
        return &held_;
    }
    // The same object with more functions, empty if this Windows does not have them.
    template <class Other>
    Com<Other> as() const {
        Com<Other> other;
        if (held_) held_->QueryInterface(IID_PPV_ARGS(other.put()));
        return other;
    }

private:
    Kind* held_ = nullptr;
};

// One of Windows' libraries, from its own folder and from nowhere else.
HMODULE windows_library(const wchar_t* name);

template <class Function>
Function function_of(HMODULE library, const char* name) {
    return library ? reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(library, name))) : nullptr;
}

HWND handle_of(SDL_Window* window);

}  // namespace beyond

#endif
