// The command line, a word a line: app/options.cpp.
#include "app/options.h"

#include "library/options.h"
#include "tests/fuzz/input.h"

namespace beyond {

void fuzz_options(Bytes file) {
    std::vector<std::string> words = {"beyond", ""};
    for (const char letter : text_of(file)) {
        if (letter != '\n' && letter != '\0') words.back() += letter;
        else if (words.size() < 40) words.emplace_back();
        else break;
    }
    std::vector<const char*> arguments;
    for (const std::string& word : words) arguments.push_back(word.c_str());
    Options options;
    std::string error;
    const bool good = read_options(static_cast<int>(arguments.size()), arguments.data(), options, error);
    must(good == error.empty(), "there is a reason if an option is wrong");
}

}  // namespace beyond
