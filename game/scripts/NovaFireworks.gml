// What one hears of the fireworks on the last and on the first day of the year (NovaSeasons.gml). They open far away over the castle, so it comes later
// than their light, dull and soft. The HD-2D view shows them and knows when it arrives. In the flat view there are none.

// So many steps ago the new year has begun, below 0 if it has not. For ten minutes the view shows more of them (view/fireworks.h)
global.NovaMidnight = -1;

// The day is that of the start, but the hour is that of now. It counts evenly, because the view works out from it where every spark is, and follows the
// clock only where the two are too far apart: after a rest of the device, or if that is too slow for all steps
function NovaFireworks_Count() {
    var now = NovaSeasons_Now(), since = date_get_month(now) == 1 && date_get_day(now) == 1 ? floor(frac(now) * 86400) * 60 : -1;
    var next = global.NovaMidnight + 1;
    global.NovaMidnight = since >= 0 && next > 0 && abs(next - since) < 180 ? next : since;
}

// Called in every step of the title, of the menu and of the game. `time` is the clock of the place behind the first two. In the game the view has its own
function NovaFireworks_Listen(time = undefined) {
    if (!global.NovaFireworks || (time == undefined && global.NovaFlight != undefined)) return;
    NovaFireworks_Count();
    var heard = NovaHD_Heard(time);
    if (heard == undefined) return;
    static sounds = [Sound_NovaFirework1, Sound_NovaFirework2, Sound_NovaFirework3, Sound_NovaFirework_Crackle];
    audio_play_sound(sounds[heard[0]], 1, false, heard[1], 0, heard[2]);
}
