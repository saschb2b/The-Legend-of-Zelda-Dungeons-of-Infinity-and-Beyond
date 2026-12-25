// What one hears of the fireworks on the last and on the first day of the year (NovaSeasons.gml). They open far away over the castle, so it comes later
// than their light, dull and soft. The HD-2D view shows them and knows when it arrives. In the flat view there are none.

// Called in every step of the title, of the menu and of the game. `time` is the clock of the place behind the first two. In the game the view has its own
function NovaFireworks_Listen(time = undefined) {
    if (!global.NovaFireworks || (time == undefined && global.NovaFlight != undefined)) return;
    var heard = NovaHD_Heard(time);
    if (heard == undefined) return;
    static sounds = [Sound_NovaFirework1, Sound_NovaFirework2, Sound_NovaFirework3, Sound_NovaFirework_Crackle];
    audio_play_sound(sounds[heard[0]], 1, false, heard[1], 0, heard[2]);
}
