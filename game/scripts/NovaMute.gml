// The title and the selected player set different levels. Keep the latest one even while it cannot be heard.
global.NovaMuteMusic = false;
global.NovaMusicLevel = 1;
global.NovaFanfareLevels = [];

function NovaMute_Level(level) {
    global.NovaMusicLevel = level;
    audio_group_set_gain(audiogroup_Music, global.NovaMuteMusic ? 0 : level, 0);
}

// These cues belong to Sound effects. Leave their voices running, including fades and the time the game waits for a song to end.
function NovaMute_Fanfares() {
    static cues = [Sound_ItemGetFanfare, Sound_HeartContainer, Sound_Secret, Sound_LinkRevive,
        Sound_KinstoneFuse, Sound_KinstoneFuse2, Sound_KinstoneTreasureDrop2,
        Sound_Poker_Win1, Sound_Poker_Win2, Sound_Poker_Win3, Sound_Poker_Win4, Sound_Poker_Win5,
        Sound_SlotWin1, Sound_SlotWin2, Sound_SlotWin3, Sound_SlotWin4, Sound_ClawMachine_GotItem, Sound_ClawMachine_Lose,
        Sound_NovaPool_Won, Sound_NovaFair_Song, Sound_NovaParty, Sound_NovaWater_Notes];
    return cues;
}

// Once, after the two groups have loaded. Each cue has its own volume in the game file.
function NovaMute_Begin() {
    var cues = NovaMute_Fanfares();
    for (var i = 0; i < array_length(cues); i++) array_push(global.NovaFanfareLevels, audio_sound_get_gain(cues[i]));
    if (global.NovaMuteMusic) NovaMute_Set(true);
}

function NovaMute_Set(mute) {
    global.NovaMuteMusic = mute;
    // On the first start the options are read before the sound files. A guest reads them again after receiving a game.
    if (array_length(global.NovaFanfareLevels) == 0) return;
    NovaMute_Level(global.NovaMusicLevel);
    var cues = NovaMute_Fanfares();
    for (var i = 0; i < array_length(cues); i++) audio_sound_gain(cues[i], mute ? 0 : global.NovaFanfareLevels[i], 0);
}
