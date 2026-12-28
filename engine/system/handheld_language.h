// The language of a handheld whose system keeps it in a file of its own. ROCKNIX, Batocera and Knulli hand it on in the environment as every Linux does.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace beyond {

// Puts the language of muOS or ArkOS before those that the environment has named. Nothing changes on other systems.
void add_handheld_language(std::vector<std::string>& names);

// muOS calls a language by its English name: "French", "Portuguese (BR)". Gives its code, or "" for one that it did not have in 2026
std::string_view language_of_muos(std::string_view name);
// The language in the es_settings.cfg of EmulationStation, or "" if it says none
std::string language_of_emulation_station(std::string_view settings);

}  // namespace beyond
