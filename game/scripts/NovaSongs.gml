// The same tune plays in several places. Folders follow the place, so the music can change on the stairs too.
global.NovaSongPlaces = ["Forest", "Castle", "Basement", "Prison", "Catacombs", "Sewers", "Cave", "SandLair", "Ruins", "WaterTemple",
                         "Mines", "MountainLair", "Fortress", "LastHall"];

function NovaSongs_Scan(check = false) {
    var custom = global.NovaCustom;
    custom.tracks = {};
    custom.next_song = {};
    custom.songs = 0;
    if (NovaCustom_Mode() == 0) return;
    var more = ["Village", "Shop", "Pub", "Arcade", "Fairy", "GemPond", "WishRoom", "Boss", "LastBoss", "Everywhere"];
    for (var i = 0; i < array_length(global.NovaSongPlaces) + array_length(more); i++) {
        var place = i < array_length(global.NovaSongPlaces) ? global.NovaSongPlaces[i] : more[i - array_length(global.NovaSongPlaces)];
        var folder = "Music/" + place, files = NovaCustom_List(folder), count = array_length(files);
        // Only open the files on request. On a slow card the title screen need not wait for a whole collection.
        if (check) {
            for (var j = 0; j < array_length(files); j++) {
                if (NovaCustom_CanPlay(folder + "/" + files[j])) continue;
                NovaCustom_Skip(folder + "/" + files[j]);
                count--;
            }
        }
        custom.tracks[$ place] = count;
        custom.songs += count;
    }
}

function NovaSongs_Place(song, level) {
    switch (song) {
        case SongIndex.Village: return "Village";
        case SongIndex.Village_Store: return "Shop";
        case SongIndex.Village_Pub: return "Pub";
        case SongIndex.Village_Arcade: return "Arcade";
        case SongIndex.Fairy: return "Fairy";
        case SongIndex.GemPond: return "GemPond";
        case SongIndex.WishRoom: return "WishRoom";
        case SongIndex.Boss: return "Boss";
        case SongIndex.Boss_Final_Hallway: return "LastHall";
        case SongIndex.Boss_Final: return "LastBoss";
    }
    if (level >= 0 && level < array_length(global.NovaSongPlaces) && global.Music_LevelSongIndex[level] == song)
        return global.NovaSongPlaces[level];
    // The castle starts to play while the hero is still outside.
    if (song == SongIndex.Castle) return "Castle";
    return "";
}

function NovaSongs_Ordinary(place) {
    return place != "Boss" && place != "LastHall" && place != "LastBoss";
}

function NovaSongs_Wanted(song, level = -1) {
    var custom = global.NovaCustom;
    if (!custom.music || custom.songs == 0) return "";
    if (level == -1 && is_struct(global.Level)) level = global.Level.Index;
    var place = NovaSongs_Place(song, level);
    if (place == "") return "";
    if (custom.tracks[$ place] > 0 || (NovaSongs_Ordinary(place) && custom.tracks[$ "Everywhere"] > 0)) return place;
    return "";
}

// The names never enter a save or an invitation. Go round in filename order without touching the adventure's random numbers.
function NovaSongs_From(place) {
    var custom = global.NovaCustom;
    if (custom.tracks[$ place] == 0) return -1;
    var folder = "Music/" + place, files = NovaCustom_List(folder), first = custom.next_song[$ place] ?? 0;
    for (var i = 0; i < array_length(files); i++) {
        var index = (first + i) mod array_length(files);
        var voice = NovaCustom_Play(folder + "/" + files[index]);
        if (voice < 0) {
            show_debug_message("Skipped Custom/" + folder + "/" + files[index]);
            continue;
        }
        custom.next_song[$ place] = (index + 1) mod array_length(files);
        return voice;
    }
    return -1;
}

// Inside oMusic. Keep the original cue and its timing, volume and fades.
function NovaSongs_StartVoice() {
    NovaSong = false;
    if (NovaPlace != "") {
        var voice = NovaSongs_From(NovaPlace);
        if (voice < 0 && NovaSongs_Ordinary(NovaPlace)) voice = NovaSongs_From("Everywhere");
        if (voice >= 0) {
            SongPlaying_Inst = voice;
            SongPlaying_Intro = false;
            NovaSong = true;
            return;
        }
    }
    var asset = SongPlaying_Intro ? SongPlaying_Asset : SongIndexAssets.Main;
    SongPlaying_Inst = audio_play_sound(asset, 1, !SongPlaying_Intro);
}
