#include "system/device.h"

#include <SDL_cpuinfo.h>
#include <SDL_platform.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#if defined(_WIN32)
#include <windows.h>

#include <filesystem>
#elif defined(__EMSCRIPTEN__)
#include <emscripten.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#elif defined(__SWITCH__)
#include <malloc.h>
#include <switch.h>
#elif defined(__vita__)
#include <malloc.h>

#include "system/vita.h"
#elif defined(__linux__)
#include <unistd.h>
#endif

#if defined(__ANDROID__)
#include "system/activity.h"
#elif defined(__IPHONEOS__)
#include "system/ios.h"
#endif
#include "system/own_program.h"
#include "system/platform.h"
#include "system/switch.h"

namespace beyond {

namespace {

std::string together(const std::string& first, const std::string& second) { return first + (first.empty() || second.empty() ? "" : " ") + second; }

// In the letters that the game can draw, and without the brackets that mean something in its texts.
std::string plain(const std::string& text) {
    std::string result;
    for (const char letter : text.substr(0, 80)) {
        if (letter == '{' || letter == '}') result += letter == '{' ? '(' : ')';
        else if (letter >= ' ' && letter <= '~') result += letter;
    }
    while (!result.empty() && result.back() == ' ') result.pop_back();
    return result;
}

#if defined(__ANDROID__)

// What Java has given, if nothing went wrong there.
std::string take_text(JNIEnv* java, jobject given) {
    const bool is_right = !java->ExceptionCheck();
    java->ExceptionClear();
    const jstring text = is_right ? static_cast<jstring>(given) : nullptr;
    const char* const letters = text ? java->GetStringUTFChars(text, nullptr) : nullptr;
    const std::string result = letters ? letters : "";
    if (letters) java->ReleaseStringUTFChars(text, letters);
    java->DeleteLocalRef(text);
    return result;
}

// Everything else in this class of Android's may be about a single phone, so only these are asked for.
std::string build_of_android(const char* type_name, const char* field_name) {
    const Activity activity;
    JNIEnv* const java = activity.java;
    const jclass type = java->FindClass(type_name);
    const jfieldID field = type ? java->GetStaticFieldID(type, field_name, "Ljava/lang/String;") : nullptr;
    const std::string result = take_text(java, field ? java->GetStaticObjectField(type, field) : nullptr);
    java->DeleteLocalRef(type);
    return result;
}

Device look() {
    return {together("Android", build_of_android("android/os/Build$VERSION", "RELEASE")),
            name_of_device(build_of_android("android/os/Build", "MANUFACTURER"), build_of_android("android/os/Build", "MODEL"))};
}

#elif defined(__EMSCRIPTEN__)

// The browser says nothing true about the version of the system.
EM_JS(int, describe_browser, (uint8_t* to, int most), {
    const says = navigator.userAgent;
    const browsers = [["Edge", "Edg[A-Za-z]*"], ["Opera", "OPR"], ["Samsung Internet", "SamsungBrowser"], ["Firefox", "Firefox"], ["Firefox", "FxiOS"],
                      ["Chrome", "Chrome"], ["Chrome", "CriOS"], ["Safari", "Version"]];
    let browser = "A browser";
    for (const [name, sign] of browsers) {
        const found = new RegExp(sign + "/([0-9]+)").exec(says);
        if (!found) continue;
        browser = name + " " + found[1];
        break;
    }
    const system = ["Android", "iPhone", "iPad", "Windows", "CrOS", "Mac", "Linux"].find((name) => says.includes(name));
    const text = new TextEncoder().encode(browser + (system ? " on " + system : "")).subarray(0, most);
    HEAPU8.set(text, to);
    return text.length;
});

Device look() {
    uint8_t text[80];
    const int count = describe_browser(text, sizeof text);
    return {std::string(text, text + count), {}};
}

#elif defined(__WIIU__)

Device look() { return {"Cafe OS", "Wii U"}; }

#elif defined(BEYOND_XBOX)

Device look() { return {"Xbox", {}}; }

#elif defined(_WIN32)

std::string registry(const wchar_t* key, const wchar_t* name) {
    wchar_t text[128] = {};
    DWORD size = sizeof text;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key, name, RRF_RT_REG_SZ, nullptr, text, &size) != ERROR_SUCCESS) return {};
    return std::filesystem::path(text).u8string();
}

Device look() {
    // Windows 11 calls itself 10 everywhere but in this number.
    const std::string build = registry(L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuildNumber");
    const int number = std::atoi(build.c_str());
    std::string system = number >= 22000 ? "Windows 11" : number >= 10240 ? "Windows 10" : "Windows";
    if (number > 0) system += " build " + build;
    if (HMODULE library = GetModuleHandleW(L"ntdll.dll"); library && GetProcAddress(library, "wine_get_version")) system += " in Wine";
    constexpr const wchar_t* kBoard = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    return {system, name_of_device(registry(kBoard, L"SystemManufacturer"), registry(kBoard, L"SystemProductName"))};
}

#elif defined(__APPLE__)

std::string kernel(const char* name) {
    char text[80] = {};
    size_t size = sizeof text - 1;
    return sysctlbyname(name, text, &size, nullptr, 0) == 0 ? text : "";
}

#if defined(__IPHONEOS__)
// The Simulator runs on the processor of a Mac, and says elsewhere which device it is.
Device look() {
    const std::string simulated = environment("SIMULATOR_MODEL_IDENTIFIER");
    return {name_of_ios(), simulated.empty() ? kernel("hw.machine") : simulated};
}
#else
Device look() { return {together("macOS", kernel("kern.osproductversion")), kernel("hw.model")}; }
#endif

#elif defined(__vita__)
Device look() { return {"PlayStation Vita", {}}; }
#elif defined(__SWITCH__)

std::string name_of_switch() {
    constexpr u64 kLite = 2, kSecond = 3, kOled = 5;
    u64 kind = 0;
    if (R_SUCCEEDED(splInitialize())) {
        if (R_FAILED(splGetConfig(SplConfigItem_HardwareType, &kind))) kind = 0;
        splExit();
    }
    return std::string("Nintendo Switch") + (kind == kLite ? " Lite" : kind == kSecond ? " of 2019" : kind == kOled ? " OLED" : "");
}

Device look() {
    char text[64];
    const u32 version = hosversionGet();
    std::snprintf(text, sizeof text, "Horizon %u.%u.%u%s", HOSVER_MAJOR(version), HOSVER_MINOR(version), HOSVER_MICRO(version),
                  hosversionIsAtmosphere() ? " with Atmosphere" : "");
    return {text, name_of_switch()};
}

#else

// What follows after `begin` in the first line of a file that begins so. These files of Linux do not say how long they are.
std::string line_of(const char* path, const std::string& begin = {}) {
    FILE* const file = fopen(path, "r");
    if (!file) return {};
    std::string found;
    char line[256];
    while (found.empty() && fgets(line, sizeof line, file)) {
        std::string text = line;
        if (text.compare(0, begin.size(), begin) != 0) continue;
        text.erase(0, begin.size());
        for (const char letter : text) {
            if (letter != '"' && letter != '\n') found += letter;
        }
    }
    fclose(file);
    return found;
}

Device look() {
    Device device;
    // PortMaster tells every game what it runs on.
    const std::string firmware = environment("CFW_NAME");
    if (!firmware.empty()) device = {together(firmware, environment("CFW_VERSION")), environment("DEVICE_NAME")};
    for (const char* path : {"/run/host/os-release", "/etc/os-release"}) {  // the first one is there if we run in a box of another system
        if (!device.system.empty()) break;
        device.system = line_of(path, "PRETTY_NAME=");
        const bool has_number = device.system.find_first_of("0123456789") != std::string::npos;
        if (!device.system.empty() && !has_number) device.system = together(device.system, line_of(path, "VERSION_ID="));  // SteamOS
    }
    if (device.system.empty()) device.system = SDL_GetPlatform();
    if (device.name.empty()) device.name = line_of("/proc/device-tree/model");
    if (device.name.empty()) device.name = name_of_device(line_of("/sys/class/dmi/id/sys_vendor"), line_of("/sys/class/dmi/id/product_name"));
    return device;
}

#endif

}  // namespace

std::string name_of_device(std::string maker, const std::string& model) {
    // "Dell Inc." is Dell
    for (const char* rest : {",", " Inc", " INC", " Co.", " CO.", " Corp", " CORP", " Computer", " COMPUTER"}) maker = maker.substr(0, maker.find(rest));
    const auto small = [](std::string text) {
        for (char& letter : text) letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
        return text;
    };
    const std::string name = small(model), by = small(maker);
    for (const char* nothing : {"o.e.m.", "system product", "default string", "not applicable", "not specified", "undefined", "unknown"}) {
        if (name.find(nothing) != name.npos) return {};
    }
    return name.empty() || name.compare(0, by.size(), by) == 0 ? model : together(maker, model);
}

Device this_device() {
    const Device device = look();
    return {plain(device.system), plain(device.name)};
}

int memory_of_device() {
#if defined(__SWITCH__)
    return switch_memory();
#elif defined(__vita__)
    return kVitaHeapMiB;
#else
    return SDL_GetSystemRAM();
#endif
}

bool has_little_memory() {
#if defined(__SWITCH__)
    constexpr int kNeeded = 640;  // megabytes. The game takes more than 400. The album leaves it about 280, the place of a game more than 3000
    return switch_memory() < kNeeded;
#else
    return false;
#endif
}

int memory_in_use() {
#if defined(__SWITCH__) || defined(__vita__)
    return static_cast<int>(mallinfo().arena >> 20);
#elif defined(__linux__)
    // Its pages: all, and those that are in memory now
    long all = 0, taken = 0;
    FILE* const file = fopen("/proc/self/statm", "r");
    if (file && fscanf(file, "%ld %ld", &all, &taken) != 2) taken = 0;
    if (file) fclose(file);
    return static_cast<int>(taken * (sysconf(_SC_PAGESIZE) / 1024) / 1024);
#else
    return 0;
#endif
}

KnownEnd known_end() {
#if defined(__ANDROID__)
    const Activity activity;
    const jmethodID find = activity.find("lastEnd", "()Ljava/lang/String;");
    const std::string said = take_text(activity.java, find ? activity.java->CallObjectMethod(activity.self, find) : nullptr);
    const std::string word = said.substr(0, said.find(' '));
    return {word == "-" ? std::string() : word, said.substr(std::min(word.size() + 1, said.size()))};
#else
    return {};
#endif
}

std::string start_of_program() {
#if defined(__SWITCH__)
    return switch_start();
#else
    const std::string image = app_image();
    return image.empty() ? std::string() : "Opened from " + image;
#endif
}

}  // namespace beyond
