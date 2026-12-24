// Reads ZIP files as PKWARE's APPNOTE.TXT describes them, as far as anybody needs it here: files that are stored as they are or
// packed with "deflate", without a password, in an archive below 4 GB.
//
// The names in an archive become paths. So one with a name that could lead out of its folder is refused as a whole, and so is one
// whose numbers do not fit together. Reading a file compares its checksum.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/bytes.h"
#include "core/unzip_stream.h"

namespace beyond {

struct ArchiveEntry {
    std::string name;          // like "assets/data/x.csv". The name of a folder ends with a /
    uint32_t size = 0;         // of the file, in bytes
    uint32_t packed_size = 0;  // of what the archive holds of it
    uint32_t checksum = 0;     // crc32 of the file
    bool packed = false;       // whether it has to be unpacked
    uint64_t at = 0;           // where its header begins in the archive. Only known from the list
};

// An archive that is there as a whole. It only reads what is asked for, wherever that comes from.
class Archive {
public:
    // Copies `count` bytes from a place in the archive to `to`. False if that does not work. It is never asked for more than there is.
    using Read = std::function<bool(uint64_t at, uint8_t* to, size_t count)>;

    // Reads the list of files at the end of the archive. False with a reason if it is damaged or no archive at all.
    bool open(uint64_t size, Read read, std::string& error);
    // The same for one that is in memory and stays there.
    bool open(Bytes archive, std::string& error);

    const std::vector<ArchiveEntry>& entries() const { return entries_; }
    // nullptr if there is no file with exactly this name.
    const ArchiveEntry* find(std::string_view name) const;

    // False with a reason if the file is damaged or cannot be read.
    bool read(const ArchiveEntry& entry, std::vector<uint8_t>& contents, std::string& error) const;
    // The same to a place with room for all of the file.
    bool read(const ArchiveEntry& entry, uint8_t* to, std::string& error) const;
    // Where the contents of a file begin, for somebody who has the archive in memory and does not need a copy.
    bool find_contents(const ArchiveEntry& entry, uint64_t& at, std::string& error) const;
    // For a file that takes too long at once: gives any part of its contents, as long as the archive is open. Nobody compares the checksum then.
    // Empty with a reason if the file is damaged, or if it has to be unpacked.
    Read find_parts(const ArchiveEntry& entry, std::string& error) const;

private:
    bool read_end(uint64_t size, std::string& error);
    bool read_list(Bytes list, size_t count, std::string& error);
    bool unpack(const ArchiveEntry& entry, uint64_t at, std::vector<uint8_t>& contents, bool& there) const;

    Read read_;
    uint64_t files_end_ = 0;  // the list begins there
    std::vector<ArchiveEntry> entries_;
    std::vector<uint32_t> by_name_;  // numbers in entries_, sorted by name
};

// An archive that is still arriving, from its beginning to its end. It cannot be one that says only behind a file how large that is.
class ArchiveStream {
public:
    enum Found {
        kNothing,   // everything was taken from `in`, and more is needed
        kFile,      // entry() is the next file
        kContents,  // contents() are its next bytes. They stay until the next call, and as long as `in` does
        kFileEnd,   // that was all of the file, and its checksum is right
        kEnd,       // there are no more files. The rest of the archive does not matter
        kDamaged    // error() says why. Nothing more comes
    };
    // Takes bytes from the beginning of `in` and shortens it by them until it finds something.
    Found next(Bytes& in);
    // The contents of entry() are not wanted. They pass by unseen, and there is no kFileEnd for them.
    void skip() { skipped_ = true; }

    const ArchiveEntry& entry() const { return entry_; }
    Bytes contents() const { return contents_; }
    const std::string& error() const { return error_; }

private:
    bool collect(Bytes& in, size_t size);
    Found read_header(Bytes& in);
    Found read_contents(Bytes& in);
    Found damaged(const std::string& why);

    Found last_ = kFileEnd;
    std::vector<uint8_t> header_;  // as much of it as has come
    ArchiveEntry entry_;
    bool begun_ = false, skipped_ = false;
    uint64_t left_ = 0;            // bytes of the entry in the archive that have not come yet
    uint64_t done_ = 0;            // bytes of the file that contents() has given
    uint32_t checksum_ = 0;        // of them
    std::unique_ptr<UnzipStream> unzip_;
    Bytes contents_;
    std::string error_;
};

}  // namespace beyond
