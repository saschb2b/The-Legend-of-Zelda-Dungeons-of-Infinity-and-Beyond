// What Windows says of the display that the window is on.
//
// DXGI knows which displays show HDR at the moment, and how bright they get: what the player has measured with Windows' own program for that, or what the
// display says of itself. How bright the white of ordinary programs is there stands in the settings of the display, and another part of Windows tells it.
#if defined(_WIN32)

#include <SDL.h>
#include <SDL_syswm.h>
#include <dxgi1_6.h>

#include <vector>

#include "system/first_window.h"
#include "system/hdr_display.h"
#include "system/windows_parts.h"

namespace beyond {

HMODULE windows_library(const wchar_t* name) { return LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); }

HWND handle_of(SDL_Window* window) {
    SDL_SysWMinfo system;
    SDL_VERSION(&system.version);
    return window && SDL_GetWindowWMInfo(window, &system) && system.subsystem == SDL_SYSWM_WINDOWS ? system.info.win.window : nullptr;
}

namespace {

struct Look {
    Com<IDXGIFactory1> factory;  // It knows the displays as they were when it was made, and says when that is over.
    HMONITOR place = nullptr;
    HdrDisplay display;
    // The display, as the part of Windows calls it that knows its white
    LUID chip = {};
    UINT32 number = 0;
    bool has_number = false;
};

template <class Answer>
bool ask(Answer& answer, DISPLAYCONFIG_DEVICE_INFO_TYPE what, LUID chip, UINT32 number) {
    answer.header.type = what;
    answer.header.size = sizeof answer;
    answer.header.adapterId = chip;
    answer.header.id = number;
    return DisplayConfigGetDeviceInfo(&answer.header) == ERROR_SUCCESS;
}

// Takes some milliseconds.
void find_number(const wchar_t* name, Look& look) {
    UINT32 path_count = 0, mode_count = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &path_count, &mode_count) != ERROR_SUCCESS) return;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(path_count);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(mode_count);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &path_count, paths.data(), &mode_count, modes.data(), nullptr) != ERROR_SUCCESS) return;
    paths.resize(path_count);
    for (const DISPLAYCONFIG_PATH_INFO& path : paths) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source = {};
        if (!ask(source, DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, path.sourceInfo.adapterId, path.sourceInfo.id)) continue;
        if (lstrcmpW(source.viewGdiDeviceName, name) != 0) continue;
        look.chip = path.targetInfo.adapterId;
        look.number = path.targetInfo.id;
        look.has_number = true;
        return;
    }
}

// Whether a display shows HDR. One with "wide colours" and 8 bits does not, though an older function of Windows says of that, too, that it does.
bool has_hdr(const DXGI_OUTPUT_DESC1& says) { return says.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020; }

// Goes on until `take` has had enough. False if there is none for it.
template <class Take>
bool find_display(Com<IDXGIFactory1>& factory, Take take) {
    using Make = HRESULT(WINAPI*)(REFIID kind, void** factory);
    static const Make make = function_of<Make>(windows_library(L"dxgi.dll"), "CreateDXGIFactory1");
    if (!make || FAILED(make(IID_PPV_ARGS(factory.put())))) return false;
    Com<IDXGIAdapter1> chip;
    for (UINT i = 0; factory->EnumAdapters1(i, chip.put()) == S_OK; i++) {
        Com<IDXGIOutput> output;
        for (UINT j = 0; chip->EnumOutputs(j, output.put()) == S_OK; j++) {
            const auto newer = output.as<IDXGIOutput6>();  // since 2017
            DXGI_OUTPUT_DESC1 says = {};
            if (newer && SUCCEEDED(newer->GetDesc1(&says)) && take(says, *chip.get())) return true;
        }
    }
    return false;
}

void look_anew(HMONITOR place, Look& look) {
    look = {};
    look.place = place;
    DXGI_OUTPUT_DESC1 its = {};
    const bool is_known = find_display(look.factory, [&](const DXGI_OUTPUT_DESC1& says, IDXGIAdapter1&) {
        its = says;
        return says.Monitor == place;
    });
    look.display.on = is_known && has_hdr(its);
    if (!look.display.on) return;
    look.display.takes_light = true;
    look.display.measured = its.MaxLuminance > 0;
    if (its.MaxLuminance > 0) look.display.brightest = look.display.whole = its.MaxLuminance;
    if (its.MaxFullFrameLuminance > 0) look.display.whole = its.MaxFullFrameLuminance;
    find_number(its.DeviceName, look);
}

}  // namespace

#if defined(_WIN64)
FirstDisplay first_display() {
    FirstDisplay display;
    MEMORYSTATUSEX memory = {};
    memory.dwLength = sizeof memory;
    if (GlobalMemoryStatusEx(&memory)) display.available_mb = static_cast<int>(memory.ullAvailPhys >> 20);
    const HMONITOR primary = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    Com<IDXGIFactory1> factory;
    find_display(factory, [&](const DXGI_OUTPUT_DESC1& says, IDXGIAdapter1& adapter) {
        if (says.Monitor != primary) return false;
        DXGI_ADAPTER_DESC1 chip = {};
        LARGE_INTEGER version = {};
        if (FAILED(adapter.GetDesc1(&chip))) return true;
        display.vendor = chip.VendorId;
        display.device = chip.DeviceId;
        if (SUCCEEDED(adapter.CheckInterfaceSupport(__uuidof(IDXGIDevice), &version))) display.driver = static_cast<uint64_t>(version.QuadPart);
        display.hdr = has_hdr(says);
        return true;
    });
    return display;
}
#endif

bool has_hdr_display() {
    Com<IDXGIFactory1> factory;
    return find_display(factory, [](const DXGI_OUTPUT_DESC1& says, IDXGIAdapter1&) { return has_hdr(says); });
}

HdrDisplay look_at_hdr_display(SDL_Window* window) {
    static Look& look = *new Look;  // for as long as the program runs
    const HWND handle = handle_of(window);
    if (!handle) return {};
    // The one with the largest part of the window. Windows shows it on all of them, but only one can have the picture as it has to be.
    const HMONITOR place = MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST);
    if (!look.factory || !look.factory->IsCurrent() || place != look.place) look_anew(place, look);
    if (!look.display.on) return look.display;
    DISPLAYCONFIG_SDR_WHITE_LEVEL white = {};
    if (look.has_number && ask(white, DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL, look.chip, look.number) && white.SDRWhiteLevel > 0) {
        constexpr float kStep = 80.0f / 1000;  // candelas
        look.display.white = static_cast<float>(white.SDRWhiteLevel) * kStep;
    }
    return look.display;
}

}  // namespace beyond

#endif
