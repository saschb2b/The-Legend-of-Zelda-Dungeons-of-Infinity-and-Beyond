// The same profile and the same sounds, with two independent choices on this device.
function NovaPrivacyCheck() {
    var player = global.UserIndex, name = global.Users[player].Name;
    var fanfare = audio_sound_get_gain(Sound_ItemGetFanfare), item = audio_sound_get_gain(Sound_ItemGet);
    var music = NovaOption_Get("music"), sfx = NovaOption_Get("sfx");
    if (name == "" || fanfare <= 0 || item <= 0 || NovaOption_Get("stream_privacy") || NovaOption_Get("mute_music")) throw "unexpected starting settings";
    NovaOption_Set("mute_music", 1);
    var voice = audio_play_sound(Sound_ItemGetFanfare, 1, false);
    if (audio_sound_get_gain(Sound_ItemGetFanfare) != 0) throw "the item fanfare is still audible";
    if (!audio_is_playing(voice) || audio_sound_get_gain(Sound_ItemGet) != item) throw "lost timing or pickup sound";
    if (NovaSave_Summary(player).name != name) throw "muting the music changed the name";
    NovaOption_Set("stream_privacy", 1);
    ini_open("options.ini");
    NovaOptions_ReadDevice();
    ini_close();
    if (!NovaOption_Get("stream_privacy") || !NovaOption_Get("mute_music")) throw "a local choice was lost";
    if (NovaSave_Summary(player).name == name || global.Users[player].Name != name) throw "a private name was shown or overwritten";
    NovaOption_Set("mute_music", 0);
    if (!audio_is_playing(voice) || audio_sound_get_gain(Sound_ItemGetFanfare) != fanfare) throw "the fanfare did not return";
    if (NovaOption_Get("music") != music || NovaOption_Get("sfx") != sfx) throw "a volume changed";
    if (!NovaOption_Get("stream_privacy")) throw "unmuting the music showed names";
}
