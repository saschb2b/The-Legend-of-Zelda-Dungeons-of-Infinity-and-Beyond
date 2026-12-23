// Where the app keeps what belongs to the player: the original game, saves, messages. docs/PLATFORMS.md, "Where things lie".
#pragma once

#include <string>

namespace beyond {

struct AppFolder {
    std::string path;           // without a / at its end
    std::string saves;          // a folder in it. Nobody has made it yet
    bool given_by_system = false;  // whether it is the place that the system has for apps, and not one that the player has chosen
};

// The first one that fits: `wanted`, if that is not empty, then the folder of the program, if there is a sign of the game in it,
// then the system's place.
AppFolder find_app_folder(const std::string& wanted);
// The same decision with the folder of the program and the system's place given, for tests.
AppFolder choose_app_folder(const std::string& wanted, const std::string& beside_program, const std::string& systems_place);

// Up to version 2.2.4 the saves of a PC lay in the player's home folder. If there are none yet in the system's place, this copies them there.
// If it fails the game uses the old folder once more: `folder.saves` then leads there, and the log says why.
void bring_old_saves(AppFolder& folder, const std::string& home);
// The player's home folder, empty if there is none.
std::string home_folder();

}  // namespace beyond
