// The Catacombs are large, empty and made of stone, and nothing drips there. What he does comes back from above, once, a moment later, dull and softly
// (engine/sound/echo.h): his sword, a pot, a chest, a bomb. In a room of two screens it takes longer, so one hears how large the dark is. It says nothing
// that one has not just heard, and no rule changes by it.

// For the hero's End Step event
function NovaCatacombs_Step() {
    static is_told = false;
    if (!is_told) NovaCatacombs_Tell();
    is_told = true;
    // Of two only one can say what comes back: whose device this is. On the couch both can, but a page takes the echo from nobody else
    if (beyond_party_only() < 0 ? beyond_party_now() > 0 && global.Paused : !NovaPartyWire_IsHere()) return;
    NovaSound_Echo(NovaCatacombs_Far(), 0.5);
}

// Once on every device, which also has to know it for a game that has come from another one (NovaPartyWire_Restore)
function NovaCatacombs_Tell() {
    static sounds = [
        Sound_Sword1, Sound_Sword2, Sound_Sword3, Sound_Sword4, Sound_SwordBeam, Sound_PotShatter, Sound_ChestOpen, Sound_BombBlow, Sound_Arrow_Hit, Sound_Hookshot, Sound_Shield,
        Sound_Throw, Sound_Bounce, Sound_Push, Sound_Crash, Sound_CrystalHit, Sound_DoorOpen, Sound_DoorClose, Sound_DoorUnlock, Sound_Quake
    ];
    for (var i = 0; i < array_length(sounds); i++) NovaSound_Echoes(sounds[i], true);
}

// So many seconds later it is back. 0 where nothing comes back: on the other floors, and in a menu
function NovaCatacombs_Far() {
    if (global.Level.Index != DungeonLevel.Catacombs || global.Paused) return 0;
    var room = global.Level.Rooms[global.CurrentRoomIndex];
    return max(room.width, room.height) > 256 ? 0.28 : 0.16;
}
