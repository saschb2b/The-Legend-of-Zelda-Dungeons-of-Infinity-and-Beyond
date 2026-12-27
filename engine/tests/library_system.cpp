// Calls the functions for sound, controllers, keyboard, pointer, window and system like a script does, without a window.
//
//     test_library_system REFERENCE FOLDER      the reference folder and a folder to write to
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "script/convert.h"
#include "system/app_folder.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "tests/library_engine.h"

using namespace beyond;

namespace {

// What a script sees: the kind and the value.
std::string show(const Value& value) {
    std::string text = kind_name(value);
    if (value.holds_real()) return text + " " + std::to_string(value.real());
    if (const Text* const inside = value.text()) return text + " " + std::string(inside->view());
    if (value.kind() == Kind::kReference) return text + " " + std::to_string(value.reference().number);
    return text;
}
void check_value(const Value& is, const Value& should_be, const std::string& what) { check_same(show(is), show(should_be), what); }

void try_sound(TestEngine& test) {
    const Value sound = test.call("asset_get_index", {"Sound_Sword_Hit"});
    const Engine& engine = *test.engine;
    // Any sound of the game file itself.
    int number = -1;
    for (size_t i = 0; i < engine.game.sounds.size() && number < 0; i++) {
        if (engine.game.sounds[i].group == 0) number = static_cast<int>(i);
    }
    check_value(test.call("audio_exists", {number}), 1, "a sound exists");
    check_value(test.call("audio_exists", {100000}), 0, "a sound that does not exist");
    check_value(test.call("audio_exists", {-1}), 0, "a sound below 0");
    check_value(test.call("audio_get_name", {number}), engine.game.sounds[static_cast<size_t>(number)].name, "the name of a sound");
    check_value(test.call("audio_is_playing", {number}), 0, "a sound that was not started");
    check(test.call("audio_sound_length", {number}).real() > 0, "the length of a sound");

    const Value voice = test.call("audio_play_sound", {number, 5, false});
    check(voice.holds_real() && voice.real() >= Mixer::kFirstVoice, "audio_play_sound gives a voice: " + show(voice));
    check_value(test.call("audio_is_playing", {number}), 1, "a sound that plays");
    check_value(test.call("audio_is_playing", {voice}), 1, "a voice that plays");
    check_value(test.call("audio_exists", {voice}), 1, "a voice exists");
    test.call("audio_pause_sound", {voice});
    check_value(test.call("audio_is_playing", {voice}), 1, "a voice that pauses");
    test.call("audio_resume_sound", {voice});
    test.call("audio_stop_sound", {voice});
    check_value(test.call("audio_is_playing", {voice}), 0, "a voice that was stopped");
    check_value(test.call("audio_play_sound", {-1, 5, false}), -1, "no such sound");

    test.call("audio_play_sound", {number, 5, true, 0.5, 0, 1});
    test.call("audio_stop_all");
    check_value(test.call("audio_is_playing", {number}), 0, "after audio_stop_all");

    test.call("audio_sound_gain", {number, 0.25, 0});
    check_value(test.call("audio_sound_get_gain", {number}), 0.25, "the gain of a sound");
    test.call("audio_set_master_gain", {0, 0.5});
    check_value(test.call("audio_get_master_gain", {0}), 0.5, "the master's gain");
    test.call("audio_group_set_gain", {1, 0.5, 0});

    check_value(test.call("audio_group_is_loaded", {0}), true, "group 0");
    check_value(test.call("audio_group_is_loaded", {1}), false, "group 1 before");
    test.call("audio_group_load", {1});
    check_value(test.call("audio_group_is_loaded", {1}), true, "group 1 after");
    check_value(test.call("audio_group_is_loaded", {-1}), false, "a group that does not exist");
    check_value(test.call("audio_group_load", {77}), 0, "loading a group that does not exist");
    check(sound.is_undefined() || sound.holds_real() || sound.kind() == Kind::kReference, "asset_get_index of a sound");
}

void try_controllers(TestEngine& test) {
    check_value(test.call("gamepad_get_device_count"), Controllers::kSlots, "slots for controllers");
    check_value(test.call("gamepad_is_connected", {0}), 1, "the scripted controller");
    check_value(test.call("gamepad_is_connected", {1}), 0, "a slot without a controller");
    check_value(test.call("gamepad_is_connected", {-1}), 0, "a slot that does not exist");
    check_value(test.call("gamepad_get_description", {0}), "Script", "the name of a controller");
    check_value(test.call("NovaPad_Has", {Controllers::kRightStick}), true, "its right stick can be pressed");
    constexpr int kSouth = Controllers::kFirstButton, kUp = Controllers::kFirstButton + 12;
    const auto look = [&](int step, int down, int pressed, int released) {
        test.input.begin_step(step);
        const std::string when = " in step " + std::to_string(step);
        check_value(test.call("gamepad_button_check", {0, kSouth}), down, "gamepad_button_check" + when);
        check_value(test.call("gamepad_button_check_pressed", {0, kSouth}), pressed, "gamepad_button_check_pressed" + when);
        check_value(test.call("gamepad_button_check_released", {0, kSouth}), released, "gamepad_button_check_released" + when);
        check_value(test.call("gamepad_button_check", {0, kUp}), 0, "another button" + when);
    };
    look(0, 0, 0, 0);
    check_value(test.call("NovaPad_Expected"), true, "a controller is there from the start, so the prompts show its buttons");
    look(1, 1, 0, 0);  // the first press on a device counts from the second step on (Input::follow_hand)
    check_value(test.call("NovaPad_Kind"), static_cast<int>(ControllerKind::kNintendo), "the scripted one has Nintendo's letters");
    check_value(test.call("NovaPad_Place", {kSouth}), int{kLowerButton}, "B lies below on it");
    check_value(test.call("NovaPad_Place", {kSouth + 2}), int{kUpperButton}, "and X above");
    test.call("NovaPad_Choose", {static_cast<int>(ControllerFamily::kXbox), false});
    check_value(test.call("NovaPad_Kind"), static_cast<int>(ControllerKind::kXbox), "the player says that it is an Xbox controller");
    check_value(test.call("NovaPad_Place", {kSouth}), int{kRightButton}, "then B lies at the right");
    test.call("NovaPad_Choose", {static_cast<int>(ControllerFamily::kAutomatic), true});
    check_value(test.call("NovaPad_Place", {kSouth + 2}), int{kLeftButton}, "by the places the third one lies at the left");
    test.call("NovaPad_Choose", {0, false});
    check_value(test.call("NovaPad_Locked"), 0, "nothing is locked");
    check_value(test.call("NovaPad_Lost"), 0, "nor lost");
    check_value(test.call("NovaPad_Former"), static_cast<int>(Controllers::Former::kPlaces), "on a computer they went by the places");
    look(2, 1, 1, 0);
    look(3, 1, 0, 0);
    look(4, 0, 0, 1);
    look(5, 0, 0, 0);
    check_value(test.call("gamepad_axis_value", {0, Controllers::kFirstAxis}), 0, "a stick in the middle");
    test.call("gamepad_set_axis_deadzone", {0, 0.25});
    check_value(test.call("gamepad_get_axis_deadzone", {0}), 0.25, "the dead zone");
    test.call("gamepad_set_vibration", {0, 0.5, 0.5});
    test.call("gamepad_enumerate");
    test.call("gamepad_remove_mapping", {0});
    for (const char* name : {"gamepad_button_count", "gamepad_axis_count", "gamepad_hat_count"}) {
        check(test.call(name, {0}).holds_real(), std::string(name) + " gives a number");
        check_value(test.call(name, {5}), 0, std::string(name) + " of a slot without a controller");
    }
    check_value(test.call("gamepad_get_guid", {0}), "none", "a script does not learn the id of a controller");
    check(test.call("gamepad_get_mapping", {5}).text() != nullptr, "gamepad_get_mapping gives a text");
    check_value(test.call("gamepad_hat_value", {0, 0}), 0, "a hat");
}

void try_keys_and_pointer(TestEngine& test) {
    check_value(test.call("keyboard_check", {65}), 0, "a key");
    check_value(test.call("keyboard_check_pressed", {1}), 0, "any key");
    check_value(test.call("keyboard_check_released", {65}), 0, "a key that was not let go");
    check_value(test.call("keyboard_check", {0}), 1, "no key at all");
    check_value(test.call("NovaKey_Number", {Keyboard::kPlaces + 87}), 87, "the key at the place of W");
    check_value(test.call("NovaKey_Written", {Keyboard::kPlaces + 87}), "W", "what is written there");
    test.call("keyboard_key_release", {65});
    test.call("keyboard_virtual_show", {0, 0, 0, false});
    check_value(test.call("keyboard_virtual_status"), 0, "no keyboard on the screen");
    check_value(test.read("keyboard_key"), 0, "keyboard_key");
    check_value(test.read("keyboard_lastchar"), "", "keyboard_lastchar");
    check_value(test.read("mouse_button"), 0, "mouse_button");
    check_value(test.call("mouse_check_button", {1}), 0, "a mouse button");
    check_value(test.call("device_mouse_check_button", {3, 1}), 0, "a finger");
    check_value(test.call("mouse_wheel_up"), 0, "the wheel");
    for (const char* name : {"device_mouse_x", "device_mouse_y", "device_mouse_x_to_gui", "device_mouse_y_to_gui"}) {
        check(test.call(name, {0}).holds_real(), std::string(name) + " gives a number");
    }
    test.call("io_clear");

    // The buttons of a touch screen, 780x360 units large and with three pixels for each
    check(test.call("NovaTouch_Place", {0}).is_undefined(), "NovaTouch_Place without buttons");
    check_value(test.call("NovaTouch_Finger"), 0, "NovaTouch_Finger without buttons");
    test.input.touch.set_screen({2340, 1080, 3});
    test.input.touch.show();
    const TouchControls::Shape& shape = test.input.touch.shape(TouchControls::kStart);
    const Value place = test.call("NovaTouch_Place", {static_cast<int>(TouchControls::kStart)});
    check(place.array() && place.array()->values.size() == 4, "NovaTouch_Place gives four numbers");
    if (place.array() && place.array()->values.size() == 4) {
        check_value(place.array()->values[0], static_cast<double>(shape.x) - test.input.touch.game().x, "the place counts from the game's part");
        check_value(place.array()->values[3], static_cast<double>(shape.height), "how high it is");
    }
    check(test.call("NovaTouch_Place", {10}).is_undefined(), "no such button");
    const auto width_of = [&](const char* function, TouchControls::Control control, int use = -1) {
        const Value given = use < 0 ? test.call(function, {static_cast<int>(control)}) : test.call(function, {static_cast<int>(control), use});
        return given.array() && given.array()->values.size() == 4 ? given.array()->values[2].real() : 0;
    };
    const double usual = width_of("NovaTouch_Place", TouchControls::kPad);
    test.call("NovaTouch_Choose", {true, 1.5, 0.5});
    check_value(width_of("NovaTouch_Place", TouchControls::kPad), usual, "NovaTouch_Choose changes nothing on a page");
    test.call("NovaTouch_SetUse", {2});
    test.call("NovaTouch_SetUse", {4});
    check(std::fabs(width_of("NovaTouch_Place", TouchControls::kPad) - 1.5 * usual) < 0.01, "NovaTouch_SetUse says that the game is played");
    test.call("NovaTouch_SetUse", {1});
    check_value(width_of("NovaTouch_Place", TouchControls::kPad), usual, "beside a message it is as large as usual");
    check(std::fabs(width_of("NovaTouch_Place", TouchControls::kPad, 2) - 1.5 * usual) < 0.01, "NovaTouch_Place knows how it is in the game");
    check_value(width_of("NovaTouch_Place", TouchControls::kPad, 0), usual, "and on a page");
    test.call("NovaTouch_SetAside", {static_cast<int>(TouchControls::kX)});
    check_value(test.call("NovaTouch_IsAway", {static_cast<int>(TouchControls::kX)}), true, "NovaTouch_IsAway knows that at once");
    check_value(test.call("NovaTouch_IsAway", {static_cast<int>(TouchControls::kA)}), false, "and that A is there");
    check_value(test.call("NovaTouch_IsAway", {10}), false, "no such button");
    test.call("NovaTouch_SetUse", {2});
    test.input.touch.pieces(-2);
    check(width_of("NovaTouch_Seen", TouchControls::kPad) < 1.3 * usual && width_of("NovaTouch_Seen", TouchControls::kPad) > usual, "NovaTouch_Seen knows the ring of the stick");
    check_value(test.call("NovaTouch_Size"), 1.5, "NovaTouch_Size is what the player has chosen");
    test.call("NovaTouch_Choose", {true, 0, 0.5});
    check_value(test.call("NovaTouch_Size"), 1, "while nobody has chosen one they are as large as on a page");
    test.input.touch.set_screen({1080, 2340, 3});
    check(std::fabs(test.call("NovaTouch_Size").real() - 1.3) < 0.001, "and larger on an upright phone");
    test.input.touch.set_screen({2340, 1080, 3});
    test.call("NovaTouch_Choose", {false, 1, 0.5});
    test.input.touch.hide();
    test.input.touch.show();
    const auto part = [&](size_t number) {
        const Value given = test.call("NovaTouch_Part");
        return given.array() && given.array()->values.size() == 4 ? given.array()->values[number] : Value();
    };
    check_value(part(0), 0, "NovaTouch_Part begins where the game's picture does");
    check_value(part(2), 1920, "and is as wide");
    test.call("NovaTouch_Fill", {true});
    check_value(part(0), 210, "when that fills the screen the part lies in its middle");
    check_value(part(3), 1080, "and is as high as before");
    test.call("NovaTouch_Fill", {false});
    const Value edges = test.call("NovaWindow_Edges");
    check(edges.array() && edges.array()->values.size() == 4, "NovaWindow_Edges gives four numbers");
    const auto shows_start = [&](double time) {
        const std::vector<TouchControls::Piece>& pieces = test.input.touch.pieces(time);
        return std::any_of(pieces.begin(), pieces.end(), [](const TouchControls::Piece& one) { return one.place == TouchControls::kStart; });
    };
    test.call("NovaTouch_SetAside", {static_cast<int>(TouchControls::kStart)});
    test.call("NovaTouch_SetAside", {10});
    check(!shows_start(0) && !shows_start(1) && shows_start(2), "NovaTouch_SetAside hides a button, and it comes back by itself");
    test.call("NovaTouch_SetFaint", {static_cast<int>(TouchControls::kStart)});
    test.call("NovaTouch_SetFaint", {10});
    test.input.touch.pieces(3);
    test.call("NovaTouch_SetFaint", {static_cast<int>(TouchControls::kStart)});
    check(shows_start(4) && test.input.touch.pieces(4).front().opacity > 0.4f, "NovaTouch_SetFaint leaves it there");
    check_value(test.call("NovaTouch_Tapped"), false, "nobody has tapped");
    check_value(test.call("NovaMouse_Clicks"), false, "nor clicked");
    test.input.add_fingers({{1, 1170, 540, 2}});
    test.input.begin_step(1);
    check_value(test.call("NovaTouch_Tapped"), true, "a finger beside the buttons");
    check_value(test.call("NovaAnything_Pressed"), true, "that is anything");
    const double x = 1170 - test.input.touch.game().x, y = 540 - test.input.touch.game().y;
    check_value(test.call("NovaTap_Take", {x + 1, y, 100, 100}), -1, "a thing beside it");
    check_value(test.call("NovaTap_Take", {x - 50, y, 100, 1}), 0.5, "NovaTap_Take says where on a thing it is");
    check_value(test.call("NovaTap_Take", {x - 50, y, 100, 1}), -1, "and only once");
    test.call("NovaTap_Give", {x, y});
    check_value(test.call("NovaTap_Catch", {x + 1, y, 100, 100}), -1, "NovaTap_Catch: nobody has come there");
    check_value(test.call("NovaTap_Catch", {x - 50, y, 100, 1}), 0, "NovaTap_Catch says which pointer it is, also of one that was given back");
    check_value(test.call("NovaTouch_Finger"), 132, "NovaTouch_Finger is as large on a screen as a finger needs it");
    test.input.add_fingers({});
    test.input.begin_step(2);
    check_value(test.call("NovaTouch_Tapped"), false, "it comes in one step only");
    check_value(test.call("NovaAnything_Pressed"), false, "and a button that is still held is nothing new");
    test.input.touch.hide();
}

void try_window(TestEngine& test) {
    for (const char* name : {"window_get_width", "window_get_height", "window_get_x", "window_get_y", "window_get_fullscreen",
                             "display_get_width", "display_get_height"}) {
        check(test.call(name).holds_real(), std::string(name) + " gives a number");
    }
    check_value(test.call("window_has_focus"), 1, "window_has_focus");
    check_value(test.call("NovaWindow_Choice"), has_windows(), "NovaWindow_Choice");
    check(test.call("NovaWindow_Density").real() > 0, "NovaWindow_Density gives pixels for a unit");
    check(test.call("window_get_visible_rects", {0, 0, 100, 100}).array() != nullptr, "window_get_visible_rects gives an array");
    // What the player has chosen for a display with HDR lies in the window until somebody does it (app/hdr_picture.h), who says there what is possible.
    HdrChoice& hdr = test.window.hdr;
    check_value(test.call("NovaWindow_Hdr"), 0, "NovaWindow_Hdr without such a display");
    hdr.state = HdrChoice::kPossible;
    check_value(test.call("NovaWindow_Hdr"), 1, "NovaWindow_Hdr where there is one");
    hdr.state = HdrChoice::kShown;
    check_value(test.call("NovaWindow_Hdr"), 2, "NovaWindow_Hdr while it is used");
    test.call("NovaWindow_SetHdr", {false, 150});
    check(!hdr.wanted && hdr.white == 150, "NovaWindow_SetHdr takes both");
    test.call("NovaWindow_SetHdr", {true, 0});
    check(hdr.wanted && hdr.white == 0, "and that everything is as at the beginning");
    hdr.state = HdrChoice::kNowhere;
    // The same for a display that is faster than the game (app/between_steps.cpp).
    SmoothChoice& smooth = test.window.smooth;
    check(smooth.wish == SmoothChoice::kAutomatic, "nobody has chosen yet");
    for (const int state : {2, 1, 0}) {
        smooth.state = static_cast<SmoothChoice::State>(state);
        check_value(test.call("NovaWindow_Smooth"), state, "NovaWindow_Smooth");
    }
    for (const int wish : {1, 2, 0}) {
        test.call("NovaWindow_SetSmooth", {wish});
        check(smooth.wish == static_cast<SmoothChoice::Wish>(wish), "NovaWindow_SetSmooth takes " + std::to_string(wish));
    }
}

void try_system(TestEngine& test) {
    test.clock.begin_step(0);
    test.clock.begin_step(0);
    check_value(test.call("get_timer"), static_cast<double>(test.clock.microseconds()), "get_timer");
    check_value(test.read("delta_time"), static_cast<double>(test.clock.step_microseconds()), "delta_time");
    check_value(test.read("current_time"), static_cast<double>(test.clock.microseconds() / 1000), "current_time");
    check(test.call("os_get_language").text() != nullptr, "os_get_language gives a text");
    check(test.call("os_get_region").text() != nullptr, "os_get_region gives a text");
    check_value(test.call("environment_get_variable", {"BEYOND_NO_SUCH_VARIABLE"}), "", "environment_get_variable");
    check_value(test.call("os_is_paused"), 0, "os_is_paused");
    check_value(test.call("extension_exists", {"Steam"}), 0, "extension_exists");
    check_value(test.call("parameter_string", {1}), "", "parameter_string");
    check_value(test.read("debug_mode"), 0, "debug_mode");
    const Value map = test.call("os_get_info");
    check(map.holds_real() && map.real() >= 0, "os_get_info gives a map: " + show(map));
    test.call("ds_map_destroy", {map});

    // Every asset is found by its name, and its kind has the number that GameMaker gives.
    const Game& game = test.engine->game;
    const auto look = [&](const auto& list, Thing thing) {
        for (size_t i = 0; i < list.size(); i++) {
            const std::string name(list[i].name);
            check_value(test.call("asset_get_index", {name}), Value::reference(thing, static_cast<int32_t>(i)), "asset_get_index " + name);
            check_value(test.call("asset_get_type", {name}), static_cast<int>(thing), "asset_get_type " + name);
        }
    };
    look(game.objects, Thing::kObject);
    look(game.sprites, Thing::kSprite);
    look(game.sounds, Thing::kSound);
    look(game.rooms, Thing::kRoom);
    look(game.fonts, Thing::kFont);
    look(game.shaders, Thing::kShader);
    look(game.sequences, Thing::kSequence);
    check_value(test.call("asset_get_index", {"no such thing"}), -1, "asset_get_index without such an asset");
    check_value(test.call("asset_get_type", {"no such thing"}), -1, "asset_get_type without such an asset");
    check_value(test.call("asset_get_index", {"show_message"}), -1, "a function of GameMaker is no asset");

    // The game makes `show_error` end it only when it says so.
    test.call("show_error", {"an error that is only shown", false});
    check(!test.engine->world.ended(), "show_error goes on");
    test.call("show_error", {"an error that ends the game", true});
    check(test.engine->world.ended(), "show_error ends the game");
    test.call("gamepad_is_connected", {"text"}, true);
}

// What there is for the corner of the picture.
void try_frame_rate(TestEngine& test) {
    FrameRate& rate = test.engine->about.frame_rate;
    check_value(test.call("beyond_frame_rate"), -1, "nobody knows how many pictures there are");
    for (int picture = 0; picture <= 100; picture++) rate.shown(1 + picture / 50.0, 0.025);
    check_value(test.call("beyond_frame_rate"), 50, "pictures in the last second");
    const double longest = test.call("beyond_longest_frame").real();
    check(longest > 19.99 && longest < 20.01, "the longest time between two, in milliseconds: " + std::to_string(longest));
    check_value(test.call("beyond_looks"), "", "no place is drawn");
    test.call("beyond_over", {Value()});
}

// What Options > About says about the device, and what a player can send us.
void try_device(TestEngine& test, const std::string& folder) {
    AboutProgram& about = test.engine->about;
    about.version = "2.4.0";
    about.device = {"Android 14", "Retroid Pocket Flip 2"};
    about.chip = "Adreno (TM) 650";
    for (int picture = 0; picture <= 60; picture++) {
        test.call("beyond_place", {"The forest", true});
        about.pace.shown(1 + picture / 50.0);
    }
    const Value device = test.call("beyond_device");
    const Value* const lines = device.structure() ? device.structure()->find("lines") : nullptr;
    check(lines && lines->array() && lines->array()->values.size() == 2, "beyond_device gives two lines");
    if (!lines || !lines->array() || lines->array()->values.size() != 2) return;
    const Array* const first = lines->array()->values[0].array();
    check(first && first->values.size() == 4, "the first one has four parts");
    if (first && first->values.size() == 4) check_value(first->values[3], "Adreno 650", "what draws");

    const std::string log = folder + "/log.txt", name = home_folder().substr(home_folder().find_last_of("/\\") + 1);
    std::string error;
    FILE* const file = open_to_write(log, error);
    check(file != nullptr, "a log: " + error);
    if (!file) return;
    fprintf(file, "%s\nin /media/%s/stick\n\xC3\xBC\n", std::string(60000, 'x').c_str(), name.c_str());
    fclose(file);
    test.options.log = log;
    check_value(test.call("beyond_copy_device"), false, "nothing is copied where there is no clipboard");
    if (SDL_VideoInit("dummy") != 0) return;
    check_value(test.call("beyond_copy_device"), true, "it is copied");
    const std::string copied = clipboard();
    check(copied.rfind("2.4.0, Android 14, Retroid Pocket Flip 2, Adreno 650\n", 0) == 0, "it begins with the device: " + copied.substr(0, 100));
    check(copied.find("The forest: 50 pictures a second, the slowest took 20 ms") != copied.npos, "it has the places");
    check(copied.size() < 51000 && copied.find("log.txt:\n") != copied.npos, "only the end of a long log: " + std::to_string(copied.size()));
    if (!name.empty()) check(copied.find("in /media/~/stick\n??\n") != copied.npos, "nobody's name is in it: " + copied.substr(copied.size() - 60));

    // The start before did not end by itself
    const auto log_before = [&] {
        const Value now = test.call("beyond_device");
        const Value* const there = now.structure() ? now.structure()->find("log_before") : nullptr;
        return there ? *there : Value();
    };
    check_value(log_before(), false, "there is one log");
    const std::string before = folder + "/log-before.txt", last = "Floor 9";
    check(write_quickly(before, {reinterpret_cast<const uint8_t*>(last.data()), last.size()}, error), "another log: " + error);
    test.options.log_before = before;
    check_value(log_before(), true, "there are two");
    check_value(test.call("beyond_copy_device"), true, "both are copied");
    const std::string both = clipboard(), title = "\nThe start before did not end by itself. Its log, log-before.txt:\n";
    check(both == copied + title + last, "the newer one first: " + both.substr(copied.size()));
    test.options.log_before.clear();
    SDL_VideoQuit();
}

// The benchmark, without its scripts: what it counts, what it says, and that the save folder does not notice.
void try_benchmark(TestEngine& test, const std::string& folder) {
    Engine& engine = *test.engine;
    Journey& journey = engine.about.journey;
    check_value(test.call("beyond_bench_asked"), false, "nobody has asked for it");
    check(test.call("beyond_bench_result").is_undefined(), "there is no result yet");
    const uint32_t next = Random(engine.random).draw();
    test.call("beyond_bench_begin");
    engine.random.draw();
    test.call("ini_open", {"options.ini"});
    test.call("ini_write_real", {"Benchmark", "it was here", 1});
    test.call("ini_close");
    const std::string file = folder + "/bench.txt";
    test.call("file_text_close", {test.call("file_text_open_write", {"bench.txt"})});
    std::vector<uint8_t> ignored;
    std::string error;
    check(engine.files.settle(error) && !read_file(file, ignored), "nothing is written meanwhile" + error);
    TimeSpent spent;
    spent.add(TimeSpent::kDrawing, 0.004);
    for (const char* const name : {"The valley", "The hall"}) {
        test.call("beyond_bench_place", {name});
        for (int picture = 0; picture <= 50; picture++) journey.benchmark.shown(1 + picture / 50.0, 0.025, spent);
        test.call("beyond_bench_place", {""});
        journey.benchmark.shown(9, 0.025, spent);
        check_value(test.call("beyond_bench_measure"), false, "in tests every computer draws equally fast");
        check_value(test.call("beyond_bench_ready"), true, "the flat view needs nothing");
    }
    check(test.call("beyond_bench_result").is_undefined(), "there is none before the end");
    test.call("beyond_bench_end", {true});
    check(!journey.is_on && engine.random.draw() == next, "the dice lie as before");
    const Value result = test.call("beyond_bench_result");
    const auto part = [](const Value& whole, const char* name) {
        const Value* const there = whole.structure() ? whole.structure()->find(name) : nullptr;
        return there ? *there : Value();
    };
    check_value(part(result, "rate"), 50, "pictures a second");
    check_value(part(result, "drawing"), 4, "the milliseconds for one");
    check_value(part(result, "verdict"), "The flat view runs smoothly here.", "the verdict");
    check_value(part(result, "better"), -1, "nothing is better");
    const Value places = part(result, "places");
    check(places.array() && places.array()->values.size() == 2, "two places");
    if (places.array() && places.array()->values.size() == 2) check_value(part(places.array()->values[1], "name"), "The hall", "the second one");
    std::string text;
    for (const std::string& line : journey.lines(engine)) text += line + "\n";
    check(text.find("The hall                      50.0      20.0 ms   4.00 ms   4.00 ms\n") != text.npos, "a line for every place:\n" + text);

    // Ended in the middle
    test.call("beyond_bench_begin");
    test.call("beyond_bench_place", {"The valley"});
    test.call("beyond_bench_end", {false});
    check(test.call("beyond_bench_result").is_undefined(), "without a result");
    test.call("beyond_bench_end", {true});
    check(test.call("beyond_bench_result").is_undefined(), "and nothing else can end");
    test.call("file_text_close", {test.call("file_text_open_write", {"bench.txt"})});
    check(engine.files.settle(error) && read_file(file, ignored), "the folder is open again" + error);
}

// Everything that the game names is there, except for the functions that are missing in GameMaker's own player, too.
void try_names(TestEngine& test) {
    const std::string known = " ProcIdExists ProcIdKill ProcessExecuteAsync ExecutedProcessReadFromStandardOutput ExecutedProcessWriteToStandardInput "
                              "FreeExecutedProcessStandardOutput FreeExecutedProcessStandardInput Dungeon_LoadLevel ";
    for (const std::string_view name : test.engine->scripts.missing()) {
        check(known.find(" " + std::string(name) + " ") != known.npos, "there is no function " + std::string(name));
    }
    // GameMaker's own variables. The translator knows some of the names itself. `health` only names a part of a struct.
    const std::string words = " undefined infinity NaN pi argument_count health ";
    for (const Game::Variable& variable : test.engine->game.variables) {
        const std::string name(variable.name);
        if (variable.id != -6 || variable.scope != -1 || variable.uses == 0 || name.rfind("argument", 0) == 0 || words.find(" " + name + " ") != words.npos) continue;
        const OwnVariable* const own = test.engine->scripts.own_variables.find(test.engine->memory.names.number(name));
        check(own != nullptr, "there is no variable " + name);
    }
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 3) {
        printf("test_library_system REFERENCE FOLDER\n");
        return 2;
    }
    TestEngine test;
    test.input.controllers.add_script({{1, 0, 4}});
    test.input.start(false);
    if (!test.open(arguments[1], arguments[2])) return 1;
    try_names(test);
    try_sound(test);
    try_controllers(test);
    try_keys_and_pointer(test);
    try_window(test);
    try_frame_rate(test);
    try_device(test, arguments[2]);
    try_benchmark(test, arguments[2]);
    try_system(test);
    test.input.stop();
    return result();
}
