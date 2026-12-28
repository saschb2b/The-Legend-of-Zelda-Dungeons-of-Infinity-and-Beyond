// The program of a new version, on its way out of its package to a place beside the running one. The bytes of the package go in as they
// arrive and are not kept, as in app/setup.h. On some systems the file of a release is the program itself.
//
//     NewProgram fresh;
//     bool good = fresh.start(package, name, place, error);
//     while (good && more bytes come) good = fresh.put(bytes, error);
//     good = good && fresh.finish(error);
//
// A false comes with a sentence for the player, and then only a new one can try again. Until finish() was right there is no file at
// `place`.
#pragma once

#include <cstdint>
#include <string>

#include "app/releases.h"
#include "core/archive.h"
#include "core/bytes.h"
#include "core/sha256.h"
#include "language/texts.h"
#include "system/real_files.h"

namespace beyond {

class NewProgram {
public:
    // `name` is that of the program in the package, empty if the package is the program.
    bool start(const ReleaseFile& package, const std::string& name, const std::string& place, Sentence& error);
    bool put(Bytes bytes, Sentence& error);
    // How many bytes of the package have come. After a break it goes on from there.
    uint64_t received() const { return received_; }
    // After the last byte: whether the package was the right one and has the program.
    bool finish(Sentence& error);

private:
    bool unpack(Bytes bytes, Sentence& error);
    bool has_space(uint64_t size, Sentence& error) const;
    bool written(bool well, const std::string& reason, Sentence& error) const;

    ReleaseFile package_;
    std::string name_, folder_;
    ArchiveStream archive_;
    Sha256 checksum_;
    FileWriter file_;
    uint64_t received_ = 0;
    bool wanted_ = false;    // the entry that is just coming
    bool found_ = false;     // all of the program has come
    bool ended_ = false;     // no more entries
};

}  // namespace beyond
