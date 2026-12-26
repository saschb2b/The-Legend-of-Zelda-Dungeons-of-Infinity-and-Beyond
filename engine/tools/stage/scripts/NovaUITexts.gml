// "call NovaUI_Texts": writes everything that the people of this floor say and its signs into the log, to look for texts that a box
// does not hold.
function NovaUI_Texts() {
    instance_activate_object(oNPC);
    instance_activate_object(oSign);
    with (oNPC) {
        var said = [Dialogue];
        if (variable_instance_exists(id, "Response")) array_push(said, Response);
        show_debug_message("[text] " + object_get_name(object_index) + " " + json_stringify(said));
    }
    with (oSign) show_debug_message("[text] " + object_get_name(object_index) + " " + json_stringify(Dialogue));
}

// "call NovaUI_Things": what stands in this room and where, in pixels from its corner
function NovaUI_Things() {
    var names = {};
    with (all) {
        var name = object_get_name(object_index);
        if (names[$ name] == undefined) names[$ name] = "";
        names[$ name] += " " + string(round(x - global.CurrentRoomX)) + "," + string(round(y - global.CurrentRoomY));
    }
    var list = variable_struct_get_names(names);
    for (var i = 0; i < array_length(list); i++) show_debug_message("[thing] " + list[i] + string_copy(names[$ list[i]], 1, 120));
}

// "call NovaUI_Ways": where the ways out of this room lie in the picture, in pixels of the game (NovaWays.gml)
function NovaUI_Ways() {
    var ways = NovaWays_Here(1, 1);
    for (var i = 0; i < array_length(ways); i++) show_debug_message("[way] " + string_join_ext(" ", ways[i]));
}

// "call NovaUI_Widths": how wide the lines of all these texts get in our letters, the widest first
function NovaUI_Widths() {
    NovaUI_Init();
    var lines = NovaUI_AllLines();
    for (var i = 0; i < array_length(lines); i++) lines[i] = [NovaUI_TextWidth(lines[i]), lines[i]];
    array_sort(lines, function(a, b) { return b[0] - a[0]; });
    for (var i = 0; i < min(40, array_length(lines)); i++) show_debug_message("[width] " + string(lines[i][0]) + " " + string(lines[i][1]));
    show_debug_message("[width] of " + string(array_length(lines)) + " lines");
}

// "call NovaUI_Pages": those of these texts that have several pages and no breaks of their own, page by page
function NovaUI_Pages() {
    var texts = NovaUI_AllTexts();
    for (var i = 0; i < array_length(texts); i++) {
        if (string_count("\\", texts[i]) > 0) continue;
        var lines = NovaMessage_BreakLines(string_replace(texts[i], "^", " "), global.Font_Blue, 186), said = "";
        if (array_length(lines) <= 3) continue;
        for (var j = 0; j < array_length(lines); j++) said += (j == 0 ? "" : (j mod 3 == 0 ? " || " : " | ")) + lines[j];
        show_debug_message("[pages] " + said);
    }
}

// Whatever the people and signs of this floor, the prisoners and the things say
function NovaUI_AllTexts() {
    instance_activate_object(oNPC);
    instance_activate_object(oSign);
    var texts = [];
    with (oNPC) {
        for (var i = 0; i < array_length(Dialogue); i++) array_push(texts, Dialogue[i]);
        if (variable_instance_exists(id, "Response")) for (var i = 0; i < array_length(Response); i++) array_push(texts, Response[i]);
    }
    with (oSign) array_push(texts, Dialogue);
    for (var i = 0; i < array_length(global.Dialogue_Prisoner); i++) for (var j = 0; j < array_length(global.Dialogue_Prisoner[i]); j++) array_push(texts, global.Dialogue_Prisoner[i][j]);
    for (var i = 0; i < array_length(global.ItemData); i++) for (var j = 0; j < 12; j++) {
        var info = undefined;
        try { info = Item_Info(i, j); } catch (error) {}
        if (is_string(info)) array_push(texts, info);
    }
    for (var i = array_length(texts) - 1; i >= 0; i--) if (!is_string(texts[i])) array_delete(texts, i, 1);
    return texts;
}

// The same, broken into lines as the game does it
function NovaUI_AllLines() {
    var texts = NovaUI_AllTexts();
    var lines = [];
    for (var i = 0; i < array_length(texts); i++) {
        var parts = string_count("\\", texts[i]) > 0 ? SplitStrToArray(texts[i], "\\") : SplitSentenceToArray(string_replace(texts[i], "^", " "), global.Font_Blue, 186);
        for (var j = 0; j < array_length(parts); j++) array_push(lines, parts[j]);
    }
    return lines;
}

// "call NovaUI_Passing": the first words of everything that the people of this floor say, as somebody hears them who comes by
function NovaUI_Passing() {
    NovaUI_Init();
    instance_activate_object(oNPC);
    with (oNPC) {
        var before = DialogueIndex;
        show_debug_message("[person] room " + string(RoomIndex) + " " + object_get_name(object_index) + " " + string(x - global.Level.Rooms[RoomIndex].x) + "," + string(y - global.Level.Rooms[RoomIndex].y)
            + " height " + string(sprite_height) + " from " + string(sprite_get_bbox_top(sprite_index)) + " to " + string(sprite_get_bbox_bottom(sprite_index)) + " origin " + string(sprite_yoffset));
        for (DialogueIndex = 0; DialogueIndex < array_length(Dialogue); DialogueIndex++) {
            show_debug_message("[passing] " + object_get_name(object_index) + ": " + string_join_ext(" / ", NovaPassing_WordsOf(id)) + " | " + string_copy(Dialogue[DialogueIndex], 1, 90));
        }
        DialogueIndex = before;
    }
}
