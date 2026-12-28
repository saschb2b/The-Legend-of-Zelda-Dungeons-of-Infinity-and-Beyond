// How many pictures a second there are at most: one row in Options > Display. Its first value is the display's own rate, which is no limit. The others are those
// below it. Whatever is not drawn keeps a device cooler and its fans quieter. The game has 60 steps a second with all of them (engine/app/between_steps.cpp).

global.NovaLimit = {wish: 0, rate: 0};  // wish: pictures a second, 0 for those of the display. rate: what NovaWindow_Rate said last

function NovaLimit_All() {
    static limits = [120, 90, 60, 30];
    return limits;
}

function NovaLimit_Load() {
    var wish = ini_read_real("Display", "FrameLimit", 0);
    global.NovaLimit.wish = array_contains(NovaLimit_All(), wish) ? wish : 0;
    NovaWindow_SetLimit(global.NovaLimit.wish);
}

function NovaLimit_Choose(place) {
    global.NovaLimit.wish = NovaLimit_Values()[place];
    NovaWindow_SetLimit(global.NovaLimit.wish);
    NovaOption_Write("Display", "FrameLimit", global.NovaLimit.wish);
}

// Like the rows beside it this one only changes between two steps
function NovaLimit_Look() { global.NovaLimit.rate = NovaWindow_Rate(); }

// Most displays of which nobody knows the rate have 60
function NovaLimit_Rate() { return global.NovaLimit.rate > 0 ? global.NovaLimit.rate : 60; }

function NovaLimit_Values() {
    var values = [0], limits = NovaLimit_All();
    for (var i = 0; i < array_length(limits); i++) {
        if (limits[i] < NovaLimit_Rate()) array_push(values, limits[i]);
    }
    return values;
}

function NovaLimit_Names() {
    var names = array_map(NovaLimit_Values(), function(value) { return string(value); });
    names[0] = global.NovaLimit.rate > 0 ? string(global.NovaLimit.rate) : Say("options.frame_limit.display");
    return names;
}

// A limit that this display does not reach holds nothing back here. It stays for a faster one
function NovaLimit_Place() { return max(0, array_get_index(NovaLimit_Values(), global.NovaLimit.wish)); }
function NovaLimit_Rows(complete) { return complete || array_length(NovaLimit_Values()) > 1 ? ["frame_limit"] : []; }

// For the picture beside it (NovaSmooth_DrawSample): so many pictures for a step of the game
function NovaLimit_Pictures() {
    var place = NovaLimit_Place();
    return (place == 0 ? NovaLimit_Rate() : NovaLimit_Values()[place]) / 60;
}
