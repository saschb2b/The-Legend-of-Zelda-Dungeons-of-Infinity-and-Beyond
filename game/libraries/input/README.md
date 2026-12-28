# Input

[Input 7.0.1](https://github.com/offalynne/Input/tree/7.0.1) by Juju Adams and Alynne Keith, under the [MIT licence](LICENSE). The same notice goes into the packages with SNAP. The source here is the GML from the release (699df75eaa1e920391028ba3ef1d8b951e7bc704), with one file per script and the events of its controller. Line ends and trailing spaces are tidied. The example's `concat` is absent.

The game's own settings follow Justin Bohemier's [project](https://github.com/zdoi-devs/dungeons-of-infinity/tree/f81022b4197e3dc7b2dda4135c873429fe838b4a). These are the differences from the release.

- `__input_config_verbs` is in [the game's scripts](../../scripts/__input_config_verbs.gml). The actions and bindings belong to the game.
- In `__input_config_general` the PC mouse, vibration and Steamworks are off and the Android keyboard is on. In `__input_config_multiplayer` there is one player per copy of Input. The engine brings the players together.
- `__input_config_gamepads` gives the game an analogue threshold of 0.4. `__input_config_keyboard` uses reserved level zero. `__input_config_profiles` uses “keyboard” and “mouse”.
- `__input_config_external_data` looks in the game's controller folder. `__input_config_icons` uses “invalid”, the empty string and “Virtual”.
- In `__input_class_player` the six initial fields of mixed motion and the resting vertical acceleration use their public names.

Here the [begin step](../../objects/input_controller_object/Step_1.gml) also passes the buttons to the other players. [NovaInputPlatform](scripts/NovaInputPlatform.gml) selects the desktop path that the engine supplies on all systems. The compiler checks even the branches for optional extensions. A call to one of them stops with an error. The unused vibration curve reads its channels by name because the engine supplies no animation curve type.
