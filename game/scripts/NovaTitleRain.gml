// The rain that one hears where the place of the title is seen. It sets in with the one in the picture, lies under the music of the title and of the
// menu, and goes on while the camera flies into the game. It is as loud as in the first room (oIntro), where the game has its own.

#macro NovaTitleRain_Loud 0.3

global.NovaTitleRain = noone;

// It comes, or goes on, and is as loud as it gets after so many steps
function NovaTitleRain_Begin(steps) {
    if (!audio_is_playing(global.NovaTitleRain)) global.NovaTitleRain = audio_play_sound(Sound_Rain, 1, true, 0);
    audio_sound_gain(global.NovaTitleRain, NovaTitleRain_Loud, steps * 1000 / 60);
}

function NovaTitleRain_Fade(steps) { audio_sound_gain(global.NovaTitleRain, 0, steps * 1000 / 60); }

function NovaTitleRain_End() { audio_stop_sound(global.NovaTitleRain); }
