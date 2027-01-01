// The rain that one hears where the place of the title is seen. It sets in with the one in the picture, lies under the music of the title and of the
// menu, and goes on while the camera flies into the game. It is as loud as in the first room (oIntro), where the game has its own.

#macro NovaTitleRain_Loud 0.3

global.NovaTitleRain = noone;

// It comes, or goes on, and is as loud as it gets after so many steps
function NovaTitleRain_Begin(steps) {
    if (!NovaRain_Plays(global.NovaTitleRain)) global.NovaTitleRain = NovaRain_Play(0);
    NovaRain_Gain(global.NovaTitleRain, NovaTitleRain_Loud, steps * 1000 / 60);
}

function NovaTitleRain_Fade(steps) { NovaRain_Gain(global.NovaTitleRain, 0, steps * 1000 / 60); }

function NovaTitleRain_End() { NovaRain_Stop(global.NovaTitleRain); }
