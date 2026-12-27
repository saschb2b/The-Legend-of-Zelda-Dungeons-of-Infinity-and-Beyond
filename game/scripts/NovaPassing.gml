// People in the village and in the mining town say a few words when the hero comes by, above their heads and for two or three seconds:
// the beginning of what they would tell him anyway (oNPC). Each of them does it once in a visit, one after the other. Nobody does while
// something else is going on, and the words never lie over the hero, a prompt, hearts or counters: they go before that. If a game runs behind
// them, they go beside its screen. No button belongs to them, and the game knows nothing about it. Functions of oRender, which keeps in
// `Passing` who speaks.

#macro NovaPassingNear 80     // pixels of the game. Whoever keeps a shop sees him at the door
#macro NovaPassingTime 2000   // in thousandths of a second: so long one line stands there. Two of them half as long again
#macro NovaPassingPause 1500  // and so long everybody is silent afterwards
#macro NovaPassingSize 0.72   // of the letters
#macro NovaPassingLine 130    // the longest one in units
#macro NovaPassingRow 10.5    // from one to the next
#macro NovaPassingMost 60     // letters. Nobody reads more of them while he walks

function NovaPassing_New() {
    return {motion: NovaUI_NewMotion(), time: current_time, floor: -1, heard: [], person: noone, lines: [], left: 0, pause: 0, tall: 0,
        box: [0, 0, 0, 0], head_x: 0, aside: 0};
}

// `there` is false while a page, a message or the way through a door is shown
function NovaPassing_Draw(layout, there) {
    if (Passing.floor != global.Level.Index) {
        Passing = NovaPassing_New();
        Passing.floor = global.Level.Index;
    }
    var passing = Passing;
    var passed = clamp(current_time - passing.time, 0, 100);
    passing.time = current_time;
    if ((passing.floor != DungeonLevel.Village && passing.floor != DungeonLevel.Mines) || !instance_exists(oHUD)) return;
    // Whom he has talked with has said it
    if (instance_exists(Message.speaker)) NovaPassing_Heard(passing, Message.speaker);
    if (!there) {
        passing.person = noone;
        return;
    }
    var calm = NovaPassing_IsCalm();
    NovaUI_Begin(layout.world_left, layout.world_top, NovaStatus_Scale(layout));
    if (passing.person == noone && calm && NovaContext.label == "") {
        passing.pause -= passed;
        if (passing.pause <= 0) NovaPassing_Look(passing, layout);
    }
    if (passing.person != noone) {
        var room = NovaPassing_FindPlace(passing, layout);
        passing.left -= passed;
        if (!calm || room < 3) passing.left = 0; // Once gone it stays away
        var part = NovaUI_Move(passing.motion, passing.left > 0, passing.left > 0 ? 9 : 5);
        if (part > 0 && room > 0) NovaPassing_DrawWords(passing, part * oHUD.MainAlpha);
        else if (passing.left <= 0) {
            passing.person = noone;
            passing.pause = NovaPassingPause;
        }
    }
    NovaUI_End();
}

function NovaPassing_DrawWords(passing, alpha) {
    static pill = {glass: [0.078, 0.059, 0.102, 0.76], line: [0.85, 0.78, 0.90, 0.16], shape: [4.6, 1, 0.35, 4], shade: [0.45, 1, 0, 0], sheen: 0.04};
    var box = passing.box;
    NovaUI_BeginSign(passing.person, 0, box[0], box[1], box[2], box[3]);
    NovaUI_DrawGlass(pill, box[0], box[1], box[2], box[3], alpha);
    for (var i = 0; i < array_length(passing.lines); i++) {
        NovaUI_Text(box[0] + box[2] / 2 + 0.3, box[1] + 1.4 + i * NovaPassingRow, passing.lines[i], NovaPassingSize, NovaCream, 0.5, alpha);
    }
    NovaUI_EndSign();
    // Its tip shows whose words these are, and goes on with him where the edge of the picture holds the glass back
    var tip = clamp(passing.head_x, box[0] + 8, box[0] + box[2] - 8) - 3;
    NovaUI_BeginSign(passing.person, 1, tip, box[1], 6, box[3]);
    NovaUI_DrawLight(tip, box[1] + box[3], 6, 3.2, -1, 1, NovaShade, NovaShade, 0, alpha * 0.7);
    NovaUI_EndSign();
}

function NovaPassing_Heard(passing, person) {
    if (!array_contains(passing.heard, person)) array_push(passing.heard, person);
}

// No fight, no name of a place or other short words, no game at the claw machine, nothing to do with a thing before him
function NovaPassing_IsCalm() {
    if (NovaPicture_RoomGoes()) return false;
    if (oHUD.ShowLevelName || instance_exists(oInventoryFull) || instance_exists(oPendantAlert) || Claw.motion.part > 0) return false;
    if (PromptBox != undefined && NovaContext.label != "TALK") return false;
    with (oEnemy) if (object_index != oEnemy_Chicken && point_distance(x, y, oLink.x, oLink.y) < 128) return false;
    return true;
}

// The nearest one who has not spoken yet and has room for his words begins
function NovaPassing_Look(passing, layout) {
    passing.pause = 150; // the next look around
    var nearest = noone;
    var way = NovaPassingNear;
    with (oNPC) {
        var far = point_distance(x, y, oLink.x, oLink.y);
        if (far >= way || array_contains(passing.heard, id) || !NovaPassing_Take(passing, layout, id)) continue;
        way = far;
        nearest = id;
    }
    passing.person = noone;
    if (nearest == noone) return;
    NovaPassing_Take(passing, layout, nearest);
    passing.motion = NovaUI_NewMotion();
    passing.left = NovaPassingTime * (array_length(passing.lines) + 1) / 2;
    NovaPassing_Heard(passing, nearest);
}

// The words of this one and their place. Answers whether they can be said now
function NovaPassing_Take(passing, layout, person) {
    passing.person = person;
    passing.lines = NovaPassing_WordsOf(person);
    passing.aside = 0;
    // From his feet to the highest pixel of his picture, which has empty rows above it
    passing.tall = person.sprite_yoffset - sprite_get_uvs(person.sprite_index, 0)[5];
    if (array_length(passing.lines) == 0 || NovaPassing_FindPlace(passing, layout) < 3) return false;
    if (NovaPassing_GameBehind(passing.box, layout) != undefined) NovaPassing_GoAside(passing, layout);
    return true;
}

// Who talks about a game does not hide it: his words go beside its screen, still above his head, and in two lines if they can, or they would
// lie over what stands on that side. If they find no room there, all stays as it was
function NovaPassing_GoAside(passing, layout) {
    var lines = passing.lines;
    var words = string_split(lines[0], " ");
    var ways = array_length(lines) == 1 ? [NovaPassing_InTwo(words, array_length(words)), lines] : [lines];
    for (var i = 0; i < array_length(ways); i++) for (var side = -1; side <= 1 && array_length(ways[i]) > 0; side += 2) {
        passing.lines = ways[i];
        passing.aside = 0;
        repeat (4) { // the next one may stand right beside it
            if (NovaPassing_FindPlace(passing, layout) < 3) break;
            var box = passing.box;
            var game = NovaPassing_GameBehind(box, layout);
            if (game == undefined) return;
            passing.aside += side < 0 ? game[0] - 2 - box[0] - box[2] : game[0] + game[2] + 2 - box[0];
        }
    }
    passing.lines = lines;
    passing.aside = 0;
}

// Where the sign and the screen of a machine are that words in this box would hide
function NovaPassing_GameBehind(box, layout) {
    var wide = layout.world_x / global.NovaUI.scale;
    var high = layout.world_y / global.NovaUI.scale;
    with (oArcades) {
        var foot = NovaHD_Point(x, y);
        var game = [(foot[0] - 8) * wide, (foot[1] - 35) * high, 16 * wide, 17 * high];
        if (NovaUI_Apart(box, game) < 0) return game;
    }
    return undefined;
}

// Above his head. Answers how far the words are away from the hero, from everything that lies over the picture and from its edges, less than
// 0 if they cover some of it
function NovaPassing_FindPlace(passing, layout) {
    if (!instance_exists(passing.person)) return 0;
    var scale = global.NovaUI.scale;
    var wide = layout.world_x / scale;
    var high = layout.world_y / scale;
    var feet = NovaHD_Point(passing.person.x, passing.person.y);
    var width = 0;
    for (var i = 0; i < array_length(passing.lines); i++) width = max(width, NovaUI_TextWidth(passing.lines[i], NovaPassingSize) + 13);
    var height = 3 + array_length(passing.lines) * NovaPassingRow;
    var x = clamp(feet[0] * wide - width / 2 + passing.aside, 6, 256 * wide - 6 - width);
    var y = (feet[1] - passing.tall) * high - height - 4.5;
    var box = [x, y, width, height];
    passing.box = box;
    passing.head_x = feet[0] * wide;

    // The last row of the picture belongs to what the buttons do
    var room = min(y - 2, 224 * high - 24 - y - height, passing.head_x - x, x + width - passing.head_x);
    var hero = NovaHD_Point(oLink.x, oLink.y);
    room = min(room, NovaUI_Apart(box, [(hero[0] - 8) * wide, (hero[1] - 25) * high, 16 * wide, 28 * high]));
    if (oRender.PromptBox != undefined) room = min(room, NovaUI_Apart(box, oRender.PromptBox));
    room = min(room, NovaUI_Room(box, NovaStatus_InRoom(oRender.Status.places, layout, scale)));
    if (layout.touch) for (var button = NovaTouch.A; button <= NovaTouch.Pad; button++) {
        var place = NovaTouch_Place(button);
        if (place != undefined) room = min(room, NovaUI_Apart(box, [(place[0] - layout.world_left) / scale, (place[1] - layout.world_top) / scale, place[2] / scale, place[3] / scale]));
    }
    return room;
}

// ---- The words

// Their lines, none for those who stay silent
function NovaPassing_WordsOf(person) {
    // An answer has no sense without what came before it
    if (person.DialogueIgnore || person.ResponseIndex > -1 || !variable_instance_exists(person, "Dialogue")) return [];
    switch (person.object_index) {
        // The words about a tree are not its own, the king waits for something, and Brad's are meant for the middle of a quarrel
        case oVillager_Treeman:
        case oVillager_King:
        case oVillager_Brad:
        // He knows what lies behind the locked door
        case oVillager_TreasureBoy: return [];
        // What she says next is how the tree is woken, and he tells where the lair is
        case oVillager_Woman: if (person.DialogueIndex > 0) return []; break;
        case oVillager_PubMan2: if (person.DialogueIndex == 0) return []; break;
        // They say something else as soon as he brings what they miss
        case oVillager_Librarian: if (global.Inventory.ItemData[ItemClass.Book].Owns[0]) return []; break;
        case oVillager_MirrorLady: if (Inventory_ItemExists(ItemClass.Mirror)) return []; break;
        case oVillager_ShopKeeper_Potions: if (Inventory_ItemExists(ItemClass.Mushroom)) return []; break;
    }
    return NovaPassing_Begin(person.Dialogue[person.DialogueIndex]);
}

// A text of the game as one line: "\" breaks its lines, "^" is a space and "?" in front marks a question
function NovaPassing_Plain(text) {
    text = string_replace_all(string_replace_all(text, "\\", " "), "^", " ");
    if (string_char_at(text, 1) == "?") text = string_delete(text, 1, 1);
    while (string_pos("  ", text) > 0) text = string_replace_all(text, "  ", " ");
    return string_trim(text);
}

// Nobody breaks off in the middle of a thought. So this is the first sentence, or its beginning if that says something by itself: the one
// of them that needs only one line, or else two. If both are too long he says nothing
function NovaPassing_Begin(text) {
    var words = string_split(NovaPassing_Plain(text), " ");
    // The first sentence, but more than a call
    var count = 1;
    while (count < array_length(words) && !(NovaPassing_Ends(words, count) && string_length(NovaPassing_Join(words, 0, count)) >= 10)) count++;
    var sentence = NovaPassing_Break(words, count);
    if (array_length(sentence) == 1) return sentence;
    var thought = NovaPassing_ThoughtOf(words, count);
    if (array_length(thought) == 1 || array_length(sentence) == 0) return thought;
    return sentence;
}

function NovaPassing_Join(words, from, to) {
    var text = words[from];
    for (var i = from + 1; i < to; i++) text += " " + words[i];
    return text;
}

// Whether a sentence ends after so many words: not in the middle of "B.O. and"
function NovaPassing_Ends(words, count) {
    var last = words[count - 1];
    if (string_pos(string_char_at(last, string_length(last)), ".!?") == 0) return false;
    var next = string_char_at(words[count], 1);
    return next != string_lower(next) || next == "\"" || next == "(";
}

// Up to the first comma or to where he falters himself. What begins with "if" or "when" waits for the other half
function NovaPassing_ThoughtOf(words, count) {
    static waits = ["if", "when", "as", "while", "before", "after", "since", "to"];
    if (array_contains(waits, string_lower(words[0])) || (words[0] == "I" && words[1] == "guess")) return [];
    for (var i = 3; i < count; i++) {
        var last = words[i - 1];
        var falters = string_pos("...", last) > 0;
        if (!falters && string_char_at(last, string_length(last)) != ",") continue;
        var thought = [];
        array_copy(thought, 0, words, 0, i);
        if (!falters) thought[i - 1] = string_copy(last, 1, string_length(last) - 1) + "...";
        return NovaPassing_Break(thought, i);
    }
    return [];
}

// So many words in one line, or in two that are about equally long, at a comma if there is one. None if that is too much
function NovaPassing_Break(words, count) {
    var whole = NovaPassing_Join(words, 0, count);
    if (NovaPassing_Fits(whole)) return [whole];
    return string_length(whole) > NovaPassingMost ? [] : NovaPassing_InTwo(words, count);
}

function NovaPassing_InTwo(words, count) {
    var best = [];
    var shortest = infinity;
    for (var i = 1; i < count; i++) {
        var lines = [NovaPassing_Join(words, 0, i), NovaPassing_Join(words, i, count)];
        if (!NovaPassing_Fits(lines[0]) || !NovaPassing_Fits(lines[1])) continue;
        var width = max(NovaUI_TextWidth(lines[0]), NovaUI_TextWidth(lines[1])) * (string_ends_with(lines[0], ",") ? 0.8 : 1);
        if (width >= shortest) continue;
        shortest = width;
        best = lines;
    }
    return best;
}

function NovaPassing_Fits(text) { return NovaUI_TextWidth(text, NovaPassingSize) <= NovaPassingLine; }
