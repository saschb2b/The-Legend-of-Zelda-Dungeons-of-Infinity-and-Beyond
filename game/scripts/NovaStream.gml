// The same adventure that Pause describes, with no names of players or files. The engine keeps this computer's session outside the adventure.
function NovaStream_Start(fresh) {
    if (NovaStream_On() && !NovaBench_Runs() && global.NovaOpenGame == undefined && beyond_party_now() == 0) NovaStream_Begin(fresh);
}

function NovaStream_Step() {
    if (!NovaStream_On() || beyond_party_now() != 0 || NovaBench_Runs() || global.NovaOpenGame != undefined) return;
    if (!is_struct(global.Level) || !instance_exists(oHUD)) return;
    var here = global.Level.Index, bosses = oHUD.BossesDefeated;
    // Records are the host's. The one-life record says nothing about a save with room retries.
    var best = global.NovaExplorer || beyond_party_only() > 0 ? 0 : NovaPlayer_Stat(global.UserIndex, Stat.BestTime);
    if (!NovaStream_Changed(here, bosses, global.NovaExplorer, best)) return;
    var values = NovaChallenges_Join(global.ChallengeOptions, global.Challenges);
    var path = NovaChallenges_Label(NovaChallenges_Preset(values, global.NovaExplorer));
    var deepest = NovaStream_Deepest();
    NovaStream_Show(here > 0 ? Say("menus.floor", {number: here}) : "", NovaFloor_Name(here), path, NovaStream_Rules(values),
        Say("options.stream_attempt", {number: NovaStream_Attempts()}), deepest > 0 ? Say("options.stream_deepest", {number: deepest}) : "",
        Say("menus.players.bosses", {number: bosses}), best > 0 ? Say("menus.players.records.best_time") + " " + Time_Str(best) : "");
}

function NovaStream_Rules(values) {
    var lines = [];
    for (var i = 0; i < NovaChallengeCount; i++) {
        if (values[i] == 0) continue;
        var rule = global.NovaChallenges[i];
        array_push(lines, i < ChallengeOptionCount ? rule.label + " " + rule.values[values[i]] : rule.label);
    }
    return string_join_ext("\n", lines);
}

// The 4:3 room has a quarter of a wide picture beside it for the stream.
function NovaStream_Sample(left, top, wide, high) {
    var room_w = wide * 0.75;
    NovaModel_Draw(left + (NovaStream_On() ? 0 : wide / 8), top, room_w, high, NovaModelRoomH);
    if (!NovaStream_On()) return;
    var x = left + room_w + 1, w = wide - room_w - 2;
    NovaUI_Panel(x, top + 1, w, high - 2);
    NovaUI_Icon(sHUD_Map, 1, x + w / 2 - 6, top + high * 0.25 - 10, 12);
    NovaUI_Text(x + w / 2, top + high * 0.25 + 2, "9", 0.66, NovaGold, 0.5);
    NovaUI_Line(x + 3, top + high * 0.5, w - 6);
    NovaUI_Icon(sHUD_Crystal, 1, x + w / 2 - 6, top + high * 0.75 - 10, 12);
    NovaUI_Text(x + w / 2, top + high * 0.75 + 2, "2", 0.66, NovaCream, 0.5);
}
