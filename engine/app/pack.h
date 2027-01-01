// The file with our additions to the game (docs/ADDITIONS.md): inside the program, if it was built with -DBEYOND_PACK=FILE, or on
// the disk.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "app/options.h"
#include "core/archive.h"
#include "core/bytes.h"

namespace beyond {

class Pack {
public:
    // Takes the first that is there: the file that --additions names, the one inside the program, beyond.pack in the folder with the
    // game, beyond.pack beside the program.
    void open(const Options& options);
    // They stay as long as this object. Empty without a pack, then missing() says where it was looked for.
    bool has() const { return size_ > 0; }
    Bytes bytes() const { return bytes_; }
    uint64_t size() const { return size_; }
    const Archive::Read& read() const { return read_; }
    // For messages about it.
    const std::string& name() const { return name_; }
    const std::string& missing() const { return missing_; }

private:
    std::string name_, missing_;
    std::vector<uint8_t> file_;
    Bytes bytes_;
    uint64_t size_ = 0;
    Archive::Read read_;
};

// The one inside the program, empty if there is none.
Bytes own_pack();

}  // namespace beyond
