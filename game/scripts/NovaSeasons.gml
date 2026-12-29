// The days of the year with a look of their own. The original has one, 25 December: snow globes for pots, parcels for chests and a red cap for Link.
// The others are ours, and only the view knows them: they never throw the game's dice.
//
// The rest of the year in the village: blossoms from 20 March to the end of April, tall grass around midsummer, and leaves that turn and fall from October
// to the end of November. Between them it is as it always was. In the last week of October every pot of the game is a pumpkin.

global.NovaSeasons = true;     // what the player wants
global.NovaSeasonDay = undefined;
global.NovaSeasonDate = 0;    // for which date that was found: 1024 is 24 October
global.NovaSnow = false;       // it is winter in the village
global.NovaFireworks = false;  // the old year ends, or the new one begins
global.NovaSpring = 0;         // how far each of these has come: above 0 on its first day, 1 on its last one, and 0 on every other
global.NovaSummer = 0;
global.NovaAutumn = 0;
global.NovaPumpkins = false;
global.NovaClock = undefined;  // the time for a test (tools/stage)

function NovaSeasons_Now() { return global.NovaClock ?? date_current_datetime(); }

// Whoever wants to know how far a season is on a day finds it here.
function NovaSeasons_On(month, day) {
    return {
        xmas: month == 12 && day == 25, snow: month == 12 || (month == 1 && day <= 6), fireworks: (month == 12 && day == 31) || (month == 1 && day == 1),
        spring: NovaSeasons_Far(month, day, 3, 20, 4, 30), summer: NovaSeasons_Far(month, day, 6, 20, 7, 5), autumn: NovaSeasons_Far(month, day, 10, 1, 11, 30),
        pumpkins: month == 10 && day >= 24,
    };
}
function NovaSeasons_Far(month, day, first_month, first_day, last_month, last_day) {
    var before = [0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334];  // days of the year
    var now = before[month - 1] + day, first = before[first_month - 1] + first_day, last = before[last_month - 1] + last_day;
    return now < first || now > last ? 0 : (now - first + 1) / (last - first + 1);
}

// Between two floors, or on the title. What stands in a room keeps its look, and Link gets his new one while nobody sees him
function NovaSeasons_Apply() {
    var today = global.NovaSeasonDay, wanted = global.NovaSeasons;
    global.NovaSnow = wanted && today.snow;
    global.NovaFireworks = wanted && today.fireworks;
    global.NovaSpring = wanted ? today.spring : 0;
    global.NovaSummer = wanted ? today.summer : 0;
    global.NovaAutumn = wanted ? today.autumn : 0;
    global.NovaPumpkins = wanted && today.pumpkins;
    var dressed = wanted && today.xmas;
    if (dressed == global.Xmas) return;
    global.Xmas = dressed;
    LinkSprites_Load();
    with (oLink) {
        LinkSprites_Destroy();
        Link_LoadCharacterIndex();
        UpdateSprites();
    }
    var others = NovaParty_Others();
    for (var i = 0; i < array_length(others); i++) with (others[i]) UpdateSprites();
}

// Between two floors the calendar counts again: some let their device sleep for weeks and never end the program. 25 December stays as it was at the start, because the game has other
// rooms on it.
function NovaSeasons_Continue() {
    var now = NovaSeasons_Now(), date = date_get_month(now) * 100 + date_get_day(now), xmas = global.NovaSeasonDay.xmas;
    if (date != global.NovaSeasonDate) {
        global.NovaSeasonDate = date;
        global.NovaSeasonDay = NovaSeasons_On(date div 100, date mod 100);
        global.NovaSeasonDay.xmas = xmas;
    }
    NovaSeasons_Apply();
}

// After `oInit` has looked at the calendar
function NovaSeasons_Start() {
    var now = NovaSeasons_Now();
    global.NovaSeasonDate = date_get_month(now) * 100 + date_get_day(now);
    global.NovaSeasonDay = NovaSeasons_On(date_get_month(now), date_get_day(now));
    global.NovaSeasons = ini_read_real("Preferences", "Seasons", 1) == 1;
    NovaSeasons_Apply();
}
