// The showers that the view shows in the village now and then (engine/view/hours.h) are heard as well: the game's own rain, much softer than the storm of the first
// night. It lies under the music, and one hears less of it in a house. The flat view has no weather, and snow falls without a sound.

#macro NovaShower_Loud 0.15
#macro NovaShower_Slow 400  // milliseconds, for a door that opens or closes

global.NovaShower = noone;
global.NovaShowerLoud = 0;

function NovaShower_Step() {
    var loud = NovaHD_Rain() * NovaShower_Loud, falls = NovaRain_Plays(global.NovaShower);
    if (loud <= 0 && !falls) return;
    if (!falls) {
        global.NovaShower = NovaRain_Play(0);
        global.NovaShowerLoud = 0;
    }
    if (loud != global.NovaShowerLoud) NovaRain_Gain(global.NovaShower, loud, NovaShower_Slow);
    global.NovaShowerLoud = loud;
    if (loud <= 0 && audio_sound_get_gain(global.NovaShower[0]) <= 0) NovaRain_Stop(global.NovaShower);
}
