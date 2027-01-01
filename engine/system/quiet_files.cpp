#include "system/quiet_files.h"

#include <SDL.h>

#include <algorithm>
#include <deque>

#include "core/log.h"
#include "core/zip.h"
#include "system/files.h"
#include "system/real_files.h"

namespace beyond {

namespace {

// Then the size of the text, its crc32, and the text as a zlib stream.
constexpr std::string_view kBeginning = "beyond text 1\r\n";
constexpr size_t kMost = 16 << 20;  // bytes of text. Players pass on their saves, and a small file can ask for gigabytes

struct Locked {
    explicit Locked(SDL_mutex* of) : lock(of) { SDL_LockMutex(lock); }
    ~Locked() { SDL_UnlockMutex(lock); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
    SDL_mutex* const lock;
};

void put(std::vector<uint8_t>& to, uint32_t number) {
    for (int i = 0; i < 4; i++) to.push_back(static_cast<uint8_t>(number >> (8 * i)));
}

Bytes bytes_of(const std::string& text) { return {reinterpret_cast<const uint8_t*>(text.data()), text.size()}; }

// The same file again and again, so its folder has the name already, except for the first time and after it was gone. Then it waits for that, too.
void bring(const std::string& path, const std::string* text) {
    const std::string folder = path.substr(0, path.rfind('/'));
    if (!text) {
        remove_file(path);
        return keep_names(folder);
    }
    const std::vector<uint8_t> file = QuietFiles::pack(*text);
    std::string error;
    if (make_folder(folder, error) && write_file(path, {file.data(), file.size()}, error)) keep_names(folder);
    else log_line("%s stays as it was: %s", path.substr(path.rfind('/') + 1).c_str(), error.c_str());
}

}  // namespace

struct QuietFiles::Work {
    struct Order {
        std::string path;
        Text text;
        std::string caption;

        void send() const {
            if (caption.empty()) bring(path, text.get());
            else if (!Files::write_stream(path, caption, *text)) log_line("Could not write OBS caption %s", caption.c_str());
        }
    };

    SDL_mutex* const lock = SDL_CreateMutex();  // for everything that follows but the thread
    SDL_cond* const news = SDL_CreateCond();    // there is an order, or none any more, or the end
    std::deque<Order> orders;                   // the first of them is being carried out
    bool ends = false;
    SDL_Thread* thread = nullptr;

    ~Work() {
        SDL_DestroyCond(news);
        SDL_DestroyMutex(lock);
    }

    static int run(void* argument) {
        Work& work = *static_cast<Work*>(argument);
        const Locked locked(work.lock);
        for (;;) {
            while (work.orders.empty() && !work.ends) SDL_CondWait(work.news, work.lock);
            if (work.orders.empty()) return 0;
            const Order order = work.orders.front();
            SDL_UnlockMutex(work.lock);
            order.send();
            SDL_LockMutex(work.lock);
            work.orders.pop_front();
            SDL_CondBroadcast(work.news);
        }
    }
};

QuietFiles::QuietFiles(Files& files) : files_(files) {}

QuietFiles::~QuietFiles() {
    if (!work_ || !work_->thread) return;
    {
        const Locked locked(work_->lock);
        work_->ends = true;
        SDL_CondBroadcast(work_->news);
    }
    SDL_WaitThread(work_->thread, nullptr);
}

std::vector<uint8_t> QuietFiles::pack(const std::string& text) {
    std::vector<uint8_t> file(kBeginning.begin(), kBeginning.end());
    put(file, static_cast<uint32_t>(text.size()));
    put(file, crc32(bytes_of(text)));
    const std::vector<uint8_t> packed = zip(bytes_of(text));
    file.insert(file.end(), packed.begin(), packed.end());
    return file;
}

bool QuietFiles::unpack(const std::vector<uint8_t>& file, std::string& text) {
    const Bytes all{file.data(), file.size()};
    const size_t begin = kBeginning.size();
    text.clear();
    if (!std::equal(kBeginning.begin(), kBeginning.end(), file.begin(), file.begin() + static_cast<std::ptrdiff_t>(std::min(begin, file.size())))) return false;
    const uint32_t size = all.u32(begin), checksum = all.u32(begin + 4);
    std::vector<uint8_t> unpacked;
    if (size > kMost || !unzip(all.part(begin + 8, all.size), unpacked, size) || crc32({unpacked.data(), unpacked.size()}) != checksum) return false;
    text.assign(unpacked.begin(), unpacked.end());
    return true;
}

void QuietFiles::change(std::string_view name, Text text, bool waits) {
    if (files_.is_sealed()) return;
    if (text && text->size() > kMost) {
        log_line("%.*s stays as it was: too large to read back", static_cast<int>(name.size()), name.data());
        return;
    }
    const auto found = std::find_if(changes_.begin(), changes_.end(), [&](const Change& one) { return one.name == name; });
    Change& one = found != changes_.end() ? *found : changes_.emplace_back();
    one.name = name;
    one.waits = waits;
    one.is_sent = false;
    if (!waits) one.text = std::move(text);
}

void QuietFiles::write(std::string_view name, std::string text) { change(name, std::make_shared<const std::string>(std::move(text)), false); }
void QuietFiles::remove(std::string_view name) { change(name, nullptr, false); }

void QuietFiles::remove_after_players(std::string_view name) {
    std::string text = read(name);
    if (!text.empty()) change(name, std::make_shared<const std::string>(std::move(text)), false);
    change(name, nullptr, true);
}

std::string QuietFiles::read(std::string_view name) const {
    const auto found = std::find_if(changes_.begin(), changes_.end(), [&](const Change& one) { return one.name == name; });
    if (found != changes_.end()) return found->text ? *found->text : std::string();
    std::vector<uint8_t> file;
    std::string text;
    if (files_.read(name, file) && !unpack(file, text)) log_line("%.*s is damaged", static_cast<int>(name.size()), name.data());
    return text;
}

void QuietFiles::send() {
    const bool are_players_there = files_.trouble() == Files::Trouble::kNone;
    for (Change& one : changes_) {
        if (one.is_sent || (one.waits && !are_players_there)) continue;
        if (one.waits) one.text = nullptr;
        one.waits = false;
        one.is_sent = true;
        start(one.name, one.text);
    }
}

void QuietFiles::stream(const std::string& name, std::string text) {
    start(name, std::make_shared<const std::string>(std::move(text)), true);
}

void QuietFiles::start(const std::string& name, const Text& text, bool stream) {
    if (!stream) files_.note_external(name);
#if defined(__EMSCRIPTEN__)
    if (stream) return;
    std::string error;
    const std::vector<uint8_t> file = text ? pack(*text) : std::vector<uint8_t>();
    if (text) files_.write(name, {file.data(), file.size()}, error);
    else if (files_.exists(name)) files_.remove(name, error);
    files_.settle(error);
#else
    constexpr size_t kStack = 256 * 1024;  // what a thread gets by itself is little on some systems
    const std::string path = stream ? files_.save_folder() : files_.save_folder() + "/" + name;
    Work::Order order{path, text, stream ? name : ""};
    if (!work_) {
        work_ = std::make_unique<Work>();
        work_->thread = SDL_CreateThreadWithStackSize(Work::run, "saves", kStack, work_.get());
    }
    if (!work_->thread) return order.send();
    const Locked locked(work_->lock);
    work_->orders.push_back(std::move(order));
    SDL_CondBroadcast(work_->news);
#endif
}

void QuietFiles::wait() {
    constexpr Uint32 kLongest = 1000, kLook = 50;  // milliseconds
    send();
    if (!work_ || !work_->thread) return;
    const Locked locked(work_->lock);
    for (const Uint32 begin = SDL_GetTicks(); !work_->orders.empty() && SDL_GetTicks() - begin < kLongest;) SDL_CondWaitTimeout(work_->news, work_->lock, kLook);
}

}  // namespace beyond
