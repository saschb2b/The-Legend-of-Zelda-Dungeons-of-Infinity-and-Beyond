// Sounds: GameMaker's audio_*. The rules are in sound/mixer.h.
//
// Most of these functions take the number of a sound, which stands for all of its voices, or the one that audio_play_sound gave
// to a voice.
#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

Mixer& mixer(Call& call) { return call.engine().mixer; }

Value audio_play_sound(Call& call) {
    const double gain = call.real(3, 1), start = call.real(4, 0), pitch = call.real(5, 1);
    return mixer(call).play(call.whole(0), call.real(1), call.yes(2), gain, start, pitch);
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
    {"audio_group_load", 1, 1, audio_group_load},
    {"audio_group_is_loaded", 1, 1, audio_group_is_loaded},
};

}  // namespace

void add_sound_functions(Scripts& scripts) { scripts.add(sound_functions); }

}  // namespace beyond
