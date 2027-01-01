// One shower, in four parts. The voices carry the fades of the title, the first room and the village.
// The sounds themselves follow the wind and the ground. That way the two can change at the same time.
function NovaRain_Sounds() {
    static parts = [Sound_Rain, Sound_NovaRainLeaves, Sound_NovaRainGrass, Sound_NovaRainGround];
    return parts;
}

function NovaRain_Play(loud) {
    var parts = NovaRain_Sounds(), voices = [];
    for (var i = 0; i < array_length(parts); i++) voices[i] = audio_play_sound(parts[i], 1, true, loud);
    return voices;
}

function NovaRain_Plays(voices) {
    if (!is_array(voices)) return false;
    for (var i = 0; i < array_length(voices); i++) if (audio_is_playing(voices[i])) return true;
    return false;
}

function NovaRain_Gain(voices, loud, ms) {
    if (!is_array(voices)) return;
    for (var i = 0; i < array_length(voices); i++) audio_sound_gain(voices[i], loud, ms);
}

function NovaRain_Stop(voices) {
    if (!is_array(voices)) return;
    for (var i = 0; i < array_length(voices); i++) audio_stop_sound(voices[i]);
}

// Follow the place in the picture every tenth of a second. Let one change run into the next.
// All four sounds start at 0.4. Volume of sound effects and the listener's own volume stay with the mixer.
function NovaRain_Listen(time = undefined) {
    if (time == undefined && (global.NovaFlight != undefined || global.NovaReturn != undefined)) return;
    static wait = 0;
    if (wait > 0) {
        wait--;
        return;
    }
    wait = 5;
    // After the castle the first storm never comes back. Give back its voices once the stairs have faded it out.
    if (time == undefined && is_array(global.RainSound) && global.Level.Index > DungeonLevel.Castle && audio_sound_get_gain(global.RainSound[0]) <= 0) {
        NovaRain_Stop(global.RainSound);
        global.RainSound = noone;
    }
    if (!audio_is_playing(Sound_Rain)) return;
    var parts = NovaRain_Sounds(), levels = NovaHD_RainMix(time);
    for (var i = 0; i < array_length(parts); i++) audio_sound_gain(parts[i], 0.4 * levels[i], 180);
}
