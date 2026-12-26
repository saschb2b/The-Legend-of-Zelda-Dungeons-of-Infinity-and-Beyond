// The days of the year with a look of their own. The original has one, 25 December: snow globes for pots, parcels for chests and a red cap for Link.
// The others are ours, and only the view knows them: they never throw the game's dice.

global.NovaSeasons = true;     // what the player wants
global.NovaSeasonDay = undefined;
global.NovaSnow = false;       // it is winter in the village
global.NovaFireworks = false;  // the old year ends, or the new one begins
global.NovaClock = undefined;  // the time for a test (tools/stage)

function NovaSeasons_Now() { return global.NovaClock ?? date_current_datetime(); }

function NovaSeasons_On(month, day) {
    return {xmas: month == 12 && day == 25, snow: month == 12 || (month == 1 && day <= 6), fireworks: (month == 12 && day == 31) || (month == 1 && day == 1)};
}

// Between two floors, or on the title. What stands in a room keeps its look, and Link gets his new one while nobody sees him
function NovaSeasons_Apply() {
    var today = global.NovaSeasonDay, wanted = global.NovaSeasons;
    global.NovaSnow = wanted && today.snow;
    global.NovaFireworks = wanted && today.fireworks;
    var dressed = wanted && today.xmas;
    if (dressed == global.Xmas) return;
    global.Xmas = dressed;
    LinkSprites_Load();
    with (oLink) {
        LinkSprites_Destroy();
        Link_LoadCharacterIndex();
        UpdateSprites();
    }
}

// After `oInit` has looked at the calendar. The day is that of the start, also after midnight
function NovaSeasons_Start() {
    var now = NovaSeasons_Now();
    global.NovaSeasonDay = NovaSeasons_On(date_get_month(now), date_get_day(now));
    global.NovaSeasons = ini_read_real("Preferences", "Seasons", 1) == 1;
    NovaSeasons_Apply();
}
