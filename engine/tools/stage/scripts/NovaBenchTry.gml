// Other places for the benchmark (NovaBenchScenes.gml), from bench.json in the folder of the saves. So they are looked for without a new build
function NovaBench_Try() {
    var file = file_text_open_read("bench.json"), text = "";
    while (!file_text_eof(file)) text += file_text_readln(file);
    file_text_close(file);
    var scenes = json_parse(text);
    for (var i = 0; i < array_length(scenes); i++) {
        if (!is_real(scenes[i].floor)) scenes[i].floor = undefined;
        else for (var j = 0; j < array_length(scenes[i].foes); j++) scenes[i].foes[j][0] = asset_get_index(scenes[i].foes[j][0]);
    }
    NovaBench_Begin();
    global.NovaBench.scenes = scenes;
}

// For whoever compares two journeys: once in so many steps everything in the room of the hero, and where it is
global.NovaBenchWatched = 0;
function NovaBench_Watch(every) { global.NovaBenchWatched = every; }
function NovaBench_Tell() {
    if (global.NovaBenchWatched == 0 || !NovaBench_Runs()) return;
    var run = global.NovaBench;
    if (run.part != NovaBenchPart.Shown || run.time mod global.NovaBenchWatched != 0) return;
    var place = global.Level.Rooms[global.CurrentRoomIndex], text = "";
    with (all) {
        var across = x - place.x, down = y - place.y;
        if (across >= 0 && down >= 0 && across < place.width && down < place.height) text += $" {object_get_name(object_index)} {string_format(across, 1, 2)} {string_format(down, 1, 2)} {string_format(image_index, 1, 1)};";
    }
    show_debug_message($"watched {run.place} {run.time}:{text}");
}

// The rooms of a floor that the benchmark could go to: their numbers, sizes and templates
function NovaBench_Rooms() {
    var text = "";
    for (var i = 0; i < global.Level.RoomCount; i++) {
        var place = global.Level.Rooms[i];
        text += string(i) + ":" + string(place.GridW) + "x" + string(place.GridH) + (place.Lighting ? "d" : "") + "/" + string(place.TemplateName) + " ";
    }
    return text;
}
