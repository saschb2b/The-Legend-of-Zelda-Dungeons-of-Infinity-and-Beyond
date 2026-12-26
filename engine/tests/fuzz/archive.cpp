// ZIP files, as a whole and while they arrive: core/archive.cpp.
#include "core/archive.h"

#include <algorithm>

#include "tests/fuzz/input.h"

namespace beyond {

namespace {

bool stays_inside(const std::string& name) {
    if (name.empty() || name[0] == '/' || name.find('\\') != name.npos || name.find('\0') != name.npos || name.find(':') != name.npos) return false;
    for (size_t at = 0; at <= name.size();) {
        const size_t end = std::min(name.find('/', at), name.size());
        const std::string part = name.substr(at, end - at);
        if (part == ".." || part == ".") return false;
        at = end + 1;
    }
    return true;
}

void look_into(const Archive& archive, Bytes all) {
    constexpr size_t kLargest = 16 << 20;
    std::string error;
    for (const ArchiveEntry& entry : archive.entries()) {
        must(stays_inside(entry.name), "no name in an archive leads out of its folder");
        must(archive.find(entry.name) != nullptr, "every file can be found");
        if (entry.size > kLargest) continue;
        std::vector<uint8_t> contents;
        if (archive.read(entry, contents, error)) must(contents.size() == entry.size, "a file has the size that the list says");
        uint64_t at = 0;
        if (archive.find_contents(entry, at, error)) must(all.has(static_cast<size_t>(at), entry.packed_size), "the contents lie in the archive");
        uint8_t byte = 0;
        if (const Archive::Read parts = archive.find_parts(entry, error); parts && entry.size > 0) parts(entry.size - 1, &byte, 1);
    }
}

// In pieces of this size.
void take_stream(Bytes all, size_t piece) {
    constexpr uint64_t kMost = 64 << 20;
    ArchiveStream stream;
    uint64_t given = 0;
    for (size_t at = 0; at < all.size; at += piece) {
        Bytes now = all.part(at, piece);
        for (int turns = 0;; turns++) {
            const size_t before = now.size;
            const ArchiveStream::Found found = stream.next(now);
            if (found == ArchiveStream::kNothing) {
                must(now.size == 0, "it takes everything before it asks for more");
                break;
            }
            if (found == ArchiveStream::kDamaged || found == ArchiveStream::kEnd) return;
            if (found == ArchiveStream::kFile) {
                must(stays_inside(stream.entry().name), "no name in an archive leads out of its folder");
                given = 0;
                if (stream.entry().name.size() % 5 == 4) stream.skip();
            }
            if (found == ArchiveStream::kContents) given += stream.contents().size;
            if (found == ArchiveStream::kFileEnd) must(given == stream.entry().size, "a file has the size that was announced");
            must(turns < 1 << 20 || now.size < before, "it goes on");
            if (given > kMost) return;
        }
    }
}

}  // namespace

void fuzz_archive(Bytes file) {
    Pieces in(file);
    const size_t piece = 1 + in.byte() * size_t{7};
    const Bytes all = in.rest();
    std::string error;
    Archive archive;
    if (archive.open(all, error)) look_into(archive, all);
    else must(!error.empty(), "there is a reason if it cannot be opened");
    take_stream(all, piece);
}

}  // namespace beyond
