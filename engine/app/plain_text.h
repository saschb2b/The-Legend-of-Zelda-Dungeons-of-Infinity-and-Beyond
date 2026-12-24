// Texts that were written for a web page, in the few letters that the game can draw.
#pragma once

#include <string>
#include <string_view>

namespace beyond {

// Markdown, as people write the notes of a release, with only two of its signs: every heading begins with "## " and every point of a
// list with "- ". Links are their text alone, pictures and everything else of HTML are gone. A line stays a line. The result only has
// the characters from space to ~, typographic quotes and dashes become plain ones, and letters lose their accents.
std::string plain_text(std::string_view markdown);

}  // namespace beyond
