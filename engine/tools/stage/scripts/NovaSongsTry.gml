// Songs that could get lost at a door (game/scripts/__Music.gml). "call NovaSongs_TryAll" lets the music go through every two wishes for a song or a loudness
// with 0 to 95 steps between them, and through every three of them with some of these distances, far faster than the game would. In the end the song that
// was wished last has to be heard, it alone, and as loud as it was wished after that. engine/tests/songs.py reads what comes out.
global.NovaSongs = {count: 0, wrong: 0, wishes: [
    {name: "play Castle", song: SongIndex.Castle, steps: 0}, {name: "play Fairy", song: SongIndex.Fairy, steps: 0},
    {name: "door to Castle", song: SongIndex.Castle, steps: 70}, {name: "door to Fairy", song: SongIndex.Fairy, steps: 70}, {name: "end of the star", song: SongIndex.Mines, steps: 90},
    {name: "stairs", song: SongIndex.None, steps: 80},
    {name: "quieter in 6", song: -1, loud: 0.25, steps: 6}, {name: "louder in 6", song: -1, loud: 1, steps: 6},
    {name: "quieter in 70", song: -1, loud: 0.25, steps: 70}, {name: "louder in 70", song: -1, loud: 1, steps: 70}]};

function NovaSongs_TryAll() {
    var count = array_length(global.NovaSongs.wishes);
    for (var i = 0; i < count * count * (count + 1); i++) NovaBot_Add(["", "", "do", "call", "NovaSongs_Try", string(i)]);
    NovaBot_Add(["", "", "do", "call", "NovaSongs_Tell"]);
}
function NovaSongs_Tell() {
    show_debug_message($"songs: {global.NovaSongs.count} orders of wishes, {global.NovaSongs.wrong} wrong");
    NovaSongs_Begin(global.Level.Rooms[global.CurrentRoomIndex].RoomSongIndex);
}

// One order of wishes with all distances
function NovaSongs_Try(number) {
    var wishes = global.NovaSongs.wishes, count = array_length(wishes), first = number mod count, second = number div count mod count, third = number div (count * count) - 1;
    var failed = "", from = -1, last = "";
    if (third < 0) {
        for (var gap = 0; gap <= 96; gap++) {
            var said = gap < 96 ? NovaSongs_Play([wishes[first], wishes[second]], [gap, 0]) : "";
            if (said == last) continue;
            if (last != "") failed += $" after {from}-{gap - 1} steps: {last}.";
            from = gap;
            last = said;
        }
    } else {
        static gaps = [2, 40, 69, 76, 90];
        for (var i = 0; i < array_length(gaps); i++) for (var k = 0; k < array_length(gaps); k++) {
            var said = NovaSongs_Play([wishes[first], wishes[second], wishes[third]], [gaps[i], gaps[k], 0]);
            if (said != "") failed += $" after {gaps[i]} and {gaps[k]} steps: {said}.";
        }
    }
    if (failed != "") show_debug_message($"WRONG {wishes[first].name}, {wishes[second].name}{third < 0 ? "" : ", " + wishes[third].name}:{failed}");
}

// What is wrong with the song after these wishes, or nothing
function NovaSongs_Play(order, gaps) {
    NovaSongs_Begin(SongIndex.Castle);
    NovaSongs_Steps(2);
    var song = SongIndex.Castle, loud = 1;
    for (var i = 0; i < array_length(order); i++) {
        var wish = order[i], is_coming = oMusic.State == MusicState.Waiting || (oMusic.Fade && oMusic.Fade_NextSongIndex != -1);
        if (wish.song == -1) {
            Music_Fade(wish.loud, wish.steps);
            if (!is_coming) loud = wish.loud;
        } else {
            if (wish.song != song || is_coming) loud = 1;
            song = wish.song;
            // As all of the game's own scripts ask before they lead to another song
            if (wish.steps == 0) Music_Play(song);
            else if (oMusic.SongPlaying_Index != song) Music_Fade(0, wish.steps, song);
        }
        NovaSongs_Steps(gaps[i]);
    }
    NovaSongs_Steps(120);
    global.NovaSongs.count++;
    var heard = NovaSongs_Heard(), right = global.Music_SongAsset[song].Main, name = right == noone ? "" : audio_get_name(right);
    if (heard == name && (name == "" || abs(oMusic.SongPlaying_Gain - loud) < 0.01)) return "";
    global.NovaSongs.wrong++;
    return $"{heard == "" ? "nothing" : heard} at {oMusic.SongPlaying_Gain} instead of {name == "" ? "nothing" : name} at {loud}";
}
function NovaSongs_Begin(song) {
    Music_Stop();
    oMusic.SongPlaying_Index = -1;
    Music_Play(song);
}
function NovaSongs_Steps(count) {
    with (oMusic) repeat (count) {
        if (alarm[0] > 0) {
            alarm[0]--;
            if (alarm[0] == 0) {
                alarm[0] = -1;
                event_perform(ev_alarm, 0);
            }
        }
        event_perform(ev_step, ev_step_normal);
    }
}

// The songs that one hears now, by the names of their main parts
function NovaSongs_Heard() {
    var heard = "", songs = global.Music_SongAsset;
    for (var i = 0; i < array_length(songs); i++) {
        if (!(songs[i].Intro != noone && audio_is_playing(songs[i].Intro)) && !(songs[i].Main != noone && audio_is_playing(songs[i].Main))) continue;
        var name = audio_get_name(songs[i].Main);
        if (string_pos(name, heard) == 0) heard += (heard == "" ? "" : " and ") + name;  // The letter stands there twice
    }
    return heard;
}

// The doors and warps of this floor behind which there is another song, for scenes
function NovaSongs_List() {
    var rooms = global.Level.Rooms, text = "";
    instance_activate_object(oDoor);
    instance_activate_object(oWarp);
    with (oDoor) if (ConnectedRoomIndex >= 0 && RoomIndex >= 0) text += NovaSongs_Way("door " + Location, RoomIndex, ConnectedRoomIndex);
    with (oWarp) if (RoomIndex >= 0) text += NovaSongs_Way("warp", RoomIndex, rooms[RoomIndex].Warp_DestRoomIndex);
    show_debug_message($"songs on floor {global.Level.Index}:" + text);
}
function NovaSongs_Way(name, from, to) {
    var rooms = global.Level.Rooms, songs = global.Music_SongAsset, here = rooms[from].RoomSongIndex, there = rooms[to].RoomSongIndex;
    if (here == there) return "";
    return $"\n{name} of room {from} at {x - rooms[from].x},{y - rooms[from].y} level {FloorLevel} into room {to}: {audio_get_name(songs[here].Main)} to {audio_get_name(songs[there].Main)}";
}
