#include "net/epic_sdk.h"

#ifdef BEYOND_EOS

#include <SDL.h>
#include <array>
#include <cstdlib>
#include <cstdio>
#include <string_view>
#if defined(_WIN32)
#include <filesystem>
#include <windows.h>
#else
#include <unistd.h>
#endif

#if defined(__linux__) && !defined(__ANDROID__)
#include <cerrno>
#include <cstring>
#include <link.h>
#include <sys/stat.h>

#include "system/own_pages.h"
#include "system/own_program.h"
#endif

#include "net/epic.h"
#include "epic_defaults.h"

namespace beyond::epic {
namespace {

// In an AppImage this is the mounted program, not the file that the player started.
std::string folder() {
    char* base = SDL_GetBasePath();
    std::string result = base ? base : "";
    SDL_free(base);
    return result;
}

bool present(const std::string& path) {
    SDL_RWops* file = SDL_RWFromFile(path.c_str(), "rb");
    if (!file) return false;
    SDL_RWclose(file);
    return true;
}

std::string path_of_library() {
    const std::string base = folder();
    if (base.empty()) return {};
#if defined(_WIN32)
    return base + "EOSSDK-Win64-Shipping.dll";
#elif defined(__APPLE__)
    return base + "../Frameworks/libEOSSDK-Mac-Shipping.dylib";
#else
    const std::string name = "libEOSSDK-Linux-Shipping.so";
    if (present(base + name)) return base + name;
    return base + "lib/" + name;
#endif
}

#if defined(_WIN32)
// Look beside the executable only for the files that ship with the game. Windows supplies all their other dependencies.
HMODULE load_windows(const std::string& path, std::string& error, bool& lacks_runtime) {
    namespace fs = std::filesystem;
    const auto dll = fs::u8path(path);
    auto load = [&](const fs::path& file) {
        HMODULE module = LoadLibraryExW(file.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!module) {
            const DWORD code = GetLastError();
            error += " (";
            if (file != dll) error += file.filename().u8string() + ", ";
            error += "Windows error " + std::to_string(code);
            wchar_t message[512]{};
            const DWORD flags = FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_MAX_WIDTH_MASK;
            if (FormatMessageW(flags, nullptr, code, 0, message, 512, nullptr)) {
                char text[2048]{};
                if (WideCharToMultiByte(CP_UTF8, 0, message, -1, text, 2048, nullptr, nullptr)) {
                    error += ": ";
                    error += text;
                }
            }
            lacks_runtime = code == ERROR_MOD_NOT_FOUND || file != dll;
            if (lacks_runtime) error += " Check the Microsoft Visual C++ x64 runtime.";
            error += ")";
        }
        return module;
    };
    for (const auto* name : {L"VCRUNTIME140.dll", L"VCRUNTIME140_1.dll", L"MSVCP140.dll"}) {
        const auto runtime = dll.parent_path() / name;
        if (GetFileAttributesW(runtime.c_str()) != INVALID_FILE_ATTRIBUTES && !load(runtime)) return nullptr;
    }
    return load(dll);
}
#endif

}  // namespace

Sdk& library() {
    static Sdk sdk;
    return sdk;
}

bool Sdk::resolve(std::string& error) {
    if (resolved) return true;
    lacks_runtime = false;
    const auto path = path_of_library();
    error = path;
    if (path.empty() || !present(path)) return false;
#if defined(_WIN32)
    if (!library) library = load_windows(path, error, lacks_runtime);
    if (!library) return false;
#else
    if (!library) library = SDL_LoadObject(path.c_str());
    if (!library) {
        error += " (";
        error += SDL_GetError();
        error += ")";
        return false;
    }
#endif
#if defined(__linux__) && !defined(__ANDROID__)
    // This library arrives after startup. Steam may take its folder away while the game is still saving.
    if (is_image_mounted()) {
        struct stat file{};
        const int problem = stat(path.c_str(), &file) == 0 ? take_pages_from(file.st_dev) : errno;
        if (problem) {
            error += " (";
            error += std::strerror(problem);
            error += ")";
            return false;
        }
    }
#endif
#define EPIC_LOAD(name) \
    name = reinterpret_cast<decltype(name)>(SDL_LoadFunction(library, "EOS_" #name)); \
    if (!name) { error += " (missing EOS_" #name ")"; return false; }
    BEYOND_EPIC_FUNCTIONS(EPIC_LOAD)
#undef EPIC_LOAD
    LobbySearch_SetLobbyId = reinterpret_cast<decltype(LobbySearch_SetLobbyId)>(SDL_LoadFunction(library, "EOS_LobbySearch_SetLobbyId"));
    Lobby_PromoteMember = reinterpret_cast<decltype(Lobby_PromoteMember)>(SDL_LoadFunction(library, "EOS_Lobby_PromoteMember"));
    resolved = true;
    return true;
}

bool Sdk::load() {
    if (started) return true;
    std::string error;
    if (!resolve(error)) return false;
    EOS_InitializeOptions options{};
    options.ApiVersion = EOS_INITIALIZE_API_LATEST;
    options.ProductName = "Dungeons of Infinity and Beyond";
    options.ProductVersion = "1";
    started = Initialize(&options) == EOS_EResult::EOS_Success;
    return started;
}

void Sdk::stop_at_exit() {
    // Shut down the HTTP worker before its libraries run their own exit handlers.
    if (!registered) registered = std::atexit([] { epic::library().Shutdown(); }) == 0;
}

bool Settings::read(const std::string& file) {
    if (file.empty()) {
        *this = packaged_settings();
        return !product.empty();
    }
    SDL_RWops* input = SDL_RWFromFile(file.c_str(), "rb");
    if (!input) return false;
    std::array<char, 4096> buffer{};
    const size_t size = SDL_RWread(input, buffer.data(), 1, buffer.size());
    SDL_RWclose(input);
    std::string_view lines(buffer.data(), size);
    if (size == buffer.size() || lines.find('\0') != lines.npos) return false;
    while (!lines.empty()) {
        auto row = lines.substr(0, lines.find('\n'));
        lines.remove_prefix(row.size() + (row.size() < lines.size() ? 1u : 0u));
        if (!row.empty() && row.back() == '\r') row.remove_suffix(1);
        const auto equal = row.find('=');
        if (equal == row.npos) continue;
        const auto key = row.substr(0, equal), value = row.substr(equal + 1);
        if (key == "EOS_PRODUCT_ID") product = value;
        if (key == "EOS_SANDBOX_ID") sandbox = value;
        if (key == "EOS_DEPLOYMENT_ID") deployment = value;
        if (key == "EOS_CLIENT_ID") client = value;
        if (key == "EOS_CLIENT_SECRET") secret = value;
    }
    return !product.empty() && !sandbox.empty() && !deployment.empty() && !client.empty() && !secret.empty();
}

EOS_HPlatform Settings::open(const Sdk& sdk) const {
    EOS_Platform_Options options{};
    options.ApiVersion = EOS_PLATFORM_OPTIONS_API_LATEST;
    options.ProductId = product.c_str();
    options.SandboxId = sandbox.c_str();
    options.DeploymentId = deployment.c_str();
    options.ClientCredentials.ClientId = client.c_str();
    options.ClientCredentials.ClientSecret = secret.c_str();
    options.Flags = EOS_PF_DISABLE_OVERLAY | EOS_PF_DISABLE_SOCIAL_OVERLAY;
    options.TickBudgetInMilliseconds = 2;
    return sdk.Platform_Create(&options);
}

}  // namespace beyond::epic

namespace beyond {

int check_epic() {
    FILE* output = stdout;
#if !defined(_WIN32)
    // The Linux library writes to stdout when loaded and again at process exit. Keep the original pipe for our one line.
    output = fdopen(dup(STDOUT_FILENO), "w");
    if (!output || !std::freopen("/dev/null", "w", stdout)) return 1;
#endif
    std::string error;
    int code = 1;
    if (!epic::library().resolve(error)) {
        for (char& c : error) if (c == '\n' || c == '\r') c = ' ';
        std::fprintf(output, "Online play lacks its library: %s\n", error.c_str());
    } else if (!epic::Settings{}.read({})) {
        std::fputs("Online play lacks its five values.\n", output);
    } else {
        std::fputs("Online play is there.\n", output);
        code = 0;
    }
    std::fflush(output);
    if (output != stdout) std::fclose(output);
    return code;
}

bool test_epic_pages([[maybe_unused]] bool read_pages) {
#if defined(__linux__) && !defined(__ANDROID__)
    if (!is_image_mounted()) return false;
    if (!read_pages) {
        std::string error;
        return epic::library().resolve(error);
    }
    return dl_iterate_phdr([](dl_phdr_info* info, size_t, void*) {
        if (!info->dlpi_name || !std::strstr(info->dlpi_name, "/libEOSSDK-Linux-Shipping.so")) return 0;
        const auto page = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
        bool read = false;
        for (size_t i = 0; i < info->dlpi_phnum; ++i) {
            const auto& segment = info->dlpi_phdr[i];
            if (segment.p_type != PT_LOAD || !(segment.p_flags & PF_R)) continue;
            const auto begin = info->dlpi_addr + segment.p_vaddr;
            for (auto at = begin; at < begin + segment.p_memsz; at += page - at % page) {
                (void)*reinterpret_cast<const volatile uint8_t*>(at);
                read = true;
            }
        }
        return read ? 1 : 0;
    }, nullptr) == 1;
#else
    return false;
#endif
}

bool epic_available(const std::string& file) {
    return epic::present(epic::path_of_library()) && epic::Settings{}.read(file);
}

}  // namespace beyond

#endif
