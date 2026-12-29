#include "system/hdr_windows.h"

#if defined(_WIN32)

#include <SDL.h>
#include <d3d10_1.h>
#include <d3d11_4.h>
#include <dxgi1_6.h>
// OpenGL's need windows.h before them
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/wglext.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <utility>

#include "core/log.h"
#include "core/stopwatch.h"
#include "system/windows_parts.h"

namespace beyond {

namespace {

constexpr UINT kPictures = 3;     // One is on the display, one waits for it, and into one goes the next.
constexpr DWORD kPatience = 100;  // milliseconds, for a display that may be asleep
constexpr UINT kChainFlags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
constexpr DXGI_FORMAT kFloats = DXGI_FORMAT_R16G16B16A16_FLOAT;
constexpr DXGI_COLOR_SPACE_TYPE kLight = DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709;

// What of OpenGL is needed here, in the present context. The last one may be missing.
struct Chip {
    PFNWGLDXOPENDEVICENVPROC open_device = nullptr;
    PFNWGLDXCLOSEDEVICENVPROC close_device = nullptr;
    PFNWGLDXREGISTEROBJECTNVPROC take_picture = nullptr;
    PFNWGLDXUNREGISTEROBJECTNVPROC leave_picture = nullptr;
    PFNWGLDXLOCKOBJECTSNVPROC lock = nullptr;
    PFNWGLDXUNLOCKOBJECTSNVPROC unlock = nullptr;
    void(APIENTRY* make_textures)(GLsizei count, GLuint* textures) = nullptr;
    void(APIENTRY* drop_textures)(GLsizei count, const GLuint* textures) = nullptr;
    GLenum(APIENTRY* error)() = nullptr;
    PFNGLGETUNSIGNEDBYTEVEXTPROC bytes = nullptr;

    bool load() {
        const auto find = [](auto& function, const char* name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(SDL_GL_GetProcAddress(name));
            return function != nullptr;
        };
        HDC(WINAPI* place)() = nullptr;
        PFNWGLGETEXTENSIONSSTRINGARBPROC extensions = nullptr;
        const char* const has = find(place, "wglGetCurrentDC") && find(extensions, "wglGetExtensionsStringARB") ? extensions(place()) : nullptr;
        find(bytes, "glGetUnsignedBytevEXT");
        return has && std::strstr(has, "WGL_NV_DX_interop2") && find(open_device, "wglDXOpenDeviceNV") && find(close_device, "wglDXCloseDeviceNV") &&
               find(take_picture, "wglDXRegisterObjectNV") && find(leave_picture, "wglDXUnregisterObjectNV") && find(lock, "wglDXLockObjectsNV") &&
               find(unlock, "wglDXUnlockObjectsNV") && find(make_textures, "glGenTextures") && find(drop_textures, "glDeleteTextures") && find(error, "glGetError");
    }

    // The number that Windows has given it. A laptop can have two chips, and only the one that draws with OpenGL can share something with that.
    bool find_number(LUID& number) const {
        GLubyte found[sizeof number] = {};
        if (!bytes) return false;
        while (error() != GL_NO_ERROR) continue;
        bytes(GL_DEVICE_LUID_EXT, found);
        std::memcpy(&number, found, sizeof number);
        return error() == GL_NO_ERROR && (number.LowPart || number.HighPart);
    }
};

// --- The window inside the game's ------------------------------------------------------------------------------------------

LRESULT CALLBACK answer(HWND window, UINT message, WPARAM first, LPARAM second) {
    if (message == WM_NCHITTEST) return HTTRANSPARENT;  // Whoever clicks there means the window behind it.
    if (message == WM_ERASEBKGND) return 1;             // Until its first picture comes one sees what was there before.
    return DefWindowProcW(window, message, first, second);
}

HWND make_window_in(HWND window, int width, int height) {
    constexpr const wchar_t* kName = L"BeyondHdr";
    static const bool is_known = [] {
        WNDCLASSEXW kind = {};
        kind.cbSize = sizeof kind;
        kind.lpfnWndProc = answer;
        kind.hInstance = GetModuleHandleW(nullptr);
        kind.lpszClassName = kName;
        return RegisterClassExW(&kind) != 0;
    }();
    if (!is_known) return nullptr;
    return CreateWindowExW(WS_EX_NOPARENTNOTIFY, kName, L"", WS_CHILD, 0, 0, width, height, window, nullptr, GetModuleHandleW(nullptr), nullptr);
}

std::string narrow(const wchar_t* text) {
    char letters[400] = "";
    WideCharToMultiByte(CP_UTF8, 0, text, -1, letters, sizeof letters - 1, nullptr, nullptr);
    return letters;
}

}  // namespace

// --- What it needs from Windows ---------------------------------------------------------------------------------------------

struct HdrWindows::Parts {
    std::string why;                    // it does not go on. Then nothing of this is used again
    Chip chip;
    std::string chip_name;

    // What stays as long as the OpenGL context does:
    Com<ID3D11Device> device;
    Com<ID3D11DeviceContext1> commands;
    Com<ID3DDeviceContextState> older;  // with which the device answers as one of Direct3D 10, too
    HANDLE shared = nullptr;            // the device, as OpenGL knows it
    Com<ID3D11Texture2D> picture;       // Both can use it,
    int across = 0, down = 0;           // and it is as large as the display.
    HANDLE object = nullptr;            // the same, as OpenGL knows it
    GLuint texture = 0;
    bool is_opengls = false;            // Direct3D may not touch it

    // What goes when the way is closed:
    SDL_Window* games = nullptr;
    HWND window = nullptr, inside = nullptr;  // the game's, and ours in it
    HMONITOR place = nullptr;           // the display on which most of it was
    Com<IDXGISwapChain3> chain;
    HANDLE turn = nullptr;              // gives a sign for every picture that has come to the display
    int unheard = 0;                    // so many signs did not come in time
    int width = 0, height = 0;          // of the window
    bool is_drawn = false;              // there is a picture for it
    static constexpr int kFirst = 100;  // so many pictures are not measured: in the first ones a driver still makes much
    int shown = 0;
    double taken = 0, returned = 0, given = 0;  // seconds: until OpenGL has the picture, until Direct3D has it again, and until Windows has it

    ~Parts() {
        shut();
        drop_picture();
        if (shared) chip.close_device(shared);
    }

    void shut() {
        give_back();
        if (turn) CloseHandle(std::exchange(turn, nullptr));
        chain.reset();
        if (commands) {
            commands->ClearState();
            commands->Flush();  // Otherwise it would keep the window's pictures for a while.
        }
        if (inside) DestroyWindow(std::exchange(inside, nullptr));
        unheard = shown = 0;
        is_drawn = false;
        taken = returned = given = 0;
    }

    bool fail(const char* what, unsigned long number = 0) {
        char text[200];
        std::snprintf(text, sizeof text, number ? "%s (%08lx)" : "%s", what, number);
        why = text;
        return false;
    }
    bool fail(const char* what, HRESULT number) { return fail(what, static_cast<unsigned long>(number)); }

    // Old drivers of AMD ask for functions of Direct3D 10 while OpenGL takes a picture or leaves it, and break if there are none.
    struct AsOlder {
        explicit AsOlder(Parts& parts) : its(parts) {
            if (its.older) its.commands->SwapDeviceContextState(its.older.get(), before.put());
        }
        ~AsOlder() {
            if (its.older) its.commands->SwapDeviceContextState(before.get(), nullptr);
        }
        AsOlder(const AsOlder&) = delete;
        AsOlder& operator=(const AsOlder&) = delete;
        Parts& its;
        Com<ID3DDeviceContextState> before;
    };

    bool open(SDL_Window* of_game) {
        games = of_game;
        window = handle_of(of_game);
        if (!window) return fail("SDL has no window of Windows");
        place = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        return (shared || ((chip.load() || fail("OpenGL shares no pictures with Direct3D")) && make_device())) && make_chain() && make_picture();
    }

    // Whether the next opening can go on with it. The chip may have begun anew in the meantime.
    bool is_good() const { return why.empty() && shared && device->GetDeviceRemovedReason() == S_OK; }

    bool make_device() {
        using MakeFactory = HRESULT(WINAPI*)(REFIID kind, void** factory);
        static const auto make_factory = function_of<MakeFactory>(windows_library(L"dxgi.dll"), "CreateDXGIFactory1");
        static const auto make = function_of<PFN_D3D11_CREATE_DEVICE>(windows_library(L"d3d11.dll"), "D3D11CreateDevice");
        Com<IDXGIFactory1> factory;
        if (!make || !make_factory || FAILED(make_factory(IID_PPV_ARGS(factory.put())))) return fail("this Windows has no Direct3D 11");
        LUID number = {};
        const bool knows = chip.find_number(number);
        unsigned long last = 0;
        Com<IDXGIAdapter1> one;
        for (UINT i = 0; factory->EnumAdapters1(i, one.put()) == S_OK; i++) {
            DXGI_ADAPTER_DESC1 says = {};
            one->GetDesc1(&says);
            const bool is_it = says.AdapterLuid.LowPart == number.LowPart && says.AdapterLuid.HighPart == number.HighPart;
            if ((says.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) || (knows && !is_it)) continue;
            constexpr D3D_FEATURE_LEVEL kLevels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
            D3D_FEATURE_LEVEL level = {};
            Com<ID3D11DeviceContext> context;
            last = static_cast<unsigned long>(
                make(one.get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, kLevels, ARRAYSIZE(kLevels), D3D11_SDK_VERSION, device.put(), &level, context.put()));
            commands = context.as<ID3D11DeviceContext1>();
            if (!commands) continue;
            if (const auto threads = context.as<ID3D11Multithread>()) threads->SetMultithreadProtected(TRUE);  // OpenGL's driver may have one of its own
            older.reset();
            constexpr D3D_FEATURE_LEVEL kOlder[] = {D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};  // There is none of them with a newer one.
            if (const auto newer = device.as<ID3D11Device1>()) {
                newer->CreateDeviceContextState(0, kOlder, ARRAYSIZE(kOlder), D3D11_SDK_VERSION, __uuidof(ID3D10Device1), nullptr, older.put());
            }
            SetLastError(0);
            shared = chip.open_device(device.get());
            last = GetLastError();
            chip_name = narrow(says.Description);
            if (shared) return true;
        }
        return fail("OpenGL and Direct3D have no chip in common", last);
    }

    bool make_chain() {
        const auto its_chip = device.as<IDXGIDevice1>();
        Com<IDXGIAdapter> one;
        Com<IDXGIFactory2> factory;
        if (!its_chip || FAILED(its_chip->GetAdapter(one.put())) || FAILED(one->GetParent(IID_PPV_ARGS(factory.put())))) return fail("this Windows is too old");
        RECT now = {};
        GetClientRect(window, &now);
        width = std::max(1, static_cast<int>(now.right));
        height = std::max(1, static_cast<int>(now.bottom));
        inside = make_window_in(window, width, height);
        if (!inside) return fail("no window inside the window", GetLastError());
        DXGI_SWAP_CHAIN_DESC1 wish = {};
        wish.Width = static_cast<UINT>(width);
        wish.Height = static_cast<UINT>(height);
        wish.Format = kFloats;
        wish.SampleDesc.Count = 1;
        wish.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        wish.BufferCount = kPictures;
        wish.Scaling = DXGI_SCALING_STRETCH;
        wish.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;  // The only kind in which a picture may be brighter than white.
        wish.Flags = kChainFlags;
        Com<IDXGISwapChain1> first;
        HRESULT made = factory->CreateSwapChainForHwnd(device.get(), inside, &wish, nullptr, nullptr, first.put());
        if (FAILED(made)) return fail("the window takes no pictures of Direct3D", made);
        factory->MakeWindowAssociation(inside, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);  // The game does that itself.
        chain = first.as<IDXGISwapChain3>();
        UINT can = 0;
        made = chain ? chain->CheckColorSpaceSupport(kLight, &can) : E_NOINTERFACE;
        if (SUCCEEDED(made)) made = can & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT ? chain->SetColorSpace1(kLight) : DXGI_ERROR_UNSUPPORTED;
        if (FAILED(made)) return fail("the window knows no light brighter than white", made);
        // Never more than one picture waits, or what a player does would be seen later. So the program goes on when the one before the last is on the display.
        chain->SetMaximumFrameLatency(2);
        turn = chain->GetFrameLatencyWaitableObject();
        if (turn) WaitForSingleObject(turn, 0);
        return true;
    }

    // What OpenGL draws into. Drivers of AMD never give the memory of one back, so there is a new one only for a window that is larger than every display before.
    bool make_picture() {
        if (width <= across && height <= down) return true;
        drop_picture();
        MONITORINFO display = {};
        display.cbSize = sizeof display;
        GetMonitorInfoW(place, &display);
        across = std::max({across, width, static_cast<int>(display.rcMonitor.right - display.rcMonitor.left)});
        down = std::max({down, height, static_cast<int>(display.rcMonitor.bottom - display.rcMonitor.top)});
        D3D11_TEXTURE2D_DESC wish = {};
        wish.Width = static_cast<UINT>(across);
        wish.Height = static_cast<UINT>(down);
        wish.MipLevels = wish.ArraySize = wish.SampleDesc.Count = 1;
        wish.Format = kFloats;
        wish.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (const HRESULT made = device->CreateTexture2D(&wish, nullptr, picture.put()); FAILED(made)) return fail("no memory for a picture of both", made);
        chip.make_textures(1, &texture);
        const AsOlder now(*this);
        SetLastError(0);
        object = chip.take_picture(shared, picture.get(), texture, GL_TEXTURE_2D, WGL_ACCESS_WRITE_DISCARD_NV);
        return object || fail("OpenGL takes no picture of Direct3D", GetLastError());
    }
    void drop_picture() {
        if (object) {
            const AsOlder now(*this);
            chip.leave_picture(shared, object);
        }
        if (texture) chip.drop_textures(1, &texture);
        object = nullptr;
        texture = 0;
        picture.reset();
    }

    // --- Picture after picture -------------------------------------------------------------------------------------------

    bool follow_window() {
        RECT now = {};
        GetClientRect(window, &now);
        const int new_width = static_cast<int>(now.right), new_height = static_cast<int>(now.bottom);
        if (new_width <= 0 || new_height <= 0 || (new_width == width && new_height == height)) return true;  // It has no size while it is minimised.
        SetWindowPos(inside, nullptr, 0, 0, new_width, new_height, SWP_NOZORDER | SWP_NOACTIVATE);
        const HRESULT changed = chain->ResizeBuffers(0, static_cast<UINT>(new_width), static_cast<UINT>(new_height), DXGI_FORMAT_UNKNOWN, kChainFlags);
        if (FAILED(changed)) return fail("the window takes no pictures in another size", changed);
        width = new_width;
        height = new_height;
        is_drawn = false;
        return make_picture();
    }

    bool take() {
        if (is_opengls) return true;
        SetLastError(0);
        is_opengls = chip.lock(shared, 1, &object);
        return is_opengls || fail("OpenGL cannot have the picture", GetLastError());
    }
    bool give_back() {
        if (!is_opengls) return true;
        is_opengls = false;
        SetLastError(0);
        return chip.unlock(shared, 1, &object) || fail("OpenGL does not give the picture back", GetLastError());
    }

    bool give() {
        Com<ID3D11Texture2D> next;
        HRESULT said = chain->GetBuffer(0, IID_PPV_ARGS(next.put()));
        if (FAILED(said)) return fail("the window has no place for a picture", said);
        const D3D11_BOX part = {0, 0, 0, static_cast<UINT>(width), static_cast<UINT>(height), 1};
        commands->CopySubresourceRegion(next.get(), 0, 0, 0, 0, picture.get(), 0, &part);
        said = chain->Present(1, 0);
        if (said == DXGI_ERROR_DEVICE_REMOVED || said == DXGI_ERROR_DEVICE_RESET) return fail("the chip has begun anew", device->GetDeviceRemovedReason());
        return SUCCEEDED(said) || fail("the window takes no picture", said);
    }

    // Until the picture before the last one is on the display. While that is asleep nobody says so, and then the program goes on without.
    void wait() {
        if (!turn) return;
        while (unheard > 0 && WaitForSingleObject(turn, 0) == WAIT_OBJECT_0) unheard--;
        if (WaitForSingleObject(turn, kPatience) != WAIT_OBJECT_0) unheard++;
    }

    // Where nobody of us can look, the log of a player says whether the pictures get there.
    void tell() const {
        const auto media = chain.as<IDXGISwapChainMedia>();
        DXGI_FRAME_STATISTICS_MEDIA news = {};
        UINT last = 0;
        const bool knows = media && SUCCEEDED(media->GetFrameStatisticsMedia(&news)) && SUCCEEDED(chain->GetLastPresentCount(&last));
        const char* const how = news.CompositionMode == DXGI_FRAME_PRESENTATION_MODE_COMPOSED  ? "Windows puts them together with other windows"
                                : news.CompositionMode == DXGI_FRAME_PRESENTATION_MODE_OVERLAY ? "the display takes them as they are"
                                                                                               : "Windows has another way for them";
        if (knows) log_line("HDR: of %u pictures the display has shown number %u, and %s", last, news.PresentCount, how);
        else log_line("HDR: Windows does not say whether the pictures are seen");
        const auto each = [this](double seconds) { return seconds / (shown - kFirst) * 1000; };
        log_line("HDR: OpenGL waits %.2f ms for a picture and gives it back in %.2f, Windows takes it in %.2f", each(taken), each(returned), each(given));
    }
};

// --- As the game uses it ------------------------------------------------------------------------------------------------------

HdrWindows::HdrWindows() = default;
HdrWindows::~HdrWindows() { close(); }

bool HdrWindows::is_possible() { return Chip().load(); }

bool HdrWindows::fits_context() {
    const auto say = reinterpret_cast<const GLubyte*(APIENTRY*)(GLenum)>(SDL_GL_GetProcAddress("glGetString"));
    const char* const version = say ? reinterpret_cast<const char*>(say(GL_VERSION)) : nullptr;
    return version && std::strncmp(version, "OpenGL ES", 9) != 0;
}

bool HdrWindows::open(SDL_Window* window, std::string& reason) {
    close();
    if (!parts_) parts_ = std::make_unique<Parts>();
    if (finish(parts_->open(window))) return true;
    reason = reason_;
    let_go();
    return false;
}

void HdrWindows::close() {
    if (!parts_) return;
    if (!parts_->is_good()) return let_go();
    parts_->shut();
}

void HdrWindows::let_go() { parts_.reset(); }

bool HdrWindows::is_open() const { return parts_ && parts_->chain; }

bool HdrWindows::finish(bool good) {
    if (!good) reason_ = parts_->why;
    return good;
}

bool HdrWindows::is_outdated() const { return is_open() && MonitorFromWindow(parts_->window, MONITOR_DEFAULTTONEAREST) != parts_->place; }

int HdrWindows::width() const { return is_open() ? parts_->width : 0; }
int HdrWindows::height() const { return is_open() ? parts_->height : 0; }

uint32_t HdrWindows::begin() {
    if (!is_open()) return 0;
    const double begun = Stopwatch::now();
    const bool good = finish(parts_->follow_window() && parts_->take());
    parts_->taken += Stopwatch::now() - begun;
    return good ? parts_->texture : 0;
}

bool HdrWindows::show() {
    if (!is_open()) return false;
    const double begun = Stopwatch::now();
    Parts& parts = *parts_;
    const bool is_first = parts.shown == 0;
    if (!finish(parts.give_back())) return false;
    const double back = Stopwatch::now();
    parts.returned += back - begun;
    parts.is_drawn = true;
    if (is_first) ShowWindow(parts.inside, SW_SHOWNA);
    if (!finish(parts.give())) return false;
    parts.given += Stopwatch::now() - back;
    // If the game has all of the display, OpenGL's driver may bring its pictures there past Windows. With one more it notices that something lies over it.
    if (is_first) SDL_GL_SwapWindow(parts.games);
    parts.wait();
    constexpr int kSome = 600;
    if (++parts.shown == Parts::kFirst) parts.taken = parts.returned = parts.given = 0;
    if (parts.shown == kSome) parts.tell();
    return true;
}

bool HdrWindows::show_again() {
    if (!is_open() || !parts_->is_drawn || parts_->is_opengls || !finish(parts_->give())) return false;
    parts_->wait();
    return true;
}

std::string HdrWindows::description() const {
    if (!is_open()) return "nothing";
    return parts_->chip_name + " copies " + std::to_string(width()) + " x " + std::to_string(height()) + " pixels, 16 bits for each colour";
}

uint32_t HdrWindows::look_back() {
    constexpr int kRows = 64;
    constexpr uint16_t kDark = 0x2800, kEndless = 0x7c00;  // with 16 bits and a point: a light of 2.5 candelas, and what is no light any more
    const int rows = std::min(kRows, height());
    const std::vector<uint16_t> numbers = read((height() - rows) / 2, rows);
    bool has_light = false;
    uint32_t number = 0;
    for (size_t i = 0; i < numbers.size(); i++) {
        if (i % 4 == 3) continue;  // how much one sees through it
        has_light = has_light || (numbers[i] > kDark && numbers[i] < kEndless);
        number = number * 31 + numbers[i];
    }
    return has_light ? std::max(number, uint32_t{1}) : 0;
}

std::vector<uint16_t> HdrWindows::read() { return read(0, height()); }

std::vector<uint16_t> HdrWindows::read(int from, int rows) {
    if (!is_open() || !parts_->is_drawn || parts_->is_opengls) return {};
    D3D11_TEXTURE2D_DESC wish = {};
    parts_->picture->GetDesc(&wish);
    wish.Width = static_cast<UINT>(width());
    wish.Height = static_cast<UINT>(rows);
    wish.Usage = D3D11_USAGE_STAGING;
    wish.BindFlags = 0;
    wish.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Com<ID3D11Texture2D> copy;
    D3D11_MAPPED_SUBRESOURCE has = {};
    const D3D11_BOX part = {0, static_cast<UINT>(from), 0, wish.Width, static_cast<UINT>(from + rows), 1};
    if (FAILED(parts_->device->CreateTexture2D(&wish, nullptr, copy.put()))) return {};
    parts_->commands->CopySubresourceRegion(copy.get(), 0, 0, 0, 0, parts_->picture.get(), 0, &part);
    if (FAILED(parts_->commands->Map(copy.get(), 0, D3D11_MAP_READ, 0, &has))) return {};
    const size_t length = 4 * static_cast<size_t>(width());
    std::vector<uint16_t> numbers(length * wish.Height);
    for (size_t y = 0; y < wish.Height; y++) {
        std::memcpy(numbers.data() + y * length, static_cast<const uint8_t*>(has.pData) + y * has.RowPitch, length * sizeof(uint16_t));
    }
    parts_->commands->Unmap(copy.get(), 0);
    return numbers;
}

}  // namespace beyond

#endif
