#include "system/steam_library.h"

#include <SDL.h>

#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <system_error>
#if defined(_WIN32) && !defined(BEYOND_XBOX)
#include <windows.h>
#endif

#include "system/app_folder.h"
#include "system/own_program.h"
#include "system/real_files.h"

namespace beyond {

#if defined(_WIN32) && !defined(BEYOND_XBOX)

bool has_steam() {
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamExe", RRF_RT_REG_SZ, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}

bool add_to_steam() { return SDL_OpenURL("steam://AddNonSteamGame") == 0; }

#elif defined(__MACOSX__)

bool has_steam() {
    std::error_code unknown;
    return std::filesystem::exists("/Applications/Steam.app", unknown);
}

bool add_to_steam() { return SDL_OpenURL("steam://AddNonSteamGame") == 0; }

#elif defined(__linux__) && defined(__x86_64__) && !defined(__ANDROID__)

namespace {

std::string in_address(const std::string& text) {
    std::string result;
    for (const char letter : text) {
        const auto number = static_cast<unsigned char>(letter);
        char code[4];
        std::snprintf(code, sizeof code, number < 128 && SDL_isalnum(number) ? "%c" : "%%%02X", number);
        result += code;
    }
    return result;
}

}  // namespace

bool has_steam() {
    std::error_code unknown;
    for (const char* const place : {"/.steam", "/.var/app/com.valvesoftware.Steam", "/snap/steam"}) {
        if (std::filesystem::exists(home_folder() + place, unknown)) return true;
    }
    return false;
}

// As SteamOS does it for a program that a player adds there: a file that says how to start it, another one as a sign that somebody has asked for it,
// and an address that Steam opens. What it does then is written down nowhere but in its own script (steamos-add-to-steam).
bool add_to_steam() {
    const std::string program = program_file(), name = "Dungeons of Infinity and Beyond", folder = find_app_folder({}).path;
    const std::string entry = folder + "/" + name + ".desktop";
    const std::string text = "[Desktop Entry]\nType=Application\nName=" + name + "\nExec=\"" + program + "\"\n";
    std::string error;
    const bool can_stand_there = !program.empty() && program.find_first_of("\"\\`$%\r\n") == program.npos;  // each of these would need a way of its own
    if (!can_stand_there || !make_folder(folder, error)) return false;
    if (!write_file(entry, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error)) return false;
    if (FILE* const sign = std::fopen("/tmp/addnonsteamgamefile", "ab")) std::fclose(sign);
    return SDL_OpenURL(("steam://addnonsteamgame/" + in_address(entry)).c_str()) == 0;
}

#else

bool has_steam() { return false; }
bool add_to_steam() { return false; }

#endif

}  // namespace beyond
