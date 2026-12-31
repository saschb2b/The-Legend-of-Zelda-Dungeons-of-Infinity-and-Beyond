// The choice for this device is independent of the hero of an adventure. A player can see friends without offering a picture.
// Only the local menu and a fresh scan make an offer. The copy of a game that comes from the host must never make that choice.
function NovaOutfit_Key(look) {
    return base64_encode(look.folder + "/" + look.filename);
}

function NovaOutfit_Read() {
    var custom = global.NovaCustom;
    ini_open("options.ini");
    custom.online = ini_read_real("Custom", "Online", 0) == 1;
    var key = ini_read_string("Custom", "Outfit", "");
    ini_close();
    custom.outfit = -1;
    if (custom.online && custom.heroes && key != "") {
        for (var i = 0; i < array_length(custom.sheets); i++) {
            var look = custom.sheets[i];
            if (look != undefined && NovaOutfit_Key(look) == key) {
                custom.outfit = i;
                break;
            }
        }
    }
    // When the file is gone, never send a neighbour or an unrelated file that later takes the old name.
    if (custom.outfit < 0 && key != "") NovaOption_Forget("Custom", "Outfit");
    NovaOutfit_Offer();
}

function NovaOutfit_Offer() {
    var custom = global.NovaCustom;
    if (custom.online && custom.heroes && custom.outfit >= 0) {
        var look = custom.sheets[custom.outfit];
        NovaCustom_Offer(true, look.sheet, look.palette);
    } else NovaCustom_Offer(custom.online, noone, noone);
}

function NovaOutfit_Choose(character) {
    var custom = global.NovaCustom;
    custom.outfit = custom.online && custom.heroes ? character : -1;
    if (custom.outfit < 0) NovaOption_Forget("Custom", "Outfit");
    else NovaOption_Write("Custom", "Outfit", NovaOutfit_Key(custom.sheets[custom.outfit]));
    NovaOutfit_Offer();
}

// Replacements come first in the order of the heroes. Extra looks keep their names from New adventure.
function NovaOutfit_Choices() {
    var custom = global.NovaCustom, choices = [-1];
    if (custom.online && custom.heroes) {
        for (var i = 0; i < array_length(custom.sheets); i++) if (custom.sheets[i] != undefined) array_push(choices, i);
    }
    return choices;
}

function NovaOutfit_Names() {
    var choices = NovaOutfit_Choices(), names = [Say("options.custom_none")];
    for (var i = 1; i < array_length(choices); i++) array_push(names, NovaCustom_Name(choices[i]));
    return names;
}

// Only the final draw may use a private picture. Always make the usual cached poses on every device.
function NovaOutfit_Wearing(who = beyond_party_now()) {
    return (beyond_party_apart() || global.NovaGuestLooks[who] >= 0) && NovaCustom_Wearing(who);
}

function NovaOutfit_Pose(who, base, usual = noone) {
    if (usual == noone) usual = base;
    if (!NovaOutfit_Wearing(who)) return usual;
    var picture = NovaCustom_Pose(who, base);
    return picture == noone ? usual : picture;
}

function NovaOutfit_Palette(usual) {
    if (!NovaOutfit_Wearing()) return usual;
    var who = beyond_party_now();
    return global.NovaGuestLooks[who] >= 0 ? global.NovaGuestDyes[who] : NovaCustom_Palette(who);
}
