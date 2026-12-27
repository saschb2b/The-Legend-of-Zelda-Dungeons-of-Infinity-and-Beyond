// Every room has its song, and it changes at a door, in a house and at a warp. 200 steps after Link has come into a room this looks once whether the song
// is there, as loud as it should be, and says so if it is not. Somebody may have a song of his own: then it waits until that is over. It waits for a song
// that is just getting louder or quieter too, but not for ever.
function NovaBot_Songs(frame) {
    static floor_index = -1, room_index = -1, since = 0, song = -1, is_told = false;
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
    // Its first part may have ended in this very step, and the game begins the second only after this look
    var heard = NovaSongs_Heard(), is_between = heard == "" && oMusic.SongPlaying_Intro;
    if ((oMusic.Fade || oMusic.State == MusicState.Waiting || is_between) && frame - since < 320) return;
    is_told = true;
    // In a house that has the song of the street it is only quieter
    var loud = oLink.House_Inside && global.Level.Rooms[oLink.House_OldRoomIndex].RoomSongIndex == song ? 0.25 : 1;
    var right = audio_get_name(global.Music_SongAsset[song].Main);
    if (heard == right && abs(oMusic.SongPlaying_Gain - loud) < 0.01) return;
    show_debug_message($"[song] {frame} floor {floor_index} room {room_index}: {heard == "" ? "nothing" : heard} at {oMusic.SongPlaying_Gain} instead of {right} at {loud}");
}

// The star, a dead boss, the old lady's letter, the fairy who grants a wish, a game in the arcade, the menu, a curse, his death and the end. On the stairs
// and in the tent nothing is heard
function NovaBot_HasOwnSong() {
    var room_song = global.Level.Rooms[global.CurrentRoomIndex].RoomSongIndex, song = oMusic.SongPlaying_Index;
    return oLink.StarActive || oMusic.Mute || global.LinkDead || global.Paused || oLink.State == LinkState.VideoGame || oLink.State == LinkState.Descending
        || global.SaveLevel || instance_exists(oMenu_Game)
        || song == SongIndex.Village_Letter || room_song == SongIndex.WishRoom || (oMusic.State == MusicState.Stopped && (song == -1 || song == SongIndex.Boss || song == SongIndex.Boss_Final));
}
