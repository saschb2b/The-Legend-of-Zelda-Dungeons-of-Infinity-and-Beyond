// Which language the game speaks if the player has not said it.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace beyond {

// Names of languages are those of BCP 47: "fr", "pt-BR". Systems also write "fr_FR.UTF-8", and that comes to the same.
//
// The best of those that are there for what the player's system asks for, the most wanted first: es for es-MX, and pt-BR for pt-PT if there is
// nothing closer. "" if none of them is there.
std::string choose_language(const std::vector<std::string>& wanted, const std::vector<std::string>& there);

// "pt" of "pt-BR"
std::string_view base_of_language(std::string_view language);

}  // namespace beyond
