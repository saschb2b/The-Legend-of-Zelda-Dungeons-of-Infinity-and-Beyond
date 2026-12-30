#include "draw/kept_programs.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace beyond {

namespace {

constexpr std::string_view kBegin = "Beyond's programs 2\n";
constexpr size_t kEntry = 20;  // bytes before those of a program: its key, their kind, how many they are, and their sum

uint64_t mix(uint64_t sum, const void* bytes, size_t count) {
    const auto* const from = static_cast<const uint8_t*>(bytes);
    for (size_t i = 0; i < count; i++) sum = (sum ^ from[i]) * 1099511628211u;
    return sum;
}
constexpr uint64_t kNothing = 14695981039346656037u;

constexpr double kUnnoticed = 0.2;  // seconds that all of them may take together before anybody asks
constexpr int kSure = 3;            // The way that was quicker so often wins. A single time either may have had to wait for something else

uint32_t sum_of(Bytes code) { return static_cast<uint32_t>(mix(kNothing, code.data, code.size) >> 16); }

}  // namespace

uint64_t KeptPrograms::key_of(std::string_view vertex, std::string_view fragment) {
    const uint8_t between = 0;
    return mix(mix(mix(kNothing, vertex.data(), vertex.size()), &between, 1), fragment.data(), fragment.size());
}

void KeptPrograms::open(std::vector<uint8_t> file, std::string_view maker) {
    close();
    is_open_ = true;
    std::string head(kBegin);
    head.append(maker).push_back('\n');
    head.push_back(static_cast<char>(kUnknown));
    head_ = head.size();
    const bool is_ours = file.size() >= head_ && std::memcmp(file.data(), head.data(), head_ - 1) == 0;
    file_ = is_ours ? std::move(file) : std::vector<uint8_t>(head.begin(), head.end());
    if (answer() == kSlower) return give_up();
    // The end can be missing: nobody waits until the file is on the disk.
    const Bytes all{file_.data(), file_.size()};
    size_t at = head_;
    while (all.has(at, kEntry)) {
        const Entry entry{static_cast<uint64_t>(all.i64(at)), all.u32(at + 8), all.u32(at + 12), at + kEntry};
        if (!all.has(entry.at, entry.size) || sum_of(all.part(entry.at, entry.size)) != all.u32(at + 16)) break;
        entries_.push_back(entry);
        at = entry.at + entry.size;
    }
    file_.resize(at);
    // Prune if many releases have accumulated stale program binaries.
    constexpr size_t kMostEntries = 600;
    if (entries_.size() > kMostEntries) forget();
    has_news_ = has_news_ || !entries_.empty();
}

void KeptPrograms::close() { *this = {}; }

bool KeptPrograms::is_of(std::string_view maker) const {
    const std::string_view head(reinterpret_cast<const char*>(file_.data()), head_);
    return head.size() == kBegin.size() + maker.size() + 2 && head.substr(kBegin.size(), maker.size()) == maker;  // and a new line and the answer behind it
}

KeptPrograms::Program KeptPrograms::find(uint64_t key) const {
    const auto found = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& entry) { return entry.key == key; });
    if (found == entries_.end()) return {};
    return {found->format, Bytes{file_.data(), file_.size()}.part(found->at, found->size)};
}

void KeptPrograms::add(uint64_t key, uint32_t format, Bytes code) {
    if (!is_open_ || code.size == 0 || find(key).code.size > 0) return;
    const uint32_t numbers[] = {format, static_cast<uint32_t>(code.size), sum_of(code)};
    const auto append = [&](const void* bytes, size_t count) {
        const auto* const from = static_cast<const uint8_t*>(bytes);
        file_.insert(file_.end(), from, from + count);
    };
    append(&key, sizeof key);
    append(numbers, sizeof numbers);
    entries_.push_back({key, format, numbers[1], file_.size()});
    append(code.data, code.size);
    has_news_ = true;
}

void KeptPrograms::forget() {
    file_.resize(head_);
    entries_.clear();
    has_news_ = true;
}

// Not the one that makes it so long: the driver may have got ready for all of them there.
bool KeptPrograms::took_back(double seconds) {
    const bool takes_long = all_ > kUnnoticed;
    last_ = seconds;
    all_ += seconds;
    return is_open_ && takes_long && answer() != kQuicker;
}

void KeptPrograms::compare(double seconds) {
    (last_ <= seconds ? quicker_ : slower_)++;
    if (quicker_ == kSure) file_[head_ - 1] = kQuicker;
    if (slower_ == kSure) give_up();
}

// What stays is the answer, for the next start.
void KeptPrograms::give_up() {
    forget();
    file_[head_ - 1] = kSlower;
    is_open_ = false;
}

uint32_t KeptPrograms::find_ready(uint64_t key) {
    const auto found = std::find_if(ready_.begin(), ready_.end(), [&](const Ready& one) { return one.key == key; });
    if (found == ready_.end()) return 0;
    const uint32_t program = found->program;
    ready_.erase(found);
    return program;
}

std::vector<uint32_t> KeptPrograms::take_ready() {
    std::vector<uint32_t> programs;
    for (const Ready& one : ready_) programs.push_back(one.program);
    ready_.clear();
    return programs;
}

const std::vector<uint8_t>& KeptPrograms::take() {
    has_news_ = false;
    return file_;
}

}  // namespace beyond
