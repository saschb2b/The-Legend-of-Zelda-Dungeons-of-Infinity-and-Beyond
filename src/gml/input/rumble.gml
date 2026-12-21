// One short pulse on the active pad. GameMaker keeps motors running until
// explicitly stopped, so tick in both gameplay and the adventure menu.
global.NovaPulsePad = -1;
global.NovaPulseEnd = 0;
global.NovaPulseStop = function() {
    if (global.NovaPulsePad < 0) return;
    if (gamepad_is_connected(global.NovaPulsePad)) gamepad_set_vibration(global.NovaPulsePad, 0, 0);
    global.NovaPulsePad = -1;
};
global.NovaPulseTick = function() {
    if (global.NovaPulsePad < 0) return;
    if (current_time >= global.NovaPulseEnd || !window_has_focus() || !gamepad_is_connected(global.NovaPulsePad))
        global.NovaPulseStop();
};
global.NovaPulse = function(strong, weak) {
    if (global.NovaVibration <= 0 || !window_has_focus()) return;
    var pad = input_player_get_gamepad(0);
    if (pad == undefined || pad < 0 || !gamepad_is_connected(pad)) return;
    if (pad != global.NovaPulsePad) global.NovaPulseStop();
    var strength = global.NovaVibration / 10;
    global.NovaPulsePad = pad;
    global.NovaPulseEnd = current_time + 20 + round(110 * max(strong, weak) * strength);
    gamepad_set_vibration(pad, strong * strength, weak * strength);
};
