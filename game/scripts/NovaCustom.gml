// The game knows only its usual character numbers. New looks are choices on the stage, and use the first hero's rules in an adventure.
// A file is remembered by its name on this device. Neither an index into a changing list nor the name goes into the adventure.
global.NovaCustom = {heroes: true, music: true, sheets: [], chosen: -1, shared: false, online: false, outfit: -1, pictures: 0, skipped: 0, songs: 0, tracks: {}, next_song: {}};

function NovaCustom_Settings() {
    global.NovaCustom.heroes = ini_read_real("Custom", "Characters", 1) == 1;
    global.NovaCustom.music = ini_read_real("Custom", "Music", 1) == 1;
}

function NovaCustom_Count() {
    return global.NovaCustom.heroes ? max(LinkCharacters, array_length(global.NovaCustom.sheets)) : LinkCharacters;
}

// The picture in a numbered folder can have a palette of any name. Extra looks share one Pal folder and match by name.
function NovaCustom_Picture(folder, filename, colours, extra) {
    var sheet = NovaCustom_Sheet(folder + "/" + filename);
    if (!sprite_exists(sheet)) {
        NovaCustom_Skip(folder + "/" + filename);
        return undefined;
    }
    var palette = noone;
    if (!extra) colours = NovaCustom_List(folder + "/Pal");
    for (var i = 0; i < array_length(colours); i++) {
        if (extra && string_lower(colours[i]) != string_lower(filename)) continue;
        var found = NovaCustom_Sheet(folder + "/Pal/" + colours[i]);
        if (sprite_exists(found)) {
            palette = found;
            break;
        }
        NovaCustom_Skip(folder + "/Pal/" + colours[i]);
    }
    global.NovaCustom.pictures++;
    return {sheet: sheet, palette: palette, folder: folder, filename: filename};
}

function NovaCustom_Skip(path) {
    global.NovaCustom.skipped++;
    show_debug_message("Skipped Custom/" + path);
}

function NovaCustom_ReadHeroes() {
    var looks = array_create(LinkCharacters, undefined);
    for (var i = 0; i < LinkCharacters; i++) {
        var places = [global.NovaCharacterNames[i], string(i + 1)];
        for (var j = 0; j < array_length(places) && looks[i] == undefined; j++) {
            var folder = "Characters/" + places[j], files = NovaCustom_List(folder);
            for (var k = 0; k < array_length(files) && looks[i] == undefined; k++)
                looks[i] = NovaCustom_Picture(folder, files[k], [], false);
        }
    }
    var extras = NovaCustom_List("Characters"), colours = NovaCustom_List("Characters/Pal");
    // All their poses stand together on one canvas. Keep it small even on a handheld.
    for (var i = 0; i < array_length(extras); i++) {
        if (array_length(looks) >= LinkCharacters + 32) {
            global.NovaCustom.skipped += array_length(extras) - i;
            break;
        }
        var look = NovaCustom_Picture("Characters", extras[i], colours, true);
        if (look != undefined) array_push(looks, look);
    }
    global.NovaCustom.sheets = looks;
}

function NovaCustom_Free() {
    var custom = global.NovaCustom;
    for (var i = 0; i < array_length(custom.sheets); i++) {
        var look = custom.sheets[i];
        if (look == undefined) continue;
        sprite_delete(look.sheet);
        if (look.palette != noone) sprite_delete(look.palette);
    }
    custom.sheets = [];
    custom.chosen = -1;
    custom.pictures = 0;
}

function NovaCustom_Reload(check = false) {
    if (NovaCustom_Mode() == 0) return;
    NovaCustom_Free();
    global.NovaCustom.shared = false;
    global.NovaCustom.skipped = 0;
    NovaCustom_ReadHeroes();
    NovaOutfit_Read();
    NovaSongs_Scan(check);
    LinkSprites_Load();
}

// After the usual sheets have been chosen, also when the season changes.
function NovaCustom_Dress() {
    if (surface_exists(global.NovaFigures)) surface_free(global.NovaFigures);
    var custom = global.NovaCustom;
    if (!custom.heroes) return;
    for (var i = 0; i < array_length(custom.sheets); i++) {
        var look = custom.sheets[i == LinkCharacter.Link && custom.chosen >= LinkCharacters ? custom.chosen : i];
        if (look == undefined) continue;
        global.LinkCharacterSpr[i] = look.sheet;
        global.LinkCharacterPal[i] = look.palette;
    }
}

function NovaCustom_Name(character) {
    if (character < LinkCharacters) return NovaCharacter_Name(character);
    if (global.NovaStreamPrivacy) return Say("options.private_outfit", {number: character - LinkCharacters + 1});
    var filename = global.NovaCustom.sheets[character].filename;
    var label = string_copy(filename, 1, string_length(filename) - 4);
    return string_length(label) > 20 ? string_copy(label, 1, 19) + "…" : label;
}

// Inside nova-menu.ini. A player can replace, remove or reinstall the same file between two visits.
function NovaCustom_Remember(player, character) {
    var key = NovaSetup_Key(player);
    if (character >= LinkCharacters) ini_write_string("Looks", key, base64_encode(global.NovaCustom.sheets[character].filename));
    else if (ini_key_exists("Looks", key)) ini_key_delete("Looks", key);
}

function NovaCustom_Find(key) {
    if (key == "") return -1;
    for (var i = LinkCharacters; i < NovaCustom_Count(); i++)
        if (base64_encode(global.NovaCustom.sheets[i].filename) == key) return i;
    return -1;
}

function NovaCustom_Choose(character) {
    if (character < LinkCharacters) return;
    global.NovaCustom.chosen = character;
    LinkSprites_Load();
}

function NovaCustom_Continue() {
    if (NovaCustom_Count() <= LinkCharacters || NovaSave_Summary(global.UserIndex).character != LinkCharacter.Link) return;
    ini_open("nova-menu.ini");
    var key = ini_read_string("Looks", NovaSetup_Key(global.UserIndex), "");
    ini_close();
    NovaCustom_Choose(NovaCustom_Find(key));
}

function NovaCustom_Menu() {
    if (global.NovaCustom.shared) NovaCustom_Reload();
    else if (global.NovaCustom.chosen >= 0) {
        global.NovaCustom.chosen = -1;
        LinkSprites_Load();
    }
}

// An invitation sends a copy of the running game, including its dynamic sprites. Just before sharing it, discard local sheets and
// remake the hero from the game's pictures. The original hero stays until the next visit to the menu.
function NovaCustom_Invite() {
    var custom = global.NovaCustom;
    if (custom.shared || (custom.pictures == 0 && !custom.online)) return;
    custom.shared = true;
    // The local offer lives outside this copy, even when a second guest joins later.
    custom.online = false;
    custom.outfit = -1;
    if (custom.pictures == 0) return;
    // Discard any guest palette made from a local file before the game is copied.
    for (var i = 1; i < NovaPartyMost; i++) {
        NovaGuest_Close(i);
        var choice = global.NovaGuestLooks[i];
        if (choice >= 0 && custom.sheets[choice] != undefined) NovaGuest_Clear(i);
    }
    var changed = custom.heroes && (custom.chosen >= 0 || (array_length(custom.sheets) > 0 && custom.sheets[global.LinkCharacterIndex] != undefined));
    NovaCustom_Free();
    if (changed) {
        NovaPartyLook_Free(0);
        LinkSprites_Destroy();
    }
    LinkSprites_Load();
    if (!changed) return;
    with (oLink) {
        Link_LoadCharacterIndex();
        UpdateSprites();
    }
    var before = beyond_party_now(), plain = global.LinkCharacterPal;
    for (var who = beyond_party_next(0); who >= 0; who = beyond_party_next(who)) {
        beyond_party_turn(who);
        global.LinkCharacterPal = plain;
        NovaPartyLook_Dress();
        with (oLink) {
            PaletteSpr = global.LinkCharacterPal[global.LinkCharacterIndex];
            UpdateSprites();
        }
    }
    beyond_party_turn(before);
}
