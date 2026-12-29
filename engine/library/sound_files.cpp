#include "library/sound_files.h"

#include <string>

#include "core/log.h"
#include "data/media.h"

namespace beyond {

bool SoundFiles::load(int number, const Game& game, const Files& files, Mixer& mixer) {
    if (number < 0 || static_cast<size_t>(number) >= game.audio_groups.size()) return false;
    groups_.resize(game.audio_groups.size());
    Group& group = groups_[static_cast<size_t>(number)];
    if (group.is_loaded) return true;

    std::vector<Bytes> sounds;
    if (number > 0) {
        const std::string name = "audiogroup" + std::to_string(number) + ".dat";
        std::string error = "it is not there";
        if (!files.read(name, group.file) ||
            (game.from_tables && !check_media(name, {group.file.data(), group.file.size()}, error)) ||
            !read_audio_group({group.file.data(), group.file.size()}, sounds, error)) {
            log_line("%s cannot be used, so its sounds stay silent: %s", name.c_str(), error.c_str());
            group.file = {};
            return false;
        }
    }
    const std::vector<Bytes>& found = number > 0 ? sounds : game.audio;
    for (size_t i = 0; i < game.sounds.size(); i++) {
        const Game::Sound& sound = game.sounds[i];
        const size_t place = static_cast<size_t>(sound.data);
        if (sound.file_group != number || place >= found.size()) continue;
        mixer.load(static_cast<int>(i), found[place], static_cast<double>(sound.volume), sound.group);
    }
    group.is_loaded = true;
    return true;
}

}  // namespace beyond
