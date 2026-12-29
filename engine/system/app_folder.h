// Where the app keeps what belongs to the player: the original game, saves, messages. docs/PLATFORMS.md, "Where things lie".
#pragma once

#include <string>

namespace beyond {

struct AppFolder {
    std::string path;              // without a / at its end
    std::string saves;             // a folder in it. Nobody has made it yet
    bool given_by_system = false;  // whether it is the place that the system has for apps, and not one that the player has chosen
};

// Either sign is enough. Players can turn the launcher's command line off.
bool by_launcher();

// In order: --data, the launcher's data folder, the folder beside the program if it has the game, then the system's place.
AppFolder find_app_folder(const std::string& wanted);
// All except the system's place. Empty if none fits.
std::string find_chosen_folder(const std::string& wanted, const std::string& beside_program);

// 3.0.0-beta.1 had other names for these places. What it has left gets the new ones, as long as nothing else has them, so that whoever has played
// it goes on. If the system does not allow that, `folder` leads to the old place this time. Gives what the log has to say, empty if there was
// nothing to do. Only a player who opens the app wants this. It goes away with 3.0.0.
std::string rename_places_of_beta(AppFolder& folder);

// The player's home folder, empty if there is none.
std::string home_folder();

}  // namespace beyond
