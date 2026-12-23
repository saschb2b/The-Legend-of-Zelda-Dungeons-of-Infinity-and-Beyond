// The files of the game's sounds, in groups. Group 0 lies in the game file and in the pack of our additions, every other one in a
// file of its own: audiogroup1.dat, audiogroup2.dat …
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "data/game.h"
#include "sound/mixer.h"
#include "system/files.h"

namespace beyond {

class SoundFiles {
public:
    // Hands the sounds of a group over to the mixer, which plays them from the bytes that stay here. False if the file is not
    // there or damaged, then these sounds stay silent. Only the first call for a group does something.
    bool load(int group, const Game& game, const Files& files, Mixer& mixer);
    bool is_loaded(int group) const { return static_cast<size_t>(group) < groups_.size() && groups_[static_cast<size_t>(group)].is_loaded; }

private:
    struct Group {
        bool is_loaded = false;
        std::vector<uint8_t> file;  // nothing for group 0
    };
    std::vector<Group> groups_;
};

}  // namespace beyond
