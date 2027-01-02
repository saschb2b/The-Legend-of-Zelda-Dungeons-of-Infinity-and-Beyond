#include "system/files.h"

#include <SDL.h>

#include <algorithm>
#include <cstring>
#include <deque>
#include <filesystem>
#include <memory>
#include <system_error>
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

#include "core/log.h"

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

// The file with the players and their adventures, and what the game makes of it on the way: Users, Users_Temp, Users_Unreadable
bool is_of_players(const std::string& path) {
    constexpr std::string_view kPlayers = "users";
    return same(std::string_view(path).substr(path.rfind('/') + 1).substr(0, kPlayers.size()), kPlayers);
}

bool make_folder_of(const std::string& path, std::string& error) { return make_folder(path.substr(0, path.rfind('/')), error); }

// What cannot be read may still be good. So it makes place under the name that the game gives to one that is damaged (oMenu), and nobody writes over it.
bool set_aside(const std::string& path, std::string& error) {
    const std::string name = path + "_Unreadable";
    std::string place = name;
    std::error_code unknown;
    for (int i = 2; fs::exists(real(place), unknown); i++) place = name + "_" + std::to_string(i);
    log_line("%s cannot be read, so it is called %s now", path.substr(path.rfind('/') + 1).c_str(), place.substr(place.rfind('/') + 1).c_str());
    return rename_file(path, place, error);
}

// The names in a folder that `wanted` says yes to. It gets each name and whether that is a folder itself.
template <typename Wanted>
std::vector<std::string> names_in(const std::string& folder, Wanted wanted) {
    std::vector<std::string> names;
    std::error_code error;
    fs::directory_iterator entry(real(folder), error);
    while (!error && entry != fs::directory_iterator()) {
        const std::string name = last_name(entry->path());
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

#if defined(__EMSCRIPTEN__)
// The browser forgets files. So the save folder is a copy of a database, which has to be told of changes. Several changes in a
// row, like writing, deleting and renaming, are told together.
EM_JS(void, open_database, (const char* folder), {
    if (typeof indexedDB === "undefined") return;  // then the saves last until the page is closed
    const most = 3;                       // tries, until the game hears that it does not work
    const pause = 600, longest = 8000;    // milliseconds
    const store = Module.beyondStore = {ready: false, read: false, timer: 0, busy: false, again: false, trouble: 0, tries: 0};
    // Once from the database into the folder or back, and one answer in any case. A browser may close the database behind our back, as Safari does with a page
    // that has rested for long. The library keeps that dead connection for ever: it fails, or stops in the middle without a word. So every failure takes the
    // connection away, and the next try opens another one.
    const bring = (back, done) => {
        let limit = 0;
        const answer = (error) => {
            if (!limit) return;
            clearTimeout(limit);
            limit = 0;
            if (error) IDBFS.quit();
            store.tries = error ? store.tries + 1 : 0;
            done(error);
        };
        limit = setTimeout(() => answer(new Error("the browser does not answer")), longest);
        try {
            FS.syncfs(back, answer);
        } catch (error) {
            answer(error);
        }
    };
    store.write = () => {
        clearTimeout(store.timer);
        store.timer = 0;
        if (!store.read) return;  // Of what is there we have a part or nothing, and that would take its place.
        store.again = store.busy;
        if (store.busy) return;
        store.busy = true;
        bring(false, (error) => {
            if (error) console.error("The saves could not be stored: " + error);
            const full = error && error.name === "QuotaExceededError";
            if (!error || full || store.tries >= most) store.trouble = !error ? 0 : full ? 1 : 2;
            store.busy = false;
            if (store.again) store.write();
            else if (error && store.tries < most) store.timer = setTimeout(store.write, pause);
        });
    };
    const read = () => bring(true, (error) => {
        if (error) console.error("The saves could not be read: " + error);
        if (error && store.tries < most) return setTimeout(read, pause * store.tries);
        store.read = !error;
        store.trouble = error ? 2 : 0;
        store.ready = true;
    });
    FS.mount(IDBFS, {}, UTF8ToString(folder));
    read();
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
EM_JS(int, database_trouble, (), {  // like Files::Trouble. Only node, which runs the tests, has no page and real files
    return Module.beyondStore ? Module.beyondStore.trouble : typeof document === "undefined" ? 0 : 2;
});
EM_JS(int, store_now, (), {
    const store = Module.beyondStore;
    if (store && store.timer) store.write();
    return !store || !store.busy;
});
#else
void tell_database() {}
int database_trouble() { return 0; }
#endif

}  // namespace

Files::Files() = default;

Files::~Files() {
    std::string error;
    settle(error);
#if defined(__3DS__)
    stop_async();
#endif
}

#if defined(__3DS__)
namespace {

constexpr size_t kMaxSaveDirEntries = 256;
constexpr size_t kMaxCacheFile = 64 * 1024;
constexpr size_t kMaxCacheTotal = 256 * 1024;
constexpr size_t kMaxAsyncFile = 64 * 1024;
constexpr size_t kMaxAsyncQueue = 8;
constexpr size_t kMaxAsyncQueueBytes = 128 * 1024;

bool is_quiet_settings(std::string_view name) { return same(name, "nova-menu.ini") || same(name, "options.ini"); }

}  // namespace

struct Files::AsyncWriter {
    struct Order {
        std::string path;
        std::string name;
        std::vector<uint8_t> contents;
        uint64_t generation = 0;
    };
    struct Done {
        std::string path;
        std::string name;
        std::vector<uint8_t> contents;
        uint64_t generation = 0;
        bool ok = false;
        std::string reason;
    };

    SDL_mutex* const lock = SDL_CreateMutex();
    SDL_cond* const news = SDL_CreateCond();
    std::deque<Order> orders;  // front is being written; entries after it may coalesce by path
    size_t queued_bytes = 0;
    std::vector<Done> done;
    bool ends = false;
    SDL_Thread* thread = nullptr;

    ~AsyncWriter() {
        if (news) SDL_DestroyCond(news);
        if (lock) SDL_DestroyMutex(lock);
    }

    static int run(void* argument) {
        SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
        AsyncWriter& writer = *static_cast<AsyncWriter*>(argument);
        SDL_LockMutex(writer.lock);
        for (;;) {
            while (writer.orders.empty() && !writer.ends) SDL_CondWait(writer.news, writer.lock);
            if (writer.orders.empty()) {
                SDL_UnlockMutex(writer.lock);
                return 0;
            }
            const Order order = writer.orders.front();
            SDL_UnlockMutex(writer.lock);
            std::string reason;
            const bool ok = write_soon(order.path, {order.contents.data(), order.contents.size()}, reason);
            SDL_LockMutex(writer.lock);
            writer.queued_bytes -= order.contents.size();
            writer.orders.pop_front();
            writer.done.push_back({order.path, order.name, order.contents, order.generation, ok, std::move(reason)});
            SDL_CondBroadcast(writer.news);
        }
    }
};

bool Files::is_top_save(const std::string& path, std::string_view& name) const {
    if (path.size() <= save_folder_.size() + 1 || path.compare(0, save_folder_.size(), save_folder_) != 0 || path[save_folder_.size()] != '/') {
        return false;
    }
    const std::string_view rest(path.data() + save_folder_.size() + 1, path.size() - save_folder_.size() - 1);
    if (rest.find('/') != std::string_view::npos) return false;
    name = rest;
    return true;
}

Files::SaveEntry* Files::find_save_entry(std::string_view name) const {
    SaveEntry* best = nullptr;
    for (SaveEntry& entry : save_dir_) {
        if (entry.name == name) return &entry;
        if (same(entry.name, name) && (!best || entry.name < best->name)) best = &entry;
    }
    return best;
}

const Files::PendingAsync* Files::find_pending_async(std::string_view name) const {
    for (const PendingAsync& item : pending_async_) {
        if (same(item.name, name)) return &item;
    }
    return nullptr;
}

void Files::drop_save_dir_cache() const {
    save_dir_.clear();
    cache_bytes_ = 0;
    save_dir_known_ = false;
}

void Files::note_save_file(std::string_view name) const {
    if (!save_dir_known_ || name.empty()) return;
    if (SaveEntry* entry = find_save_entry(name)) {
        entry->is_dir = false;
        entry->external = false;
        if (entry->cached) {
            cache_bytes_ -= entry->contents.size();
            entry->cached = false;
            entry->contents.clear();
        }
        return;
    }
    if (save_dir_.size() >= kMaxSaveDirEntries) {
        drop_save_dir_cache();
        return;
    }
    save_dir_.push_back({std::string(name), false, false, false, {}});
}

void Files::cache_save_entry(std::string_view name, const std::vector<uint8_t>& contents) const {
    if (!save_dir_known_ || name.empty()) return;
    SaveEntry* entry = find_save_entry(name);
    if (!entry) {
        if (save_dir_.size() >= kMaxSaveDirEntries) {
            drop_save_dir_cache();
            return;
        }
        entry = &save_dir_.emplace_back(SaveEntry{std::string(name), false, false, false, {}});
    }
    entry->is_dir = false;
    entry->external = false;
    if (entry->cached) {
        cache_bytes_ -= entry->contents.size();
        entry->cached = false;
        entry->contents.clear();
    }
    if (contents.size() > kMaxCacheFile) return;
    for (SaveEntry& other : save_dir_) {
        if (cache_bytes_ + contents.size() <= kMaxCacheTotal) break;
        if (&other == entry || !other.cached) continue;
        cache_bytes_ -= other.contents.size();
        other.cached = false;
        other.contents.clear();
    }
    if (cache_bytes_ + contents.size() > kMaxCacheTotal) return;
    entry->cached = true;
    entry->contents = contents;
    cache_bytes_ += entry->contents.size();
}

void Files::invalidate_save_cache(std::string_view name) const {
    if (!save_dir_known_ || name.empty()) return;
    if (SaveEntry* entry = find_save_entry(name)) {
        if (entry->cached) {
            cache_bytes_ -= entry->contents.size();
            entry->cached = false;
            entry->contents.clear();
        }
    }
}

void Files::note_save_dir(std::string_view name) {
    if (!save_dir_known_ || name.empty()) return;
    if (SaveEntry* entry = find_save_entry(name)) {
        entry->is_dir = true;
        entry->external = false;
        if (entry->cached) {
            cache_bytes_ -= entry->contents.size();
            entry->cached = false;
            entry->contents.clear();
        }
        return;
    }
    if (save_dir_.size() >= kMaxSaveDirEntries) {
        drop_save_dir_cache();
        return;
    }
    save_dir_.push_back({std::string(name), true, false, false, {}});
}

void Files::erase_save_entry(std::string_view name) {
    if (!save_dir_known_) return;
    for (const SaveEntry& entry : save_dir_) {
        if (same(entry.name, name) && entry.cached) cache_bytes_ -= entry.contents.size();
    }
    save_dir_.erase(std::remove_if(save_dir_.begin(), save_dir_.end(), [&](const SaveEntry& entry) { return same(entry.name, name); }), save_dir_.end());
}

bool Files::can_defer_quiet() const {
    if (!save_dir_known_ || changes_.empty()) return false;
    for (const Change& one : changes_) {
        std::string_view top;
        if (one.is_gone || is_of_players(one.path) || !is_top_save(one.path, top) || !is_quiet_settings(top) || is_unread(one.path) ||
            one.contents.size() > kMaxAsyncFile) {
            return false;
        }
    }
    return true;
}

bool Files::ensure_writer() {
    if (!allow_async_thread_) return false;
    if (writer_ && writer_->thread) return true;
    writer_ = std::make_unique<AsyncWriter>();
    if (!writer_->lock || !writer_->news) {
        writer_.reset();
        return false;
    }
    constexpr size_t kStack = 64 * 1024;
    writer_->thread = SDL_CreateThreadWithStackSize(AsyncWriter::run, "save files", kStack, writer_.get());
    if (!writer_->thread) {
        writer_.reset();
        return false;
    }
    return true;
}

bool Files::reap_async(std::string& error) {
    if (!writer_) return true;
    std::vector<AsyncWriter::Done> finished;
    SDL_LockMutex(writer_->lock);
    finished.swap(writer_->done);
    SDL_UnlockMutex(writer_->lock);
    std::string problems;
    for (AsyncWriter::Done& item : finished) {
        const auto found = std::find_if(pending_async_.begin(), pending_async_.end(), [&](const PendingAsync& p) { return same(p.name, item.name); });
        const bool is_latest = found != pending_async_.end() && found->generation == item.generation;
        if (item.ok) {
            if (!is_of_players(item.path)) cache_save_entry(item.name, item.contents);
            if (is_latest) pending_async_.erase(found);
        } else {
            invalidate_save_cache(item.name);
            problems += (problems.empty() ? "" : ", ") + item.name + ": " + item.reason;
            if (is_latest) {
                if (!find_change(item.path)) changes_.push_back({std::move(item.path), false, std::move(item.contents)});
                pending_async_.erase(found);
            }
        }
    }
    if (!problems.empty()) {
        if (!error.empty()) error += ", ";
        error += problems;
        return false;
    }
    return true;
}

void Files::flush_async() const {
    if (!writer_ || !writer_->thread) return;
    SDL_LockMutex(writer_->lock);
    while (!writer_->orders.empty()) SDL_CondWait(writer_->news, writer_->lock);
    SDL_UnlockMutex(writer_->lock);
}

void Files::stop_async() {
    if (!writer_) return;
    if (writer_->thread) {
        SDL_LockMutex(writer_->lock);
        writer_->ends = true;
        SDL_CondBroadcast(writer_->news);
        SDL_UnlockMutex(writer_->lock);
        SDL_WaitThread(writer_->thread, nullptr);
    }
    writer_.reset();
    pending_async_.clear();
}
#endif

void Files::note_external(std::string_view name) {
#if defined(__3DS__)
    if (!save_dir_known_ || name.empty() || name.find_first_of("/\\") != std::string_view::npos) return;
    if (SaveEntry* entry = find_save_entry(name)) {
        entry->is_dir = false;
        entry->external = true;
        if (entry->cached) {
            cache_bytes_ -= entry->contents.size();
            entry->cached = false;
            entry->contents.clear();
        }
        return;
    }
    if (save_dir_.size() >= kMaxSaveDirEntries) {
        drop_save_dir_cache();
        return;
    }
    save_dir_.push_back({std::string(name), false, false, true, {}});
#else
    (void)name;
#endif
}

bool Files::settle_quiet(std::string& error) {
#if defined(__3DS__)
    std::string async_error;
    const bool reaped_ok = reap_async(async_error);
    if (!is_new_) {
        if (!reaped_ok) {
            error = async_error;
            return false;
        }
        return true;
    }
    if (!reaped_ok || !can_defer_quiet()) return settle(error);
    std::vector<size_t> send_indices;
    send_indices.reserve(changes_.size());
    for (size_t idx = 0; idx < changes_.size(); ++idx) {
        const Change& one = changes_[idx];
        std::string_view top;
        is_top_save(one.path, top);
        if (const PendingAsync* pending = find_pending_async(top)) {
            if (pending->contents == one.contents) continue;
        } else if (const SaveEntry* existing = find_save_entry(top)) {
            if (!existing->is_dir && existing->cached && existing->contents == one.contents) continue;
        }
        send_indices.push_back(idx);
    }
    if (send_indices.empty()) {
        is_new_ = false;
        changes_.clear();
        return true;
    }
    if (!ensure_writer()) return settle(error);
    SDL_LockMutex(writer_->lock);
    size_t projected_count = writer_->orders.size();
    size_t projected_bytes = writer_->queued_bytes;
    for (const size_t idx : send_indices) {
        const Change& one = changes_[idx];
        bool coalesces = false;
        for (size_t i = 1; i < writer_->orders.size(); ++i) {
            if (same(writer_->orders[i].path, one.path)) {
                projected_bytes = projected_bytes - writer_->orders[i].contents.size() + one.contents.size();
                coalesces = true;
                break;
            }
        }
        if (!coalesces) {
            ++projected_count;
            projected_bytes += one.contents.size();
        }
    }
    if (projected_count > kMaxAsyncQueue || projected_bytes > kMaxAsyncQueueBytes) {
        SDL_UnlockMutex(writer_->lock);
        return settle(error);
    }
    for (const size_t idx : send_indices) {
        Change& one = changes_[idx];
        std::string_view top;
        is_top_save(one.path, top);
        std::string name(top);
        const uint64_t generation = ++async_gen_;
        auto found = std::find_if(pending_async_.begin(), pending_async_.end(), [&](const PendingAsync& p) { return same(p.name, name); });
        if (found != pending_async_.end()) {
            found->path = one.path;
            found->contents = one.contents;
            found->generation = generation;
        } else {
            pending_async_.push_back({name, one.path, one.contents, generation});
        }
        bool updated = false;
        for (size_t i = 1; i < writer_->orders.size(); ++i) {
            if (same(writer_->orders[i].path, one.path)) {
                writer_->queued_bytes = writer_->queued_bytes - writer_->orders[i].contents.size() + one.contents.size();
                writer_->orders[i].path = std::move(one.path);
                writer_->orders[i].name = std::move(name);
                writer_->orders[i].contents = std::move(one.contents);
                writer_->orders[i].generation = generation;
                updated = true;
                break;
            }
        }
        if (!updated) {
            writer_->queued_bytes += one.contents.size();
            writer_->orders.push_back({std::move(one.path), std::move(name), std::move(one.contents), generation});
        }
    }
    SDL_CondBroadcast(writer_->news);
    SDL_UnlockMutex(writer_->lock);
    is_new_ = false;
    changes_.clear();
    return true;
#else
    return settle(error);
#endif
}

bool Files::open(const std::string& game_folder, const std::string& save_folder, std::string& error) {
#if defined(__3DS__)
    stop_async();
    drop_save_dir_cache();
    async_gen_ = 0;
#endif
    const auto without_end = [](std::string path) {
        while (path.size() > 1 && (path.back() == '/' || path.back() == '\\')) path.pop_back();
        return path;
    };
    game_folder_ = without_end(game_folder);
    save_folder_ = without_end(save_folder);
    sounds_only_ = false;
    listed_.clear();
    added_.clear();
    std::vector<uint8_t> list;
    looks_ = !read_file(game_folder_ + "/beyond-files.txt", list);
    std::string_view rest(reinterpret_cast<const char*>(list.data()), list.size());
    std::vector<std::string> parts;
    while (!rest.empty()) {
        const std::string_view line = rest.substr(0, rest.find_first_of("\r\n"));
        if (split(line, parts) && !parts.empty()) listed_.push_back({join(parts, '/')});
        rest.remove_prefix(std::min(line.size() + 1, rest.size()));
    }
    if (looks_ && !is_folder(game_folder_)) {
        error = "there is no folder " + game_folder_;
        return false;
    }
    const auto package = std::make_shared<FileReader>();
    const std::string path = game_folder_ + "/" + kPackage;
    if (package->open(path) && !add_package(package->size(), [package](uint64_t at, uint8_t* to, size_t count) {
            return package->read(at, to, count);
        }, error)) {
        error = path + " cannot be used: " + error;
        return false;
    }
    if (!beyond::make_folder(save_folder_, error)) {
        error = "the save folder " + save_folder_ + " cannot be made: " + error;
        return false;
    }
    // A memory card may put one file in the place of another in steps, and the power goes between them. The new players are whole by then.
    const std::string players = save_folder_ + "/" + kPlayers;
    std::error_code unknown;
    if (!fs::exists(fs::u8path(players), unknown)) rename_file(players + ".new", players, error);
    error.clear();
#if defined(__3DS__)
    {
        std::error_code scan;
        fs::directory_iterator entry(real(save_folder_), scan);
        bool fits_limit = true;
        while (!scan && entry != fs::directory_iterator()) {
            if (save_dir_.size() >= kMaxSaveDirEntries) {
                fits_limit = false;
                break;
            }
            std::error_code kind;
            save_dir_.push_back({last_name(entry->path()), entry->is_directory(kind), false, false, {}});
            entry.increment(scan);
        }
        save_dir_known_ = !scan && fits_limit;
        if (!save_dir_known_) drop_save_dir_cache();
    }
#endif
#if defined(__EMSCRIPTEN__)
    open_database(save_folder_.c_str());
#endif
    return true;
}

bool Files::add_package(uint64_t size, Archive::Read read, std::string& error) {
    constexpr std::string_view kGame = "assets/";  // beside it lie parts of the player for the devices that the author had in mind
    listed_.erase(std::remove_if(listed_.begin(), listed_.end(), [](const Listed& listed) { return listed.entry >= 0; }), listed_.end());
    if (!package_.open(size, std::move(read), error)) return false;
    const std::vector<ArchiveEntry>& entries = package_.entries();
    for (size_t i = 0; i < entries.size(); i++) {
        const std::string_view name = entries[i].name;
        if (name.size() > kGame.size() && name.substr(0, kGame.size()) == kGame) {
            listed_.push_back({std::string(name.substr(kGame.size())), static_cast<int>(i)});
        }
    }
    return true;
}

bool Files::set_added(Bytes pack, const std::vector<std::string>& names, std::string& error) {
    added_.clear();
    if (names.empty()) return true;
    if (!pack_.open(pack, error)) return false;
    for (const std::string& name : names) {
        const ArchiveEntry* const entry = pack_.find(name);
        if (!entry) {
            error = "there is no file " + name + " in the pack";
            return false;
        }
        added_.push_back({name, static_cast<int>(entry - pack_.entries().data())});
    }
    return true;
}

bool Files::set_added(uint64_t size, Archive::Read read, const std::vector<std::string>& names, std::string& error) {
    added_.clear();
    if (names.empty()) return true;
    if (!pack_.open(size, std::move(read), error)) return false;
    for (const std::string& name : names) {
        const ArchiveEntry* const entry = pack_.find(name);
        if (!entry) {
            error = "there is no file " + name + " in the pack";
            return false;
        }
        added_.push_back({name, static_cast<int>(entry - pack_.entries().data())});
    }
    return true;
}

bool Files::read_level(std::string_view name, std::vector<uint8_t>& contents, std::string& error) const {
    contents.clear();
    std::vector<std::string> parts;
    if (added_.empty() || !split(name, parts)) return true;
    const ArchiveEntry* const entry = pack_.find("levels/" + small(join(parts, '/')));
    if (!entry) return true;
    if (!pack_.read(*entry, contents, error)) return false;
    if (!contents.empty()) return true;
    error = "empty level file";
    return false;
}

bool Files::all_stored() {
#if defined(__EMSCRIPTEN__)
    return store_now();
#else
    return true;
#endif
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

Files::Place Files::find_file(std::string_view name) const {
    std::vector<std::string> parts;
    if (!split(name, parts) || parts.empty()) return {};
    bool complete = false;
    std::string path;
#if defined(__3DS__)
    if (save_dir_known_) {
        if (parts.size() == 1) {
            const SaveEntry* const entry = find_save_entry(parts[0]);
            const PendingAsync* const pending = find_pending_async(parts[0]);
            path = save_folder_ + "/" + (entry ? entry->name : pending ? pending->name : parts[0]);
            const Change* const change = find_change(path);
            if (change && !change->is_gone) return {path, nullptr, nullptr, &change->contents};
            if (!change && pending) return {path, nullptr, nullptr, &pending->contents};
            if (!change && entry && !entry->is_dir) {
                if (entry->external) {
                    if (is_file(path)) return {path};
                } else {
                    if (entry->cached) return {path, nullptr, nullptr, &entry->contents};
                    return {path};
                }
            }
            if (!change && are_players(path)) return {path, nullptr, nullptr, &players_};
        } else {
            const SaveEntry* const top = find_save_entry(parts[0]);
            if (top && top->is_dir) {
                path = find_below(save_folder_, parts, complete);
                const Change* const change = find_change(path);
                if (change && !change->is_gone) return {path, nullptr, nullptr, &change->contents};
                if (!change && complete && is_file(path)) return {path};
            } else {
                path = save_folder_ + "/" + join(parts, '/');
                const Change* const change = find_change(path);
                if (change && !change->is_gone) return {path, nullptr, nullptr, &change->contents};
            }
        }
    } else
#endif
    {
        path = find_below(save_folder_, parts, complete);
        const Change* const change = find_change(path);
        if (change && !change->is_gone) return {path, nullptr, nullptr, &change->contents};
#if defined(__3DS__)
        if (!change && parts.size() == 1) {
            if (const PendingAsync* pending = find_pending_async(parts[0])) return {pending->path, nullptr, nullptr, &pending->contents};
        }
#endif
        if (!change && complete && is_file(path)) return {path};
        if (!change && are_players(path)) return {path, nullptr, nullptr, &players_};
    }
    const std::string wanted = join(parts, '/');
    const auto in = [&](const Archive& archive, const std::vector<Listed>& list) -> Place {
        for (const Listed& listed : list) {
            if (!same(listed.name, wanted)) continue;
            if (listed.entry < 0) return {game_folder_ + "/" + listed.name};
            return {{}, &archive, &archive.entries()[static_cast<size_t>(listed.entry)]};
        }
        return {};
    };
    if (Place added = in(pack_, added_); added.found()) return added;
    if (sounds_only_ && !same(wanted, "audiogroup1.dat") && !same(wanted, "audiogroup2.dat")) return {};
    if (looks_) path = find_below(game_folder_, parts, complete);
    if (looks_ && complete && is_file(path)) return {path};
    return in(package_, listed_);
}

const Files::Change* Files::find_change(const std::string& path) const {
    const auto found = std::find_if(changes_.begin(), changes_.end(), [&](const Change& one) { return same(one.path, path); });
    return found == changes_.end() ? nullptr : &*found;
}

// The one of this file. A new one if there is none.
Files::Change& Files::change_of(const std::string& path) {
    is_new_ = true;
    const auto found = std::find_if(changes_.begin(), changes_.end(), [&](const Change& one) { return same(one.path, path); });
    if (found != changes_.end()) return *found;
    Change& fresh = changes_.emplace_back();
    fresh.path = path;
    return fresh;
}

// Whether the game has a file at this path of the save folder.
bool Files::is_there(const std::string& path) const {
    const Change* const change = find_change(path);
    if (change) return !change->is_gone;
#if defined(__3DS__)
    std::string_view top;
    if (is_top_save(path, top)) {
        if (find_pending_async(top)) return true;
        if (save_dir_known_) {
            const SaveEntry* const entry = find_save_entry(top);
            if (entry && entry->external) return is_file(path) || are_players(path);
            return (entry && !entry->is_dir) || are_players(path);
        }
    }
#endif
    return is_file(path) || are_players(path);
}

// Whether that is the file whose contents we remember
bool Files::are_players(const std::string& path) const { return !players_.empty() && same(path, save_folder_ + "/" + kPlayers); }

bool Files::is_unread(const std::string& path) const { return std::find(unread_.begin(), unread_.end(), path) != unread_.end(); }

// Another program may hold a file for a moment, one that looks for viruses or brings files into a cloud. Whoever took such a file for a missing or a damaged
// one would lose what is in it. But nobody waits for the same one twice.
bool Files::read_patiently(const std::string& path, std::vector<uint8_t>& contents) const {
    constexpr int kTries = 20;
    constexpr Uint32 kPause = 25;  // milliseconds
    const bool is_known = is_unread(path);
    bool is_read = read_file(path, contents);
    for (int i = 0; !is_read && !is_known && i < kTries && is_file(path); i++) {
        SDL_Delay(kPause);
        is_read = read_file(path, contents);
    }
    if (is_read && is_known) unread_.erase(std::find(unread_.begin(), unread_.end(), path));
    if (!is_read && !is_known && is_file(path)) {
        unread_.push_back(path);
        log_line("%s is there, but nobody can read it", path.substr(path.rfind('/') + 1).c_str());
    }
    return is_read;
}

// The real path for writing. Empty if the name cannot be used.
std::string Files::save_path(std::string_view name, std::string& error) const {
    std::vector<std::string> parts;
    if (!split(name, parts) || parts.empty()) {
        error = "\"" + std::string(name) + "\" is not a name in the save folder";
        return {};
    }
#if defined(__3DS__)
    if (save_dir_known_ && parts.size() == 1) {
        if (const SaveEntry* entry = find_save_entry(parts[0])) return save_folder_ + "/" + entry->name;
        if (const PendingAsync* pending = find_pending_async(parts[0])) return save_folder_ + "/" + pending->name;
        return save_folder_ + "/" + parts[0];
    }
#endif
    bool complete = false;
    return find_below(save_folder_, parts, complete);
}

bool Files::exists(std::string_view name) const { return stand_in(name) || find_file(name).found(); }

bool Files::folder_exists(std::string_view name) const {
    std::vector<std::string> parts;
    if (!split(name, parts)) return false;
    bool complete = false;
#if defined(__3DS__)
    if (save_dir_known_ && parts.size() == 1) {
        const SaveEntry* const entry = find_save_entry(parts[0]);
        if (entry && entry->is_dir) return true;
    } else if (save_dir_known_ && parts.empty()) {
        return true;
    } else if (!save_dir_known_ || (find_save_entry(parts[0]) && find_save_entry(parts[0])->is_dir)) {
        if (is_folder(find_below(save_folder_, parts, complete)) && complete) return true;
    }
#else
    if (is_folder(find_below(save_folder_, parts, complete)) && complete) return true;
#endif
    if (looks_ && is_folder(find_below(game_folder_, parts, complete)) && complete) return true;
    // A folder is on a list if something in it is.
    const std::string beginning = join(parts, '/') + "/";
    const auto is_inside = [&](const Listed& listed) { return parts.empty() || same(std::string_view(listed.name).substr(0, beginning.size()), beginning); };
    return std::any_of(added_.begin(), added_.end(), is_inside) || std::any_of(listed_.begin(), listed_.end(), is_inside);
}

// The contents of a file in an archive, to a vector or to a place with enough room.
template <typename To>
bool Files::unpack(const Place& place, To& to) const {
    std::string error;
    if (place.archive->read(*place.entry, to, error)) return true;
    log_line("%s: %s", place.archive == &pack_ ? "the pack" : kPackage, error.c_str());
    return false;
}

bool Files::read(std::string_view name, std::vector<uint8_t>& contents) const {
    if (const std::string* text = stand_in(name)) {
        contents.assign(text->begin(), text->end());
        return true;
    }
    contents.clear();
    const Place place = find_file(name);
    if (place.noted) return contents = *place.noted, true;
    if (!place.entry && place.found()) {
#if defined(__3DS__)
        std::string_view top;
        if (is_top_save(place.path, top)) flush_async();
#endif
        const bool is_read = read_patiently(place.path, contents);
        if (is_read && same(place.path, save_folder_ + "/" + kPlayers)) players_ = contents;
        else if (!is_read && are_players(place.path)) return contents = players_, true;
#if defined(__3DS__)
        if (is_read && !top.empty() && !is_of_players(place.path)) {
            const SaveEntry* const entry = find_save_entry(top);
            if (!entry || !entry->external) cache_save_entry(top, contents);
        }
#endif
        return is_read;
    }
    if (!place.entry) return false;
    if (unpack(place, contents)) return true;
    contents.clear();
    return false;
}

bool Files::find_size(std::string_view name, size_t& size) const {
    if (const std::string* text = stand_in(name)) {
        size = text->size();
        return true;
    }
    const Place place = find_file(name);
    if (place.entry || place.noted) {
        size = place.entry ? place.entry->size : place.noted->size();
        return true;
    }
#if defined(__3DS__)
    std::string_view top;
    if (place.found() && is_top_save(place.path, top)) flush_async();
#endif
    FileReader file;
    if (!place.found() || !file.open(place.path)) return false;
    size = static_cast<size_t>(file.size());
    return true;
}

bool Files::read(std::string_view name, uint8_t* to, size_t size) const {
    if (const std::string* text = stand_in(name)) {
        if (text->size() != size) return false;
        memcpy(to, text->data(), size);
        return true;
    }
    const Place place = find_file(name);
    if (place.entry) return place.entry->size == size && unpack(place, to);
    if (place.noted) {
        const bool fits = place.noted->size() == size;
        if (fits) std::copy(place.noted->begin(), place.noted->end(), to);
        return fits;
    }
#if defined(__3DS__)
    std::string_view top;
    if (place.found() && is_top_save(place.path, top)) flush_async();
#endif
    FileReader file;
    return place.found() && file.open(place.path) && file.size() == size && file.read(0, to, size);
}

bool Files::find_checksum(std::string_view name, uint32_t& checksum) const {
    const Place place = stand_in(name) ? Place() : find_file(name);
    if (place.entry) checksum = place.entry->checksum;
    return place.entry;
}

Archive::Read Files::find_parts(std::string_view name) const {
    const Place place = stand_in(name) ? Place() : find_file(name);
    std::string error;
    if (place.entry) return place.archive->find_parts(*place.entry, error);
    if (place.noted) {
        const auto contents = std::make_shared<std::vector<uint8_t>>(*place.noted);
        return [contents](uint64_t at, uint8_t* to, size_t count) {
            const bool fits = at <= contents->size() && count <= contents->size() - at;
            if (fits) std::copy_n(contents->begin() + static_cast<std::ptrdiff_t>(at), count, to);
            return fits;
        };
    }
    const auto file = std::make_shared<FileReader>();
#if defined(__3DS__)
    std::string_view top;
    if (place.found() && is_top_save(place.path, top)) flush_async();
#endif
    if (!place.found() || !file->open(place.path)) return {};
    return [file](uint64_t at, uint8_t* to, size_t count) { return file->read(at, to, count); };
}

bool Files::write(std::string_view name, Bytes contents, std::string& error) {
    if (is_sealed()) return true;
    const std::string path = save_path(name, error);
    // That the players are not saved the game only hears of settle(), so they are noted when the save folder has gone, too.
    const bool of_players = is_of_players(path), is_below = path.rfind('/') > save_folder_.size();
#if defined(__3DS__)
    const bool need_folder = !save_dir_known_ || is_below;
    if (path.empty() || (need_folder && !make_folder_of(path, error) && (!of_players || is_below))) return false;
    if (is_below && save_dir_known_) {
        const size_t start = save_folder_.size() + 1;
        note_save_dir(std::string_view(path).substr(start, path.find('/', start) - start));
    }
#else
    if (path.empty() || (!make_folder_of(path, error) && (!of_players || is_below))) return false;
#endif
    if (!of_players && is_unread(path)) {
        error = "the one that is there cannot be read, and stays";  // Else a file with all options would become one with the last.
        return false;
    }
    Change& now = change_of(path);
    now.is_gone = false;
    now.contents.assign(contents.data, contents.data + contents.size);
    return true;
}

bool Files::copy(std::string_view from, std::string_view to, std::string& error) {
    if (is_sealed()) return true;
    std::vector<uint8_t> contents;
    if (!read(from, contents)) {
        error = "\"" + std::string(from) + "\" cannot be read";
        return false;
    }
    return write(to, {contents.data(), contents.size()}, error);
}

bool Files::rename(std::string_view from, std::string_view to, std::string& error) {
    if (is_sealed()) return true;
    const std::string old_path = save_path(from, error), new_path = save_path(to, error);
    if (old_path.empty() || new_path.empty()) return false;
    std::vector<uint8_t> contents;
    if (!is_there(old_path) || !read(from, contents)) {
        error = "\"" + std::string(from) + "\" is not a file in the save folder";
        return false;
    }
    if (same(old_path, new_path)) return true;
    return write(to, {contents.data(), contents.size()}, error) && remove(from, error);
}

bool Files::remove(std::string_view name, std::string& error) {
    if (is_sealed()) return true;
    const std::string path = save_path(name, error);
    if (path.empty()) return false;
    if (!is_there(path)) {
        error = "\"" + std::string(name) + "\" is not a file in the save folder";
        return false;
    }
    if (are_players(path)) players_.clear();
    Change& now = change_of(path);
    now.is_gone = true;
    now.contents.clear();
    return true;
}

bool Files::settle(std::string& error) {
#if defined(__3DS__)
    std::string async_error;
    if (writer_) {
        flush_async();
        reap_async(async_error);
    }
    if (!is_new_) {
        if (!async_error.empty()) {
            error = async_error;
            return false;
        }
        return true;
    }
#else
    if (!is_new_) return true;
#endif
    is_new_ = false;
    trouble_ = Trouble::kNone;
    std::string problems;
    const auto failed = [&](const Change& one, const std::string& reason) {
        problems += (problems.empty() ? "" : ", ") + one.path.substr(save_folder_.size() + 1) + ": " + reason;
        const bool is_full = says_full(reason) || free_space(save_folder_) < one.contents.size();  // not every system says so
        if (is_of_players(one.path) && !one.is_gone) trouble_ = is_full ? Trouble::kFull : Trouble::kRefused;
        return false;
    };
    bool is_different = false, waits = false;
    std::vector<uint8_t> before;
    const auto bring = [&](const Change& one) {
        const bool of_players = is_of_players(one.path), was_unread = is_unread(one.path);
#if defined(__3DS__)
        std::string_view top;
        const bool top_level = save_dir_known_ && is_top_save(one.path, top);
        const SaveEntry* const cached = (top_level && !of_players) ? find_save_entry(top) : nullptr;
        if (cached && !cached->is_dir && cached->cached && cached->contents == one.contents) return true;
        const bool is_there = (cached && !cached->is_dir && cached->cached) ? true : is_file(one.path);
        const bool is_read = is_there && ((cached && !cached->is_dir && cached->cached) ? (before = cached->contents, true) : read_patiently(one.path, before));
#else
        const bool is_there = is_file(one.path);
        const bool is_read = is_there && read_patiently(one.path, before);
#endif
        if (is_read && before == one.contents) return true;
        // The game does not know what is in it, or believes that it is broken.
        const bool is_strange = of_players && is_there && (was_unread || !is_read) && !are_players(one.path);
        const Bytes contents{one.contents.data(), one.contents.size()};
        std::string reason;
        is_different = true;
        waits = waits || of_players;
        if (is_strange && !set_aside(one.path, reason)) return failed(one, reason);
        unread_.erase(std::remove(unread_.begin(), unread_.end(), one.path), unread_.end());
#if defined(__3DS__)
        bool is_written = false;
        if (top_level) {
            const auto write_now = [&] { return of_players ? write_file(one.path, contents, reason) : write_soon(one.path, contents, reason); };
            is_written = write_now();
            if (!is_written) {
                std::string folder_error;
                if (make_folder_of(one.path, folder_error)) {
                    reason.clear();
                    is_written = write_now();
                } else if (reason.empty()) {
                    reason = folder_error;
                }
            }
            if (is_written) {
                if (of_players) note_save_file(top);
                else cache_save_entry(top, one.contents);
            } else {
                invalidate_save_cache(top);
            }
        } else {
            is_written = make_folder_of(one.path, reason) && (of_players ? write_file(one.path, contents, reason) : write_soon(one.path, contents, reason));
        }
#else
        const bool is_written = make_folder_of(one.path, reason) && (of_players ? write_file(one.path, contents, reason) : write_soon(one.path, contents, reason));
#endif
        return is_written || failed(one, reason);
    };
    const auto take_away = [&](const Change& one) {
        std::error_code problem;
        is_different = true;
        fs::remove(real(one.path), problem);
#if defined(__3DS__)
        std::string_view top;
        if (save_dir_known_ && is_top_save(one.path, top)) {
            if (!problem) erase_save_entry(top);
            else invalidate_save_cache(top);
        }
#endif
        return !problem || failed(one, problem.message());
    };
    // The last room is for the players.
    std::stable_partition(changes_.begin(), changes_.end(), [](const Change& one) { return is_of_players(one.path); });
    std::vector<Change> rest;  // that the disk does not take
    for (Change& one : changes_) {
        if (one.is_gone) continue;
        if (!bring(one)) rest.push_back(std::move(one));
        else if (same(one.path, save_folder_ + "/" + kPlayers)) players_ = std::move(one.contents);
    }
    // One with another name now is there under both until the new one is complete.
    const bool all_there = rest.empty();
    for (Change& one : changes_) {
        if (one.is_gone && is_file(one.path) && !(all_there && take_away(one))) rest.push_back(std::move(one));
    }
    changes_ = std::move(rest);
    if (waits) keep_names(save_folder_);
    if (is_different || database_trouble() != 0) tell_database();
    if (!problems.empty()) error = problems;
    return problems.empty();
}

Files::Trouble Files::trouble() const { return trouble_ != Trouble::kNone ? trouble_ : static_cast<Trouble>(database_trouble()); }

bool Files::make_folder(std::string_view name, std::string& error) {
    if (is_sealed()) return true;
#if defined(__3DS__)
    if (writer_) flush_async();
#endif
    const std::string path = save_path(name, error);
    if (path.empty() || !beyond::make_folder(path, error)) return false;
#if defined(__3DS__)
    if (save_dir_known_ && path.size() > save_folder_.size() + 1) {
        const size_t start = save_folder_.size() + 1;
        note_save_dir(std::string_view(path).substr(start, path.find('/', start) - start));
    }
#endif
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
            const Change* const change = is_a_folder ? nullptr : find_change(path + "/" + name);
            return (folders || !is_a_folder) && !(change && change->is_gone) && fits(name, wanted);
        });
        names.insert(names.end(), found.begin(), found.end());
    };
#if defined(__3DS__)
    if (save_dir_known_ && parts.empty()) {
        for (const SaveEntry& entry : save_dir_) {
            const std::string full = save_folder_ + "/" + entry.name;
            const Change* const change = entry.is_dir ? nullptr : find_change(full);
            if (entry.external && !is_file(full)) continue;
            if ((folders || !entry.is_dir) && !(change && change->is_gone) && fits(entry.name, wanted)) names.push_back(entry.name);
        }
    } else if (!save_dir_known_ || !parts.empty()) {
#if defined(__arm__)
        if (!save_dir_known_ || (find_save_entry(parts[0]) && find_save_entry(parts[0])->is_dir)) add_from(save_folder_);
#else
        add_from(save_folder_);
#endif
    }
    if (parts.empty()) {
        for (const PendingAsync& pending : pending_async_) {
            const Change* const change = find_change(pending.path);
            if (!(change && change->is_gone) && fits(pending.name, wanted)) names.push_back(pending.name);
        }
    }
#else
    add_from(save_folder_);
#endif
    if (looks_) add_from(game_folder_);
    const std::string beginning = parts.empty() ? std::string() : join(parts, '/') + "/", inside = save_folder_ + "/" + beginning;
    for (const Change& one : changes_) {
        if (one.is_gone || !same(std::string_view(one.path).substr(0, inside.size()), inside)) continue;
        const std::string name = one.path.substr(inside.size());
        if (name.find('/') == name.npos && fits(name, wanted)) names.push_back(name);
    }
    for (const std::vector<Listed>* const list : {&added_, &listed_}) {
        for (const Listed& listed : *list) {
            if (!same(std::string_view(listed.name).substr(0, beginning.size()), beginning)) continue;
            const std::string rest = listed.name.substr(beginning.size());
            const size_t end = rest.find('/');
            const std::string name = rest.substr(0, end);
            if (!name.empty() && (folders || end == rest.npos) && fits(name, wanted)) names.push_back(name);
        }
    }
    std::sort(names.begin(), names.end(), in_order);
    names.erase(std::unique(names.begin(), names.end(), [](const auto& a, const auto& b) { return same(a, b); }), names.end());
    return names;
}

}  // namespace beyond
