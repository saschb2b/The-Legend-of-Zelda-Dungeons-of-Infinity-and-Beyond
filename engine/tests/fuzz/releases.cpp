// The list of releases and what follows from it: app/releases.cpp, app/plain_text.cpp, app/update_steps.cpp.
#include "app/releases.h"

#include "app/update_steps.h"
#include "tests/fuzz/input.h"

namespace beyond {

void fuzz_releases(Bytes file) {
    const std::string_view json = text_of(file);
    std::vector<Release> releases;
    if (!read_releases(json, releases)) return;
    for (size_t i = 0; i < releases.size(); i++) {
        const Release& release = releases[i];
        must(i == 0 || !(releases[i - 1].version < release.version), "the newest comes first");
        Version same;
        must(read_version(text_of(release.version), same) && same == release.version, "a version is the same as a text");
        for (const ReleaseFile& one : release.files) must(one.checksum.size() == 64, "a file without a checksum is left out");
    }
    for (const char* const text : {"2.9.0", "3.0.0-beta.1", "0.0.1"}) {
        Version installed;
        must(read_version(text, installed), "this is a version");
        if (releases.empty()) continue;
        const std::string notes = notes_between(releases, &installed, releases[0].version);
        for (const char letter : notes) must((letter >= ' ' && letter <= '~') || letter == '\n', "the game can draw every letter");
        UpdateSteps steps(text, {UpdateSteps::Way::kReplaces, "Game.zip", "folder/The game"});
        steps.ask("check");
        steps.next(0);
        steps.listed(json);
        steps.ask("install");
        if (steps.next(1) == UpdateSteps::kLoadFile) must(steps.file().checksum.size() == 64, "nothing is loaded without a checksum");
    }
}

}  // namespace beyond
