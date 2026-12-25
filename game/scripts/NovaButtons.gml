// How a player wants the buttons of a controller. The game calls them A, B, X and Y and means the letters on them, wherever those lie
// (system/controller_kinds.h). A player can have the places of the SNES instead: the lower button strikes, the right one acts, the left one uses
// the item and the upper one opens the map, whatever stands on them. Each player has their own answer under [Controls] in nova-menu.ini.
// Whose letters the hints show belongs to the device, so that stands in options.ini.

global.NovaButtonPictures = NovaPadFamily.Automatic;
global.NovaButtonsByPlace = false; // of the current player

function NovaButtons_Key(player) { return "Player" + string(player) + "ByPlace"; }

function NovaButtons_Apply() { NovaPad_Choose(global.NovaButtonPictures, global.NovaButtonsByPlace); }

function NovaButtons_SetPictures(family) {
    global.NovaButtonPictures = family;
    NovaOption_Write("Controls", "ButtonPictures", family);
    NovaButtons_Apply();
}

// For the current player
function NovaButtons_SetByPlace(by_place) {
    global.NovaButtonsByPlace = by_place;
    NovaButtons_Write(global.UserIndex, by_place);
    NovaButtons_Apply();
}

function NovaButtons_Write(player, by_place) {
    ini_open("nova-menu.ini");
    ini_write_real("Controls", NovaButtons_Key(player), by_place ? 1 : 0);
    ini_close();
}

// When a player is deleted
function NovaButtons_Forget(player) {
    ini_open("nova-menu.ini");
    ini_key_delete("Controls", NovaButtons_Key(player));
    ini_close();
}

// When somebody becomes the current player
function NovaButtons_Select(player) {
    NovaButtons_KeepOld();
    ini_open("nova-menu.ini");
    global.NovaButtonsByPlace = ini_read_real("Controls", NovaButtons_Key(player), 0) == 1;
    ini_close();
    NovaButtons_Apply();
}

// Before 3.0 the buttons went by their places, at most controllers. Whoever has put actions on other buttons then finds them where they were
// (NovaPad_Former, a Controllers::Former in system/controllers.h). This is asked once, for all players at the same time
function NovaButtons_KeepOld() {
    ini_open("nova-menu.ini");
    var asked = ini_read_real("Controls", "Letters", 0) == 1;
    ini_write_real("Controls", "Letters", 1);
    ini_close();
    if (asked) return;
    var former = NovaPad_Former();
    for (var player = 0; player < global.MaxUsers; player++) {
        var user = global.Users[player];
        if (user.Name == "" || !variable_struct_exists(user, "InputProfile_Gamepad") || !NovaProfile_Custom(user.InputProfile_Gamepad)) continue;
        if (former == 0) NovaButtons_Write(player, true);
        else if (former == 2) NovaProfile_Exchange(user.InputProfile_Gamepad, gp_face1, gp_face2);
    }
    if (former == 2) User_Save();
}
