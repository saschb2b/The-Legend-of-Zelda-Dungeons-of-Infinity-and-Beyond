// The Markdown of a release: app/plain_text.cpp. A long one has to be done soon.
#include "app/plain_text.h"

#include "tests/fuzz/input.h"

namespace beyond {

void fuzz_notes(Bytes file) {
    const std::string plain = plain_text(text_of(file));
    for (const char letter : plain) must((letter >= ' ' && letter <= '~') || letter == '\n', "the game can draw every letter");
}

}  // namespace beyond
