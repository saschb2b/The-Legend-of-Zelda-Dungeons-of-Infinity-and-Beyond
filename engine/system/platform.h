// What scripts want to know from the system besides window, input, files and sound.
#pragma once

#include <string>
#include <string_view>

namespace beyond {

// The player's language in two small letters ("en") and the country in two large ones ("US"). Empty if the system does not say.
std::string system_language();
std::string system_region();

// An environment variable, empty if there is none.
std::string environment(const std::string& name);

std::string clipboard();
void set_clipboard(const std::string& text);

// One line on the standard output, right away. That belongs to show_debug_message(), all other messages go to log_line().
void print_line(std::string_view text);

}  // namespace beyond
