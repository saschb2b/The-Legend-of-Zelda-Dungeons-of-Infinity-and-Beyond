//One short pulse on the active controller. Motors keep running until they are stopped, so NovaPulseTick has to run in every step of the game and of the menu.

global.NovaVibration = 5; //0 to 10, from the options
global.NovaPulsePad = -1;
global.NovaPulseEnd = 0;

function NovaPulse(Strong, Weak, _Pad = undefined){

	if(global.NovaVibration <= 0 || !window_has_focus() || !NovaPartyWire_IsHere()) exit;

	if(_Pad == undefined) _Pad = input_player_get_gamepad(0);
	if(_Pad == undefined || _Pad < 0 || !gamepad_is_connected(_Pad)) exit;
	if(_Pad != global.NovaPulsePad) NovaPulseStop();

	var _Strength = global.NovaVibration / 10;
	global.NovaPulsePad = _Pad;
	global.NovaPulseEnd = current_time + 20 + round(110 * max(Strong, Weak) * _Strength);
	gamepad_set_vibration(_Pad, Strong * _Strength, Weak * _Strength);

}

function NovaPulseTick(){

	if(global.NovaPulsePad < 0) exit;
	if(current_time >= global.NovaPulseEnd || !window_has_focus() || !gamepad_is_connected(global.NovaPulsePad)) NovaPulseStop();

}

function NovaPulseStop(){

	if(global.NovaPulsePad < 0) exit;
	if(gamepad_is_connected(global.NovaPulsePad)) gamepad_set_vibration(global.NovaPulsePad, 0, 0);
	global.NovaPulsePad = -1;

}
