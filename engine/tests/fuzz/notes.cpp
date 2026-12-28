// The Markdown of a release: app/plain_text.cpp. A long one has to be done soon.
#include "app/plain_text.h"

#include "core/text.h"
#include "tests/fuzz/input.h"

namespace beyond {

void fuzz_notes(Bytes file) {
    const std::string plain = plain_text(text_of(file));
    for (size_t at = 0; at < plain.size();) {
        const uint32_t letter = read_character(plain, at);
        must((letter >= ' ' && letter <= '~') || letter == '\n' || (letter >= 0xC0 && letter <= 0x17F), "the game can draw every letter");
    }
}

}  // namespace beyond
