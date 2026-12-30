// Sounds: GameMaker's audio_*. The rules are in sound/mixer.h.
//
// Most of these functions take the number of a sound, which stands for all of its voices, or the one that audio_play_sound gave
// to a voice.
#include <algorithm>
#include <utility>

#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

Mixer& mixer(Call& call) { return call.engine().mixer; }

// Each of them has a device of his own, and a friend is in another room: what he does there plays here as well, so that a script that asks for it is told the same on all of them.
// But nobody hears it.
bool is_elsewhere(Call& call, int number) {
    const Engine& engine = call.engine();
    const Sight& sight = engine.sight;
    const int now = engine.world.party.now(), quiet = sight.looks[static_cast<size_t>(now)].quiet;
    if (quiet < 0 || sight.only < 0 || !engine.world.party.on() || now == sight.only) return false;
    const std::vector<Game::Sound>& sounds = engine.game.sounds;
    return number >= 0 && static_cast<size_t>(number) < sounds.size() && sounds[static_cast<size_t>(number)].group == quiet;
}

Value audio_play_sound(Call& call) {
    // A passing sound belongs to a step we missed. A loop will still be heard when we arrive.
    const auto* packets = call.engine().session.packets();
    const bool past = !call.yes(2) && packets && packets->catching_up();
    const double gain = past || is_elsewhere(call, call.whole(0)) ? 0 : call.real(3, 1), start = call.real(4, 0), pitch = call.real(5, 1);
    // From behind the player one hears where somebody is. From above everything comes from the middle, as the game has it.
    const Instance* const self = call.instance();
    return mixer(call).play(call.whole(0), call.real(1), call.yes(2), gain, start, pitch, self ? call.engine().hd_view.side_of(*self) : 0);
}

Value custom_can_play(Call& call) {
    const auto path = call.text(0).view();
    std::vector<uint8_t> header;
    return path.substr(0, 6) == "Music/" && call.engine().files.read_custom_prefix(path, header, kMusicHeader) && music_header({header.data(), header.size()});
}

Value custom_play(Call& call) {
    Engine& engine = call.engine();
    const auto& groups = engine.game.audio_groups;
    const auto music = std::find(groups.begin(), groups.end(), "audiogroup_Music");
    const auto& path = call.text(0);
    std::vector<uint8_t> file;
    if (music == groups.end() || path.view().substr(0, 6) != "Music/" || !engine.files.read_custom(path.view(), file, Mixer::kMusicLimit)) return -1;
    return engine.mixer.play_music(std::move(file), int(music - groups.begin()));
}

Value audio_stop_sound(Call& call) {
    mixer(call).stop(call.whole(0));
    return {};
}

Value audio_stop_all(Call& call) {
    mixer(call).stop_all();
    return {};
}

Value audio_pause_sound(Call& call) {
    mixer(call).pause(call.whole(0));
    return {};
}

Value audio_resume_sound(Call& call) {
    mixer(call).resume(call.whole(0));
    return {};
}

Value audio_is_playing(Call& call) { return mixer(call).is_playing(call.whole(0)) ? 1 : 0; }

// --- Loudness --------------------------------------------------------------------------------------------------------

Value audio_sound_gain(Call& call) {
    mixer(call).set_gain(call.whole(0), call.real(1), call.real(2));
    return {};
}

Value audio_sound_get_gain(Call& call) { return mixer(call).gain(call.whole(0)); }

Value audio_group_set_gain(Call& call) {
    mixer(call).set_group_gain(call.whole(0), call.real(1), call.real(2));
    return {};
}

// What comes back from the walls (sound/echo.h): after so many seconds, and how loud. And which sounds do
Value sound_echo(Call& call) {
    mixer(call).set_echo(call.real(0), call.real(1));
    return {};
}

Value sound_echoes(Call& call) {
    mixer(call).set_echoes(call.whole(0), call.real(1) > 0.5);
    return {};
}

// The first argument is a listener, and there is only one.
Value audio_set_master_gain(Call& call) {
    mixer(call).set_master_gain(call.real(1));
    return {};
}

Value audio_get_master_gain(Call& call) { return mixer(call).master_gain(); }

// --- What there is ---------------------------------------------------------------------------------------------------

const Game::Sound* find_sound(Call& call) {
    const std::vector<Game::Sound>& sounds = call.engine().game.sounds;
    const size_t number = static_cast<size_t>(call.whole(0));
    return number < sounds.size() ? &sounds[number] : nullptr;
}

Value audio_exists(Call& call) { return find_sound(call) || mixer(call).is_playing(call.whole(0)) ? 1 : 0; }

Value audio_get_name(Call& call) {
    const Game::Sound* sound = find_sound(call);
    return sound ? sound->name : "<undefined>";
}

Value audio_sound_length(Call& call) { return mixer(call).length(call.whole(0)); }

Value audio_group_load(Call& call) {
    Engine& engine = call.engine();
    return engine.sound_files.load(call.whole(0), engine.game, engine.files, engine.mixer) ? 1 : 0;
}

Value audio_group_is_loaded(Call& call) { return call.engine().sound_files.is_loaded(call.whole(0)); }

const Function sound_functions[] = {
    {"audio_play_sound", 3, 7, audio_play_sound},
    {"NovaCustom_Play", 1, 1, custom_play},
    {"NovaCustom_CanPlay", 1, 1, custom_can_play},
    {"audio_stop_sound", 1, 1, audio_stop_sound},
    {"audio_stop_all", 0, 0, audio_stop_all},
    {"audio_pause_sound", 1, 1, audio_pause_sound},
    {"audio_resume_sound", 1, 1, audio_resume_sound},
    {"audio_is_playing", 1, 1, audio_is_playing},
    {"audio_sound_gain", 3, 3, audio_sound_gain},
    {"audio_sound_get_gain", 1, 1, audio_sound_get_gain},
    {"audio_group_set_gain", 3, 3, audio_group_set_gain},
    {"audio_set_master_gain", 2, 2, audio_set_master_gain},
    {"audio_get_master_gain", 1, 1, audio_get_master_gain},
    {"audio_exists", 1, 1, audio_exists},
    {"audio_get_name", 1, 1, audio_get_name},
    {"audio_sound_length", 1, 1, audio_sound_length},
    {"NovaSound_Echo", 2, 2, sound_echo},
    {"NovaSound_Echoes", 2, 2, sound_echoes},
    {"audio_group_load", 1, 1, audio_group_load},
    {"audio_group_is_loaded", 1, 1, audio_group_is_loaded},
};

}  // namespace

void add_sound_functions(Scripts& scripts) { scripts.add(sound_functions); }

}  // namespace beyond
