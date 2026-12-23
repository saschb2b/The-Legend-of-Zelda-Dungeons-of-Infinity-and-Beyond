#include "system/files.h"

#include <SDL.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <system_error>
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif
#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif

namespace beyond {

namespace {

namespace fs = std::filesystem;

fs::path real(const std::string& path) { return fs::u8path(path); }

bool is_file(const std::string& path) {
    std::error_code error;
    return fs::is_regular_file(real(path), error);
}

bool is_folder(const std::string& path) {
    std::error_code error;
    return fs::is_directory(real(path), error);
}

char small(char letter) { return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter + 32) : letter; }

std::string small(std::string_view text) {
    std::string result(text);
    for (char& letter : result) letter = small(letter);
    return result;
}

bool same(std::string_view a, std::string_view b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return small(x) == small(y); });
}

bool in_order(const std::string& a, const std::string& b) {
    const std::string small_a = small(a), small_b = small(b);
    return small_a != small_b ? small_a < small_b : a < b;
}

// The parts of a name between \ and /. False if it is empty or leads out of its folder.
bool split(std::string_view name, std::vector<std::string>& parts) {
    parts.clear();
    size_t begin = 0;
    while (begin <= name.size()) {
        const size_t end = std::min(name.find_first_of("/\\", begin), name.size());
        const std::string_view part = name.substr(begin, end - begin);
        begin = end + 1;
        if (part.empty() || part == ".") continue;
        if (part == ".." && parts.empty()) return false;
        if (part == "..") parts.pop_back();
        else if (part.back() == ':') return false;  // a drive of Windows
        else parts.emplace_back(part);
    }
    return true;
}

std::string join(const std::vector<std::string>& parts, char between) {
    std::string result;
    for (const std::string& part : parts) {
        if (!result.empty()) result += between;
        result += part;
    }
    return result;
}

// The names in a folder that `wanted` says yes to. It gets each name and whether that is a folder itself.
template <typename Wanted>
std::vector<std::string> names_in(const std::string& folder, Wanted wanted) {
    std::vector<std::string> names;
    std::error_code error;
    fs::directory_iterator entry(real(folder), error);
    while (!error && entry != fs::directory_iterator()) {
        const std::string name = entry->path().filename().u8string();
        std::error_code unknown;
        if (wanted(name, entry->is_directory(unknown))) names.push_back(name);
        entry.increment(error);
    }
    return names;
}

// Where something lies below `folder`, whatever the case of its letters. A name that is exactly the same goes first. From the
// first part on that does not exist, the names are as given and `complete` is false.
std::string find_below(const std::string& folder, const std::vector<std::string>& parts, bool& complete) {
    std::string path = folder;
    complete = true;
    for (const std::string& part : parts) {
        std::string next = path + "/" + part;
        std::error_code error;
        if (complete && !fs::exists(real(next), error)) {
            const std::vector<std::string> names = names_in(path, [&](const std::string& name, bool) { return same(name, part); });
            complete = !names.empty();
            if (complete) next = path + "/" + *std::min_element(names.begin(), names.end());
        }
        path = next;
    }
    return path;
}

bool fits(std::string_view name, std::string_view pattern) {
    size_t at = 0, in_pattern = 0;
    size_t star = pattern.npos, star_at = 0;  // where to go on when a * has to stand for one character more
    while (at < name.size()) {
        if (in_pattern < pattern.size() && pattern[in_pattern] == '*') {
            star = in_pattern++;
            star_at = at;
        } else if (in_pattern < pattern.size() && (pattern[in_pattern] == '?' || small(pattern[in_pattern]) == small(name[at]))) {
            at++;
            in_pattern++;
        } else if (star != pattern.npos) {
            in_pattern = star + 1;
            at = ++star_at;
        } else {
            return false;
        }
    }
    while (in_pattern < pattern.size() && pattern[in_pattern] == '*') in_pattern++;
    return in_pattern == pattern.size();
}

std::string last_error() { return std::error_code(errno, std::generic_category()).message(); }

#if defined(__EMSCRIPTEN__)
// The browser forgets files. So the save folder is a copy of a database, which has to be told of changes. Several changes in a
// row, like writing, deleting and renaming, are told together.
EM_JS(void, open_database, (const char* folder), {
    if (typeof indexedDB === "undefined") return;  // then the saves last until the page is closed
    const store = Module.beyondStore = {ready: false, timer: 0, busy: false, again: false};
    store.write = () => {
        clearTimeout(store.timer);
        store.timer = 0;
        store.again = store.busy;
        if (store.busy) return;
        store.busy = true;
        FS.syncfs(false, (error) => {
            if (error) console.error("The saves could not be stored: " + error);
            store.busy = false;
            if (store.again) store.write();
        });
    };
    FS.mount(IDBFS, {}, UTF8ToString(folder));
    FS.syncfs(true, (error) => {
        if (error) console.error("The saves could not be read: " + error);
        store.ready = true;
    });
    if (typeof document !== "undefined") {
        document.addEventListener("visibilitychange", () => {
            if (document.visibilityState === "hidden" && store.timer) store.write();
        });
    }
});
EM_JS(void, tell_database, (), {
    const store = Module.beyondStore;
    if (!store) return;
    clearTimeout(store.timer);
    store.timer = setTimeout(store.write, 300);
});
EM_JS(int, database_ready, (), { return !Module.beyondStore || Module.beyondStore.ready; });
#else
void tell_database() {}
#endif

}  // namespace

bool read_file(const std::string& path, std::vector<uint8_t>& contents) {
    contents.clear();
    if (is_folder(path)) return false;
    SDL_RWops* file = SDL_RWFromFile(path.c_str(), "rb");  // finds the assets of an Android app too
    if (!file) return false;
    const Sint64 size = SDL_RWsize(file);
    if (size > 0) contents.resize(static_cast<size_t>(size));
    size_t done = 0;
    while (done < contents.size()) {
        const size_t count = SDL_RWread(file, contents.data() + done, 1, contents.size() - done);
        if (count == 0) break;
        done += count;
    }
    SDL_RWclose(file);
    return size >= 0 && done == contents.size();
}

bool write_file(const std::string& path, Bytes contents, std::string& error) {
    // Where a link leads, so that the link stays.
    std::error_code unknown;
    fs::path target = real(path);
    if (fs::is_symlink(target, unknown)) {
        const fs::path linked = fs::canonical(target, unknown);
        if (!unknown) target = linked;
    }
    fs::path fresh = target;
    fresh += ".new";
#if defined(_WIN32)
    FILE* file = _wfopen(fresh.c_str(), L"wb");
#else
    FILE* file = fopen(fresh.c_str(), "wb");
#endif
    if (!file) {
        error = last_error();
        return false;
    }
    bool good = contents.size == 0 || fwrite(contents.data, 1, contents.size, file) == contents.size;
    good = good && fflush(file) == 0;
#if defined(_WIN32)
    good = good && _commit(_fileno(file)) == 0;
#else
    good = good && (fsync(fileno(file)) == 0 || errno == EINVAL);  // some file systems cannot do it
#endif
    if (!good) error = last_error();
    if (fclose(file) != 0 && good) {
        error = last_error();
        good = false;
    }
    if (good) {
        std::error_code problem;
        fs::rename(fresh, target, problem);
        if (problem) error = problem.message();
        good = !problem;
    }
    if (!good) fs::remove(fresh, unknown);
    return good;
}

std::string Files::default_save_folder() {
    char* path = SDL_GetPrefPath("", "beyond");
    std::string result = path ? path : "saves";
    SDL_free(path);
    return result;
}

bool Files::open(const std::string& game_folder, const std::string& save_folder, std::string& error) {
    const auto without_end = [](std::string path) {
        while (path.size() > 1 && (path.back() == '/' || path.back() == '\\')) path.pop_back();
        return path;
    };
    game_folder_ = without_end(game_folder);
    save_folder_ = without_end(save_folder);
    listed_.clear();
    std::vector<uint8_t> list;
    if (read_file(game_folder_ + "/beyond-files.txt", list)) {
        std::string_view rest(reinterpret_cast<const char*>(list.data()), list.size());
        std::vector<std::string> parts;
        while (!rest.empty()) {
            const std::string_view line = rest.substr(0, rest.find_first_of("\r\n"));
            if (split(line, parts) && !parts.empty()) listed_.push_back(join(parts, '/'));
            rest.remove_prefix(std::min(line.size() + 1, rest.size()));
        }
    } else if (!is_folder(game_folder_)) {
        error = "there is no folder " + game_folder_;
        return false;
    }
    std::error_code problem;
    fs::create_directories(real(save_folder_), problem);
    if (!is_folder(save_folder_)) {
        error = "the save folder " + save_folder_ + " cannot be made" + (problem ? ": " + problem.message() : "");
        return false;
    }
#if defined(__EMSCRIPTEN__)
    open_database(save_folder_.c_str());
#endif
    return true;
}

bool Files::ready() const {
#if defined(__EMSCRIPTEN__)
    return database_ready();
#else
    return true;
#endif
}

void Files::set_stand_in(std::string_view name, std::string contents) {
    std::vector<std::string> parts;
    if (split(name, parts)) stand_ins_.emplace_back(join(parts, '/'), std::move(contents));
}

const std::string* Files::stand_in(std::string_view name) const {
    std::vector<std::string> parts;
    if (stand_ins_.empty() || !split(name, parts)) return nullptr;
    const std::string wanted = join(parts, '/');
    for (const auto& [replaced, contents] : stand_ins_) {
        if (same(replaced, wanted)) return &contents;
    }
    return nullptr;
}

// The real path of a file or folder in one of the two folders. Empty if there is none.
std::string Files::find_path(std::string_view name, bool folder) const {
    std::vector<std::string> parts;
    if (!split(name, parts) || (parts.empty() && !folder)) return {};
    bool complete = false;
    std::string path = find_below(save_folder_, parts, complete);
    if (complete && (folder ? is_folder(path) : is_file(path))) return path;
    if (!listed_.empty()) {
        const std::string wanted = join(parts, '/');
        for (const std::string& listed : listed_) {
            if (!folder) {
                if (same(listed, wanted)) return game_folder_ + "/" + listed;
                continue;
            }
            // A folder is on the list if something in it is.
            const std::string beginning = listed.substr(0, wanted.size());
            if (wanted.empty() || (same(beginning, wanted) && listed[wanted.size()] == '/')) return game_folder_ + "/" + beginning;
        }
        return {};
    }
    path = find_below(game_folder_, parts, complete);
    return complete && (folder ? is_folder(path) : is_file(path)) ? path : std::string();
}

// The real path for writing. Empty if the name cannot be used.
std::string Files::save_path(std::string_view name, std::string& error) const {
    std::vector<std::string> parts;
    if (!split(name, parts) || parts.empty()) {
        error = "\"" + std::string(name) + "\" is not a name in the save folder";
        return {};
    }
    bool complete = false;
    return find_below(save_folder_, parts, complete);
}

bool Files::exists(std::string_view name) const { return stand_in(name) || !find_path(name, false).empty(); }

bool Files::folder_exists(std::string_view name) const { return !find_path(name, true).empty(); }

bool Files::read(std::string_view name, std::vector<uint8_t>& contents) const {
    if (const std::string* text = stand_in(name)) {
        contents.assign(text->begin(), text->end());
        return true;
    }
    contents.clear();
    const std::string path = find_path(name, false);
    return !path.empty() && read_file(path, contents);
}

bool Files::write(std::string_view name, Bytes contents, std::string& error) {
    const std::string path = save_path(name, error);
    if (path.empty()) return false;
    std::error_code problem;
    fs::create_directories(real(path).parent_path(), problem);  // if it fails, writing fails too and says why
    if (!write_file(path, contents, error)) return false;
    tell_database();
    return true;
}

bool Files::copy(std::string_view from, std::string_view to, std::string& error) {
    std::vector<uint8_t> contents;
    if (!read(from, contents)) {
        error = "\"" + std::string(from) + "\" cannot be read";
        return false;
    }
    return write(to, {contents.data(), contents.size()}, error);
}

bool Files::rename(std::string_view from, std::string_view to, std::string& error) {
    const std::string old_path = save_path(from, error), new_path = save_path(to, error);
    if (old_path.empty() || new_path.empty()) return false;
    std::error_code problem;
    fs::create_directories(real(new_path).parent_path(), problem);
    fs::rename(real(old_path), real(new_path), problem);
    if (problem) {
        error = problem.message();
        return false;
    }
    tell_database();
    return true;
}

bool Files::remove(std::string_view name, std::string& error) {
    const std::string path = save_path(name, error);
    if (path.empty()) return false;
    std::error_code problem;
    if (!is_file(path) || !fs::remove(real(path), problem)) {
        error = problem ? problem.message() : "\"" + std::string(name) + "\" is not a file in the save folder";
        return false;
    }
    tell_database();
    return true;
}

bool Files::make_folder(std::string_view name, std::string& error) {
    const std::string path = save_path(name, error);
    if (path.empty()) return false;
    std::error_code problem;
    fs::create_directories(real(path), problem);
    if (!is_folder(path)) {
        error = problem.message();
        return false;
    }
    tell_database();
    return true;
}

std::vector<std::string> Files::find(std::string_view pattern, bool folders) const {
    const size_t cut = pattern.find_last_of("/\\");
    const std::string_view folder = cut == pattern.npos ? std::string_view() : pattern.substr(0, cut);
    const std::string_view wanted = cut == pattern.npos ? pattern : pattern.substr(cut + 1);
    std::vector<std::string> parts, names;
    if (!split(folder, parts)) return names;
    const auto add_from = [&](const std::string& root) {
        bool complete = false;
        const std::string path = find_below(root, parts, complete);
        if (!complete) return;
        const std::vector<std::string> found = names_in(path, [&](const std::string& name, bool is_a_folder) {
            return (folders || !is_a_folder) && fits(name, wanted);
        });
        names.insert(names.end(), found.begin(), found.end());
    };
    add_from(save_folder_);
    if (listed_.empty()) {
        add_from(game_folder_);
    } else {
        const std::string beginning = parts.empty() ? std::string() : join(parts, '/') + "/";
        for (const std::string& listed : listed_) {
            if (!same(std::string_view(listed).substr(0, beginning.size()), beginning)) continue;
            const std::string rest = listed.substr(beginning.size());
            const size_t end = rest.find('/');
            const std::string name = rest.substr(0, end);
            if ((folders || end == rest.npos) && fits(name, wanted)) names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end(), in_order);
    names.erase(std::unique(names.begin(), names.end(), [](const auto& a, const auto& b) { return same(a, b); }), names.end());
    return names;
}

}  // namespace beyond
