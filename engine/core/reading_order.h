#pragma once

#include <string>
#include <string_view>

namespace beyond {

// Only the unpointed Hebrew alphabet of the game. A Latin name or a line of numbers alone stays in its own order.
bool right_to_left(std::string_view text);

// For drawing after wrapping. Keep {gold words} and {@buttons} attached to their letters when marked is true.
// The original reading order remains in the catalogue, in scripts and in saves.
std::string visual_line(std::string_view text, bool marked = false);

}  // namespace beyond
