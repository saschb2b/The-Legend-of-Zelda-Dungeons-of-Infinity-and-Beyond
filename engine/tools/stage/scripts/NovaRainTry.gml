// "call NovaRain_Tell" in a scene. The levels of all four sounds after the wind and the place, before the whole shower fades.
// A dash means that the part has stopped. A door or a gust should change the levels without starting the shower again.
function NovaRain_Tell() {
    var parts = NovaRain_Sounds(), levels = "";
    for (var i = 0; i < array_length(parts); i++) {
        levels += " " + (audio_is_playing(parts[i]) ? string_format(audio_sound_get_gain(parts[i]), 1, 3) : "-");
    }
    show_debug_message("[rain] trees leaves grass ground" + levels);
}
