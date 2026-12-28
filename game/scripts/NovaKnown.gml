// Which hints a player needs no longer. Who has used a button twice for the same thing knows it: its hint goes then, and comes back while he stands
// still, the word at a thing sooner than the others. So nothing stays in the picture for hours, and who has forgotten a button only has to wait.
// It is counted for each player and for each button, so that the hints begin anew with another controller, or after he has chosen another button.
// The flat picture always shows its hints, but what is used there counts too. Nothing of the game depends on it.

#macro NovaKnownUses 2     // of a button until it is known
#macro NovaKnownSeen 18000 // steps in the corner that teach as much as one use, five minutes. Who never wants it isn't shown it for ever
#macro NovaKnownLook 90    // steps that he stands still until the word at a thing comes
#macro NovaKnownRest 240   // and until all hints do
#macro NovaKnownNews 480   // steps that "Status" stays when it has something new to show
#macro NovaKnownItem 240   // and the button of the item in hand when that is another one
#macro NovaKnownUp 46      // steps that the stick in the picture for "Status" is up
#macro NovaKnownDown 26    // and that it is down

global.NovaKnown = {player: -1, uses: {}, changed: false};

// `word` is what the button did, `verb` its name in the input library
function NovaKnown_Count(word, verb) {
    var uses = NovaKnown_Uses(), key = NovaKnown_Key(word, verb), times = uses[$ key] ?? 0;
    if (times >= NovaKnownUses) return;
    uses[$ key] = times + 1;
    global.NovaKnown.changed = true;
}

function NovaKnown_Is(word, verb) { return (NovaKnown_Uses()[$ NovaKnown_Key(word, verb)] ?? 0) >= NovaKnownUses; }

// The buttons on the glass of a phone lie elsewhere than those of a controller
function NovaKnown_Key(word, verb) { return word + (NovaTouch_There() ? " on glass " : " ") + NovaRemap_Key(NovaBinding(verb)); }

// Of oLink, right before Interact() does it. A finger on the sign itself has not found the button, and the sign stays for it
function NovaKnown_CountAction() {
    var word = beyond_in_english(Interact(true) ?? ""); // this is kept beside the saves, so it never is the word of another language
    if (word != "" && !NovaTouch_IsOnSign()) NovaKnown_Count(word, "action");
}

// ---- Beside the saves

function NovaKnown_Uses() {
    var known = global.NovaKnown;
    if (known.player != global.UserIndex) {
        NovaKnown_Keep();
        known.player = global.UserIndex;
        ini_open("nova-menu.ini");
        known.uses = NovaKnown_Read(ini_read_string("Known", NovaPlayed_Key(known.player), ""));
        ini_close();
    }
    return known.uses;
}

// Whenever something is written about the players anyway
function NovaKnown_Keep() {
    var known = global.NovaKnown;
    if (!known.changed || beyond_party_now() > 0) return; // whoever plays along keeps nothing
    known.changed = false;
    ini_open("nova-menu.ini");
    ini_write_string("Known", NovaPlayed_Key(known.player), NovaKnown_Text(known.uses));
    ini_close();
}

function NovaKnown_Forget(player) {
    ini_open("nova-menu.ini");
    ini_key_delete("Known", NovaPlayed_Key(player));
    ini_close();
    if (global.NovaKnown.player == player) global.NovaKnown = {player: -1, uses: {}, changed: false};
}

// "LIFT gamepad button:32770:=2;"
function NovaKnown_Text(uses) {
    var keys = variable_struct_get_names(uses), text = "";
    for (var i = 0; i < array_length(keys); i++) text += keys[i] + "=" + string(uses[$ keys[i]]) + ";";
    return text;
}

function NovaKnown_Read(text) {
    var uses = {}, parts = string_split(text, ";", true);
    for (var i = 0; i < array_length(parts); i++) {
        var pair = string_split(parts[i], "=");
        if (array_length(pair) == 2 && string_digits(pair[1]) != "") uses[$ pair[0]] = real(string_digits(pair[1]));
    }
    return uses;
}

// ---- What of it can be seen. Functions of oRender, which has that in `Known`

function NovaKnown_New() {
    return {x: 0, y: 0, open: false, rest: 0, // so many steps he has been standing there
        finds: undefined, look: 0, news: 0, item: -1, item_news: 0, seen: 0, time: 0,
        corner: 0, item_button: 0, word: 0, has_word: false, // 0 to 1
        in_room: -1, side: 0, side_motion: NovaUI_NewMotion(), free: [true, true], look_behind: 0}; // where "Status" stands: 0 right, 1 left
}

// Once in a step, after NovaContextUpdate
function NovaKnown_Step() {
    if (!instance_exists(oLink) || !instance_exists(oHUD)) return;
    var known = Known, plays = !NovaContextBlocked(), open = NovaSides_AreOpen();
    if (plays) NovaKnown_LookForNews(known, open);
    // Who has just opened or closed the panels isn't looking for their button
    var calm = plays && open == known.open && !NovaStatusCovers() && (oLink.State == LinkState.Standing || oLink.State == LinkState.Walking || oLink.State == LinkState.Pushing);
    known.rest = calm && oLink.x == known.x && oLink.y == known.y ? known.rest + 1 : 0;
    known.x = oLink.x;
    known.y = oLink.y;
    known.open = open;

    var rests = known.rest >= NovaKnownRest;
    var can_press = NovaHint_CanPress(NovaBinding("hud"));
    known.corner = NovaKnown_Move(known.corner, can_press && (rests || (!open && NovaKnown_NeedsStatus(known, plays))), 30);
    known.time = known.corner > 0 ? known.time + 1 : 0;
    // The button on the glass that shows the thing itself needs no letter beside that
    known.item_button = NovaKnown_Move(known.item_button, !NovaTouch_ShowsThing() && (rests || known.item_news > 0 || !NovaKnown_Is("ITEM", "item")), 30);
    var word = NovaContext.label;
    if (word != "") {
        // "Carrot|20|0" is a price, and nobody knows that by heart
        var there = known.rest >= NovaKnownLook || string_pos("|", word) > 0 || !NovaKnown_Is(word, "action");
        known.word = known.has_word ? NovaKnown_Move(known.word, there, 12) : there;
    }
    known.has_word = word != "";
}

// Whether the stick in the picture for "Status" is down now. It goes down and comes up again until he knows it, then it stands still
function NovaKnown_StatusIsPressed() {
    if (Known.time == 0 || NovaKnown_Is("STATUS", "hud")) return undefined;
    return Known.time mod (NovaKnownUp + NovaKnownDown) >= NovaKnownUp;
}

function NovaKnown_Move(part, there, steps) { return clamp(part + (there ? 1 / steps : -1 / 12), 0, 1); }

// While the panels are open nobody needs it: they say what it is for
function NovaKnown_NeedsStatus(known, plays) {
    if (NovaKnown_Is("STATUS", "hud")) return known.news > 0;
    if (plays && ++known.seen >= NovaKnownSeen) {
        known.seen = 0;
        NovaKnown_Count("STATUS", "hud");
    }
    return true;
}

// What he has when the adventure begins isn't new, nor what he gets while the panels are open
function NovaKnown_LookForNews(known, open) {
    var item = Inventory_ItemIsEquiped ? Inventory_EquipedItem.ItemClass * 100 + Inventory_EquipedItem.ItemIndex : -1;
    known.item_news = item != known.item ? NovaKnownItem : max(0, known.item_news - 1);
    known.item = item;

    known.news = open ? 0 : max(0, known.news - 1);
    if (--known.look > 0) return;
    known.look = 30;
    var finds = NovaKnown_Finds();
    for (var i = 0; i < array_length(finds) && known.finds != undefined && !open; i++) if (finds[i] > known.finds[i]) known.news = NovaKnownNews;
    known.finds = finds;
}

// A better sword, a pendant, a crystal: how good each of the things is that Status shows. Map and compass lie on every floor and are looked at elsewhere
function NovaKnown_Finds() {
    var things = NovaSides_Things(), finds = [];
    for (var i = 0; i < array_length(things); i++) {
        var picture = things[i][0], counts = picture != sHUD_Map && picture != sHUD_Compass && NovaSides_Owns(things[i]);
        array_push(finds, counts ? (picture == sHUD_MoonPearl ? 1 : things[i][1] + 1) : 0);
    }
    return finds;
}
