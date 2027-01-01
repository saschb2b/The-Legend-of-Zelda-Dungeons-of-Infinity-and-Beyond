// Pictures and music a player puts beside the saves. No ordinary file lookup, logging or caching: a reload sees the disk as it is now.
#include "system/files.h"

#include <SDL.h>

#include <algorithm>
#include <filesystem>
#include <set>
#include <system_error>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "core/png.h"
#include "core/text.h"
#include "system/platform.h"

namespace beyond {

namespace {

namespace fs = std::filesystem;

std::string folded(std::string_view text) {
    std::string result(text);
    for (char& letter : result) {
        if (letter >= 'A' && letter <= 'Z') letter = static_cast<char>(letter + ('a' - 'A'));
    }
    return result;
}

// Each name is one portable path component. Windows also treats a device with an extension as the device.
bool plain_name(std::string_view name) {
    if (name.empty() || name.size() > 255 || name.front() == '.' || name.back() == '.' || name.back() == ' ' || name.find_first_of("/\\:\"<>|?*") != name.npos) return false;
    std::string again;
    for (size_t at = 0; at < name.size();) {
        const uint32_t letter = read_character(name, at);
        if (letter < 32 || letter == 127 || (letter >= 0xD800 && letter <= 0xDFFF) || letter > 0x10FFFF) return false;
        append_character(again, letter);
    }
    if (again != name) return false;
    std::string stem = folded(name.substr(0, name.find('.')));
    while (!stem.empty() && stem.back() == ' ') stem.pop_back();
    if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul") return false;
    return !(stem.size() == 4 && (stem.compare(0, 3, "com") == 0 || stem.compare(0, 3, "lpt") == 0) && stem[3] >= '0' && stem[3] <= '9');
}

struct Folder {
    bool music = false, numbered = false, palette = false;
    std::string_view slot;

    bool accepts(std::string_view name) const {
        if (name.size() <= 4 || !plain_name(name)) return false;
        const std::string end = folded(name.substr(name.size() - 4));
        return music ? end == ".ogg" || end == ".wav" : end == ".png";
    }
};

// The scripts choose the names of the places and the heroes. Only old numbered slots have a second home.
bool parse_folder(std::string_view path, Folder& folder) {
    if (path.size() > 280) return false;  // a slot of up to 255 bytes and its two folder names
    const size_t first = path.find('/');
    const std::string_view kind = path.substr(0, first);
    folder.music = kind == "Music";
    if (!folder.music && kind != "Characters") return false;
    if (first == path.npos) return true;
    path.remove_prefix(first + 1);
    const size_t next = path.find('/');
    if (!folder.music && folded(path.substr(0, next)) == "pal") {
        folder.palette = true;
        return next == path.npos;
    }
    if (next != path.npos) {
        if (folder.music || folded(path.substr(next)) != "/pal") return false;
        folder.palette = true;
    }
    folder.slot = path.substr(0, next);
    if (!plain_name(folder.slot)) return false;
    folder.numbered = !folder.music && folder.slot.size() == 1 && folder.slot.front() >= '1' && folder.slot.front() <= '9';
    return true;
}

bool ordinary(const fs::path& path, fs::file_type type) {
    std::error_code error;
#if defined(BEYOND_XBOX)
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) || (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
#elif defined(_WIN32)
    // A junction is a directory to symlink_status on some versions of Windows.
    if (GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) return false;
#endif
    return fs::symlink_status(path, error).type() == type && !error;
}

// Inspect every component before descending or creating the next one. Never follow a link, including Custom itself.
bool enter(fs::path& folder, std::string_view name, bool create, bool any_case = false) {
    fs::path child = folder / fs::u8path(name);
    std::error_code error;
    if (any_case && !fs::exists(child, error)) {
        const std::string wanted = folded(name);
        std::string first;
        for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
            const std::string found = last_name(it->path());
            if (folded(found) == wanted && (first.empty() || found < first)) first = found;
        }
        if (first.empty()) return false;
        child = folder / fs::u8path(first);
    }
    if (create) fs::create_directory(child, error);
    if (!ordinary(child, fs::file_type::directory)) return false;
    folder = std::move(child);
    return true;
}

fs::path parent_of(const Files& files) {
    const fs::path parent = fs::u8path(files.save_folder()).parent_path();
    return parent.empty() ? fs::path(".") : parent;
}

std::vector<fs::path> places(const Files& files, const Folder& folder, bool scan) {
    std::vector<fs::path> result;
    const fs::path parent = parent_of(files);
    for (int i = 0; i < (folder.numbered ? 3 : 1); i++) {
        const bool legacy = i != 0, create = scan && !legacy && !files.is_sealed();
        fs::path path = i == 1 ? fs::u8path(files.save_folder()) : parent;
        if (i == 1 && !ordinary(path, fs::file_type::directory)) continue;
        if (!enter(path, legacy ? "data" : "Custom", create, legacy)) continue;
        if (!enter(path, folder.music ? "Music" : "Characters", create, legacy)) continue;
        if (!folder.slot.empty() && !enter(path, folder.slot, create && !folder.numbered && !folder.palette, legacy)) continue;
        if (folder.palette && !enter(path, "Pal", false, true)) continue;
        result.push_back(std::move(path));
    }
    return result;
}

}  // namespace

int Files::custom_mode() const {
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__) || defined(__IPHONEOS__)
    return 0;
#else
    if (save_folder_.empty()) return 0;
    return has_windows() ? 2 : 1;
#endif
}

bool Files::write_stream(const std::string& saves, std::string_view name, std::string_view text) {
    fs::path folder = fs::u8path(saves).parent_path();
    if (folder.empty()) folder = ".";
    if (!plain_name(name) || !enter(folder, "Custom", true) || !enter(folder, "OBS", true)) return false;
    const auto path = folder / fs::u8path(name);
    // FileWriter normally follows links. Both the final and temporary names have to stay here.
    const auto usable = [](const fs::path& file) {
        std::error_code error;
        return fs::symlink_status(file, error).type() == fs::file_type::not_found || ordinary(file, fs::file_type::regular);
    };
    if (!usable(path) || !usable(folder / fs::u8path(std::string(name) + ".new"))) return false;
    std::string error;
    return write_soon(path.u8string(), {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error);
}

bool Files::open_custom(bool stream) const {
    if (custom_mode() != 2) return false;
    fs::path folder = parent_of(*this);
    if (!enter(folder, "Custom", !is_sealed()) || (stream && !enter(folder, "OBS", false))) return false;
    std::error_code error;
    const std::string path = fs::absolute(folder, error).generic_u8string();
    if (error || path.empty()) return false;
    // SDL takes a URL, not a command line. In particular a # or a space is part of the name.
    std::string url = path.front() == '/' ? "file://" : "file:///";
    constexpr char kHex[] = "0123456789ABCDEF";
    for (const char letter : path) {
        const auto byte = static_cast<unsigned char>(letter);
        const bool alphanumeric = (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9');
        if (alphanumeric || letter == '/' || letter == ':' || letter == '-' || letter == '_' || letter == '.') url += letter;
        else url += '%', url += kHex[byte >> 4], url += kHex[byte & 15];
    }
    return SDL_OpenURL(url.c_str()) == 0;
}

std::vector<std::string> Files::list_custom(std::string_view folder) const {
    Folder wanted;
    if (!custom_mode() || !parse_folder(folder, wanted)) return {};
    std::vector<std::string> result;
    std::set<std::string> seen;
    for (const fs::path& path : places(*this, wanted, true)) {
        std::vector<std::pair<std::string, std::string>> names;
        std::error_code error;
        for (fs::directory_iterator it(path, error), end; !error && it != end; it.increment(error)) {
            const std::string name = last_name(it->path());
            if (wanted.accepts(name) && ordinary(it->path(), fs::file_type::regular)) names.emplace_back(folded(name), name);
        }
        // Sort each source separately. New copies take precedence over names from the two legacy folders.
        std::sort(names.begin(), names.end());
        for (auto& [key, name] : names) {
            if (!wanted.numbered || seen.insert(key).second) result.push_back(std::move(name));
        }
    }
    return result;
}

namespace {

bool read_player_file(const Files& files, std::string_view relative, std::vector<uint8_t>& out, size_t limit, size_t most) {
    out.clear();
    const size_t last = relative.rfind('/');
    Folder folder;
    if (!limit || !files.custom_mode() || last == relative.npos || !parse_folder(relative.substr(0, last), folder)) return false;
    const std::string_view name = relative.substr(last + 1);
    if (!folder.accepts(name)) return false;
    for (const fs::path& path : places(files, folder, false)) {
        const fs::path file = path / fs::u8path(name);
        if (!ordinary(file, fs::file_type::regular)) continue;
        FileReader reader;
        if (!reader.open(file.u8string()) || !reader.size() || reader.size() > most) return false;
        out.resize(std::min(limit, static_cast<size_t>(reader.size())));
        if (reader.read(0, out.data(), out.size())) return true;
        out.clear();
        return false;
    }
    return false;
}

}  // namespace

bool Files::read_custom(std::string_view relative, std::vector<uint8_t>& out, size_t limit) const {
    return read_player_file(*this, relative, out, limit, limit);
}

bool Files::read_custom_prefix(std::string_view relative, std::vector<uint8_t>& out, size_t limit) const {
    constexpr size_t kMost = 16 * 1024 * 1024;  // as in Mixer::kMusicLimit
    return read_player_file(*this, relative, out, limit, kMost);
}

bool Files::read_custom_sheet(std::string_view relative, Pixels& picture) const {
    constexpr size_t kLimit = 1024 * 1024;  // even without compression a sheet needs only 224 KiB of pixels
    Folder folder;
    std::vector<uint8_t> data;
    if (!parse_folder(relative.substr(0, relative.rfind('/')), folder) || folder.music || !read_custom(relative, data, kLimit)) return false;
    const Bytes file{data.data(), data.size()};
    int width = 0, height = 0;
    if (!read_png_size(file, width, height) || width != (folder.palette ? 4 : 128) || height != (folder.palette ? 15 : 448) || !read_png(file, picture)) return false;
    if (folder.palette) return true;
    // A perfectly valid blank PNG would leave the player invisible.
    for (size_t alpha = 3; alpha < picture.rgba.size(); alpha += 4) {
        if (picture.rgba[alpha]) return true;
    }
    return false;
}

}  // namespace beyond
