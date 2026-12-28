// What time it is. The adventure begins at midnight, in the storm, and an hour of its world is six minutes of playing. So whoever hurries comes to the village at
// first light, most people in the morning, and while they go from shop to shop the shadows wander. The clock is the time that the game counts anyway, without its
// pauses, and saves with the adventure. Only the view looks at it (engine/view/hours.h): nothing opens, closes or costs more by it, and nobody says a word.

#macro NovaHours_Long 360000000  // one of them, in millionths of a second

global.NovaHour = 12;            // so many have gone by since that midnight
global.NovaAdventure = 0;        // which adventure this is. That decides about its weather, so the game's dice are left alone
global.NovaHourSet = undefined;  // the time for a test (tools/stage), and for who shows the game without playing it (NovaBench)

// Once an adventure begins, or goes on. A save from before there were hours has no number, and the weather is always fine there
function NovaHours_Begin(save) {
    if (global.NovaAdventure < 0) return;  // a test has asked for a shower (tools/stage)
    // Whoever sets the time wants the same picture every time, so the weather is fine.
    if (global.NovaHourSet != undefined) global.NovaAdventure = 0;
    else global.NovaAdventure = is_struct(save) ? save[$ "NovaAdventure"] ?? 0 : floor(NovaSeasons_Now() * 86400);
}

// After everybody has moved. The game takes a pause off when that is over, so until then the time is that of its beginning
function NovaHours_Step() {
    if (global.NovaHourSet != undefined) {
        global.NovaHour = global.NovaHourSet;
        return;
    }
    var now = global.Time_PausedStart == -1 ? get_timer() : global.Time_PausedStart;
    global.NovaHour = (now - global.Time_PlayingStart - global.Time_PausedTotal + global.Time_PlayingTotalSaved) / NovaHours_Long;
}
