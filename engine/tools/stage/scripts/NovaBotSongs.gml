// Every room has its song, and it changes at a door, in a house and at a warp. 200 steps after Link has come into a room this looks once whether the song
// is there, as loud as it should be, and says so if it is not. Somebody may have a song of his own: then it waits until that is over. It waits for a song
// that is just getting louder or quieter too, but not for ever.
function NovaBot_Songs(frame) {
    static floor_index = -1, room_index = -1, since = 0, song = -1, is_told = false, silent = 0;
    if (!instance_exists(oLink) || !instance_exists(oMusic) || !is_struct(global.Level) || global.CurrentRoomIndex < 0) return;  // no floor on the way to the title
    if (room_index != global.CurrentRoomIndex || floor_index != global.Level.Index) {
        floor_index = global.Level.Index;
        room_index = global.CurrentRoomIndex;
        since = frame;
        is_told = false;
        song = global.Level.Rooms[room_index].RoomSongIndex;  // It becomes another one when somebody takes the last fairy, but not before he leaves
    }
    if (NovaBot_HasOwnSong()) {
        since = frame;
        is_told = false;
    }
    if (is_told || frame - since < 200) return;
    // Its first part may have ended in this very step, and the game begins the second only after this look. That can come at any time
    var heard = NovaSongs_Heard();
    silent = heard == "" && oMusic.SongPlaying_Intro ? silent + 1 : 0;
    if ((silent > 0 && silent < 4) || ((oMusic.Fade || oMusic.State == MusicState.Waiting || silent > 0) && frame - since < 320)) return;
    is_told = true;
    // In a house that has the song of the street it is only quieter
    var loud = oLink.House_Inside && global.Level.Rooms[oLink.House_OldRoomIndex].RoomSongIndex == song ? 0.25 : 1;
    var right = audio_get_name(global.Music_SongAsset[song].Main);
    if (heard == right && abs(oMusic.SongPlaying_Gain - loud) < 0.01) return;
    show_debug_message($"[song] {frame} floor {floor_index} room {room_index}: {heard == "" ? "nothing" : heard} at {oMusic.SongPlaying_Gain} instead of {right} at {loud}");
}

// The star, a dead boss, the crystals before the last door, the old lady's letter, the fairy who grants a wish, a game in the arcade, the menu, a curse, his death and the end. On the stairs,
// in the tent and on the way from the menu nothing is heard. What two heroes do for it counts for both, and so does the short song when one of them gets up
function NovaBot_HasOwnSong() {
    var room_song = global.Level.Rooms[global.CurrentRoomIndex].RoomSongIndex, song = oMusic.SongPlaying_Index;
    var is_his = NovaParty_IsOn() && global.NovaParty.sings > 0, heroes = NovaParty_IsOn() ? global.NovaParty.heroes : [oLink.id];
    for (var i = 0; i < array_length(heroes); i++) with (heroes[i]) is_his |= StarActive || State == LinkState.VideoGame || State == LinkState.Descending;
    with (oCrystalEnd) is_his |= Setup;
    return is_his || global.NovaFlight != undefined || oMusic.Mute || global.LinkDead || global.Paused || global.SaveLevel || instance_exists(oMenu_Game)
        || song == SongIndex.Village_Letter || room_song == SongIndex.WishRoom || (oMusic.State == MusicState.Stopped && (song == -1 || song == SongIndex.Boss || song == SongIndex.Boss_Final));
}
