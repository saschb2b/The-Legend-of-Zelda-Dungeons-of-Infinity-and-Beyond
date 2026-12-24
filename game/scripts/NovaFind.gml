// What a message is about, as a picture beside its words: a thing that Link has found, or the one that he looks at in a shop.
//
// The game takes a thing out of the room as soon as it belongs to Link, and only then speaks of it. The box has nothing but its text,
// and may have to wait for another one. So Item_GetDialogue notes here which item a text is about. NovaMessage.gml draws the rest.

#macro NovaFindSide 48   // so much wider is a message with a picture
#macro NovaFindTall 52   // and at least so high

global.NovaFinds = {};

function NovaFind_Note(text, item_class, item_index) { global.NovaFinds[$ text] = [item_class, item_index]; }

// The picture for a message, or undefined. It stays the same as long as the thing does
function NovaFind_Of(box, speaker, old) {
    var item = undefined;
    var text = box.Script[# 1, box.ScriptPos];
    if (is_string(text)) item = global.NovaFinds[$ text];
    if (item == undefined && instance_exists(speaker)) {
        if (speaker.object_index == oPopMachine) item = [ItemClass.Pop, 0];
        else if (speaker.object_index == oShop && instance_exists(oLink.ShopItemLook)) {
            var thing = oLink.ShopItemLook;
            item = [thing.Class, thing.Class == ItemClass.Bombs ? floor(thing.image_index) : thing.Index];
        }
    }
    if (item == undefined) return undefined;
    if (old != undefined && old.class == item[0] && old.index == item[1]) return old;
    return NovaFind_Picture(item[0], item[1]);
}

// As the inventory shows it. The empty border of the picture is left out
function NovaFind_Picture(item_class, item_index) {
    var object = ObjIndexFromItemClass(item_class);
    if (object == -1) return undefined;
    var sprite = item_class == ItemClass.Sword ? sItem_Sword_Inventory : object_get_sprite(object);
    var frame = item_class == ItemClass.MoonPearl ? global.Level.SwitchBlock_ActiveColor : item_index;
    var part = sprite_get_uvs(sprite, frame);
    return {class: item_class, index: item_index, sprite: sprite, frame: frame, motion: NovaUI_NewMotion(),
        width: sprite_get_width(sprite) * part[6], height: sprite_get_height(sprite) * part[7],
        x: part[4] - sprite_get_xoffset(sprite), y: part[5] - sprite_get_yoffset(sprite)};
}

// Around (x, y), twice as large as in the room. It comes with a light that sinks into it
function NovaFind_Draw(find, x, y, alpha, there = true) {
    if (find == undefined || alpha <= 0) return;
    var part = NovaUI_Move(find.motion, there, 18);
    var flash = part * (1 - part) * 4;
    NovaUI_Shade(x - 5, y - 5, 10, 10, 15 + 5 * flash, (0.20 * part + 0.45 * flash) * alpha, NovaGold);
    // For a moment a little larger than it stays
    var grown = min(1, find.motion.part * 1.8);
    var scale = 2 * (0.5 + 0.5 * NovaUI_EaseOut(grown) + 0.12 * sin(grown * pi));
    NovaUI_Sprite(find.sprite, find.frame, x - (find.x + find.width / 2) * scale, y - (find.y + find.height / 2) * scale, scale, min(1, part * 3) * alpha);
}

// ---- What a shop or a machine sells

// "Carrot: 20 rupees" becomes a name and a price at the end of its line. Below them stands what the thing does, which the game says
// after "Info". Answers whether this text is one of these
function NovaFind_ReadOffer(message, box) {
    if (box.ScriptCode != DBScriptCode.Dialogue_Buy) return false;
    var text = "";
    for (var i = 0; i < array_length(box.DialogueArray); i++) text += (i > 0 ? " " : "") + box.DialogueArray[i];
    var cut = string_pos(": ", text);
    if (cut == 0) return false;
    var price = {number: string_digits(string_delete(text, 1, cut)), change: 0};
    if (instance_exists(message.speaker) && message.speaker.object_index == oShop && instance_exists(oLink.ShopItemLook)) price.change = NovaPrices_Of(oLink.ShopItemLook).change;
    var info = box.Script[# 1, box.Script[# 4, box.ScriptPos]];
    if (is_method(info)) info = info();

    // In two lines at most: if the glass were higher, Link could stand where it hides him above and below. So it gets wider, and where
    // it cannot, the letters get smaller
    var letters = 0.86;
    var lines = NovaUI_Lines(info, message.line, letters);
    while (array_length(lines) > 2 && letters > 0.65) {
        if (message.line + 5 <= message.longest) message.line += 5;
        else letters -= 0.03;
        lines = NovaUI_Lines(info, message.line, letters);
    }
    var name = string_copy(text, 1, cut - 1);
    var size = min(1, (message.line - NovaPrices_Width(price, 1) - 8) / NovaUI_TextWidth(name));
    message.rows = [{runs: NovaUI_SplitRuns(name), width: message.line, size: size, colour: NovaGold, middle: false, line: 0, price: price, shown: 0}];
    for (var i = 0; i < array_length(lines); i++) {
        array_push(message.rows, {runs: NovaUI_SplitRuns(lines[i]), width: message.line, size: letters, colour: NovaQuiet, middle: false, line: min(i + 1, 2), price: undefined, shown: 0});
    }
    message.most_rows = array_length(message.rows);
    message.per_page = message.most_rows;
    message.names = [NovaMessage_NameOf(message.speaker, text)];
    return true;
}
