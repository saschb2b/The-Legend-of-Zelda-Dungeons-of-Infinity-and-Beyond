// The lines in which a server answers, and addresses: system/download.cpp.
#include <algorithm>

#include "system/connection.h"
#include "tests/fuzz/input.h"

namespace beyond {

void fuzz_answer(Bytes file) {
    std::string_view text = text_of(file);
    Answer answer;
    bool left = false;
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        answer.read_line(text.substr(0, end));
        must(answer.leaves_https || !left, "who has left https does not come back to it");
        left = answer.leaves_https;
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    const std::string address(text_of(file));
    const auto begins = [&](const char* words) { return address.rfind(words, 0) == 0; };
    if (can_be_loaded(address)) must(begins("https://") || begins("http://localhost") || begins("http://127.0.0.1"), "without https only from this computer");
}

}  // namespace beyond
