// A ZIP file is a row of files, each behind a header of its own. A list of all of them follows. A small record at the very end says
// where the list begins, and only a comment may stand behind it. Numbers in comments are the sections of APPNOTE.TXT 6.3.10.
#include "core/archive.h"

#include <algorithm>
#include <cstring>
#include <numeric>

#include "core/zip.h"

namespace beyond {
namespace {

constexpr uint32_t kHeaderMark = 0x04034B50, kListMark = 0x02014B50, kEndMark = 0x06054B50;
constexpr size_t kHeaderSize = 30, kLineSize = 46, kEndSize = 22;  // without names and comments
constexpr uint32_t kOutside = 0xFFFFFFFF;  // stands for a number that did not fit and is somewhere else (4.5.3)

// Whether a name stays below the folder that the archive stands for, on every system.
bool stays_inside(std::string_view name) {
    if (name.empty()) return false;
    for (const char letter : name) {
        if (static_cast<uint8_t>(letter) < ' ' || letter == '\\' || letter == ':') return false;  // C:x and file:stream on Windows
    }
    if (name.back() == '/') name.remove_suffix(1);  // a folder
    while (true) {
        const size_t end = name.find('/');
        const std::string_view part = name.substr(0, end);
        if (part.empty() || part == "." || part == "..") return false;
        if (end == name.npos) return true;
        name.remove_prefix(end + 1);
    }
}

// A name for a message. It may be anything at all, also something that a terminal obeys.
std::string shown(std::string_view name) {
    std::string text = "\"";
    for (const char letter : name.substr(0, 100)) text += static_cast<uint8_t>(letter) < ' ' || letter == 127 ? '?' : letter;
    return text + (name.size() > 100 ? "…\"" : "\"");
}

// What the header of a file and its line in the list have in common (4.3.7 and 4.3.12): `in` begins with the flags.
bool read_entry(Bytes in, std::string_view name, ArchiveEntry& entry, std::string& error) {
    constexpr int kPassword = 1, kStored = 0, kDeflated = 8;
    const int flags = in.u16(0), method = in.u16(2);
    entry.name = name;
    entry.packed = method != kStored;
    entry.checksum = in.u32(8);
    entry.packed_size = in.u32(12);
    entry.size = in.u32(16);
    if (!stays_inside(name)) error = "it has a file with the name " + shown(name);
    else if (flags & kPassword) error = shown(name) + " needs a password";
    else if (method != kStored && method != kDeflated) error = shown(name) + " is packed in an unknown way";
    else if (entry.size == kOutside || entry.packed_size == kOutside) error = shown(name) + " is too large";
    // The best that packed data can do is to repeat 258 bytes with 2 bits.
    else if (entry.packed ? entry.size / 1032 > entry.packed_size : entry.size != entry.packed_size) error = shown(name) + " has a wrong size";
    else return true;
    return false;
}

}  // namespace

// --- From the list ---------------------------------------------------------------------------------------------------------------

bool Archive::open(Bytes archive, std::string& error) {
    const auto read = [archive](uint64_t at, uint8_t* to, size_t count) {
        if (count > 0) memcpy(to, archive.data + at, count);
        return true;
    };
    return open(archive.size, read, error);
}

bool Archive::open(uint64_t size, Read read, std::string& error) {
    *this = {};
    read_ = std::move(read);
    std::string problem;
    if (read_end(size, problem)) return true;
    *this = {};
    error = problem;
    return false;
}

// Looks for the record at the end, and reads the list that it leads to (4.3.16).
bool Archive::read_end(uint64_t size, std::string& error) {
    std::vector<uint8_t> end;
    Bytes record;
    for (const uint64_t most : {uint64_t{kEndSize}, uint64_t{kEndSize + 0xFFFF}}) {  // mostly there is no comment
        end.resize(static_cast<size_t>(std::min(size, most)));
        if (!read_(size - end.size(), end.data(), end.size())) {
            error = "it cannot be read";
            return false;
        }
        const Bytes in = {end.data(), end.size()};
        for (size_t at = end.size(); at-- > 0 && record.size == 0;) {
            if (in.u32(at) == kEndMark && in.has(at, kEndSize) && in.has(at + kEndSize, in.u16(at + 20))) record = in.part(at, in.size);
        }
        if (record.size > 0) break;
    }
    if (record.size == 0) {
        error = "this is not a ZIP file, or its end is missing";
        return false;
    }

    error = "its list of files is damaged";
    const uint64_t record_at = size - record.size;
    const size_t count = record.u16(10);
    const uint32_t list_size = record.u32(12), list_at = record.u32(16);
    const bool one_part = record.u16(4) == 0 && record.u16(6) == 0 && record.u16(8) == count;
    if (!one_part || list_at > record_at || list_size > record_at - list_at || list_size / kLineSize < count) return false;
    files_end_ = list_at;
    std::vector<uint8_t> list(list_size);
    if (read_(list_at, list.data(), list.size())) return read_list({list.data(), list.size()}, count, error);
    error = "it cannot be read";
    return false;
}

bool Archive::read_list(Bytes list, size_t count, std::string& error) {
    entries_.reserve(count);
    size_t at = 0;
    for (size_t i = 0; i < count; ++i) {
        const Bytes line = list.part(at, list.size);
        const size_t name_size = line.u16(28), line_size = kLineSize + name_size + line.u16(30) + line.u16(32);
        if (line.u32(0) != kListMark || !line.has(0, line_size)) return false;
        const std::string_view name(reinterpret_cast<const char*>(line.data + kLineSize), name_size);
        ArchiveEntry entry;
        if (!read_entry(line.part(8, line.size), name, entry, error)) return false;
        entry.at = line.u32(42);
        if (entry.at + kHeaderSize + name_size + entry.packed_size > files_end_) {
            error = shown(name) + " does not lie inside of it";
            return false;
        }
        entries_.push_back(std::move(entry));
        at += line_size;
    }
    if (at != list.size) return false;

    by_name_.resize(count);
    std::iota(by_name_.begin(), by_name_.end(), 0u);
    std::sort(by_name_.begin(), by_name_.end(), [this](uint32_t a, uint32_t b) { return entries_[a].name < entries_[b].name; });
    const auto same = [this](uint32_t a, uint32_t b) { return entries_[a].name == entries_[b].name; };
    const auto twice = std::adjacent_find(by_name_.begin(), by_name_.end(), same);
    if (twice == by_name_.end()) return true;
    error = "it has two files with the name " + shown(entries_[*twice].name);
    return false;
}

const ArchiveEntry* Archive::find(std::string_view name) const {
    const auto before = [this](uint32_t number, std::string_view wanted) { return entries_[number].name < wanted; };
    const auto found = std::lower_bound(by_name_.begin(), by_name_.end(), name, before);
    return found != by_name_.end() && entries_[*found].name == name ? &entries_[*found] : nullptr;
}

bool Archive::find_contents(const ArchiveEntry& entry, uint64_t& at, std::string& error) const {
    // The header repeats the name. What else it has behind that may differ from the list.
    std::vector<uint8_t> header(kHeaderSize + entry.name.size());
    if (!read_(entry.at, header.data(), header.size())) {
        error = shown(entry.name) + " cannot be read";
        return false;
    }
    const Bytes in = {header.data(), header.size()};
    const std::string_view name(reinterpret_cast<const char*>(header.data() + kHeaderSize), entry.name.size());
    at = entry.at + kHeaderSize + in.u16(26) + in.u16(28);
    if (in.u32(0) == kHeaderMark && in.u16(26) == name.size() && name == entry.name && at + entry.packed_size <= files_end_) return true;
    error = shown(entry.name) + " is damaged";
    return false;
}

Archive::Read Archive::find_parts(const ArchiveEntry& entry, std::string& error) const {
    uint64_t begin = 0;
    if (entry.packed) error = shown(entry.name) + " is packed";
    if (entry.packed || !find_contents(entry, begin, error)) return {};
    return [this, begin](uint64_t at, uint8_t* to, size_t count) { return read_(begin + at, to, count); };
}

bool Archive::read(const ArchiveEntry& entry, std::vector<uint8_t>& contents, std::string& error) const {
    contents.clear();
    if (!entry.packed) {
        contents.resize(entry.size);
        if (read(entry, contents.data(), error)) return true;
        contents.clear();
        return false;
    }
    uint64_t at = 0;
    if (!find_contents(entry, at, error)) return false;
    bool there = true;
    if (unpack(entry, at, contents, there) && contents.size() == entry.size && crc32({contents.data(), contents.size()}) == entry.checksum) return true;
    contents.clear();
    error = shown(entry.name) + (there ? " is damaged" : " cannot be read");
    return false;
}

bool Archive::read(const ArchiveEntry& entry, uint8_t* to, std::string& error) const {
    if (entry.packed) {
        std::vector<uint8_t> contents;
        if (!read(entry, contents, error)) return false;
        if (!contents.empty()) memcpy(to, contents.data(), contents.size());
        return true;
    }
    uint64_t at = 0;
    if (!find_contents(entry, at, error)) return false;
    const bool there = read_(at, to, entry.size);
    if (there && crc32({to, entry.size}) == entry.checksum) return true;
    error = shown(entry.name) + (there ? " is damaged" : " cannot be read");
    return false;
}

// `contents` only grows with what comes, because the size in the list may be wrong. `there` says whether the archive can be read.
bool Archive::unpack(const ArchiveEntry& entry, uint64_t at, std::vector<uint8_t>& contents, bool& there) const {
    UnzipStream stream(entry.packed_size);
    std::vector<uint8_t> packed(std::min<size_t>(entry.packed_size, 64 * 1024));
    for (const uint64_t end = at + entry.packed_size; at < end;) {
        Bytes in = {packed.data(), end - at < packed.size() ? static_cast<size_t>(end - at) : packed.size()};
        there = read_(at, packed.data(), in.size);
        if (!there) return false;
        at += in.size;
        for (Bytes out = stream.next(in); out.size > 0; out = stream.next(in)) {
            contents.insert(contents.end(), out.data, out.data + out.size);
            if (contents.size() > entry.size) return false;
        }
    }
    return stream.ended();
}

// --- From front to back ----------------------------------------------------------------------------------------------------------

ArchiveStream::Found ArchiveStream::damaged(const std::string& why) {
    error_ = why;
    unzip_.reset();
    return kDamaged;
}

ArchiveStream::Found ArchiveStream::next(Bytes& in) {
    contents_ = {};
    if (last_ == kEnd || last_ == kDamaged) return last_;
    // Behind the end of a file, or one that is skipped, comes the next header.
    if (begun_ && skipped_) {
        const size_t count = left_ < in.size ? static_cast<size_t>(left_) : in.size;
        in = in.part(count, in.size);
        left_ -= count;
        begun_ = left_ > 0;
        if (begun_) return last_ = kNothing;
    }
    return last_ = begun_ ? read_contents(in) : read_header(in);
}

// Moves bytes from `in` to the header until it has `size` of them.
bool ArchiveStream::collect(Bytes& in, size_t size) {
    if (header_.size() < size) {
        const Bytes more = in.part(0, size - header_.size());
        header_.insert(header_.end(), more.data, more.data + more.size);
        in = in.part(more.size, in.size);
    }
    return header_.size() >= size;
}

ArchiveStream::Found ArchiveStream::read_header(Bytes& in) {
    const auto header = [this] { return Bytes{header_.data(), header_.size()}; };
    if (!collect(in, 4)) return kNothing;
    const uint32_t mark = header().u32(0);
    if (mark == kListMark || mark == kEndMark) return kEnd;
    if (mark != kHeaderMark) return damaged(entry_.name.empty() ? "this is not a ZIP file" : "it is damaged behind " + shown(entry_.name));
    if (!collect(in, kHeaderSize)) return kNothing;
    const size_t name_size = header().u16(26);
    if (!collect(in, kHeaderSize + name_size + header().u16(28))) return kNothing;

    constexpr int kSizeBehind = 8;  // then the numbers here are 0 (4.4.4)
    const std::string_view name(reinterpret_cast<const char*>(header_.data() + kHeaderSize), name_size);
    std::string error;
    if (!read_entry(header().part(6, kHeaderSize), name, entry_, error)) return damaged(error);
    if (header().u16(6) & kSizeBehind) return damaged("the size of " + shown(name) + " only stands behind it");
    header_.clear();
    begun_ = true;
    skipped_ = false;
    left_ = entry_.packed_size;
    done_ = 0;
    checksum_ = 0;
    unzip_.reset();
    return kFile;
}

ArchiveStream::Found ArchiveStream::read_contents(Bytes& in) {
    const size_t size_before = in.size;
    if (entry_.packed) {
        if (!unzip_) unzip_ = std::make_unique<UnzipStream>(entry_.packed_size);
        contents_ = unzip_->next(in);
        if (unzip_->damaged()) contents_ = {};
    } else {
        contents_ = in.part(0, left_ < in.size ? static_cast<size_t>(left_) : in.size);
        in = in.part(contents_.size, in.size);
    }
    left_ -= size_before - in.size;
    done_ += contents_.size;
    checksum_ = crc32(contents_, checksum_);
    if (done_ <= entry_.size && contents_.size > 0) return kContents;
    if (done_ <= entry_.size && (entry_.packed ? !unzip_->ended() && !unzip_->damaged() : left_ > 0)) return kNothing;
    begun_ = false;
    if (done_ != entry_.size || checksum_ != entry_.checksum || (entry_.packed && !unzip_->ended())) return damaged(shown(entry_.name) + " is damaged");
    unzip_.reset();
    return kFileEnd;
}

}  // namespace beyond
