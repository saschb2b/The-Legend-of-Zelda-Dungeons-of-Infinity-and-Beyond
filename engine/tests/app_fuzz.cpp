// Gives each program in fuzz/ the files with which something was wrong once, and some noise. It takes a moment and needs no Clang. Whoever wants
// new files made up, for hours, takes tools/fuzz.py. Two programs are left out, because they need the original: game and additions.
#include <algorithm>
#include <filesystem>
#include <system_error>
#include <vector>

#if defined(__linux__)
#include <sys/resource.h>
#endif

#include "tests/files.h"
#include "tests/fuzz/programs.h"
#include "tests/system_checks.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace {

struct Program {
    const char* name;
    void (*take)(Bytes file);
};
constexpr Program kPrograms[] = {
    {"answer", fuzz_answer}, {"archive", fuzz_archive}, {"cache", fuzz_cache}, {"controllers", fuzz_controllers}, {"devices", fuzz_devices},
    {"home", fuzz_home}, {"json", fuzz_json}, {"models", fuzz_models}, {"notes", fuzz_notes}, {"options", fuzz_options}, {"picture", fuzz_picture},
    {"releases", fuzz_releases}, {"save", fuzz_save}, {"shaders", fuzz_shaders}, {"sounds", fuzz_sounds}, {"statistics", fuzz_statistics}, {"unzip", fuzz_unzip},
};

// Every folder in there has the name of a program. This ends in the middle if a rule is broken, and the last line says with which file.
void give_known_files() {
    const fs::path known = BEYOND_KNOWN_FILES;  // the folder in this checkout, from CMakeLists.txt
    std::error_code problem;
    size_t count = 0;
    for (const Program& program : kPrograms) {
        for (const fs::directory_entry& one : fs::directory_iterator(known / program.name, problem)) {
            const std::vector<uint8_t> file = read_file(one.path().string());
            printf("%s: %s, %zu bytes\n", program.name, one.path().filename().string().c_str(), file.size());
            fflush(stdout);
            check(!file.empty(), "it can be read");
            program.take(view(file));
            count++;
        }
    }
    check(count >= 8, "there are only " + std::to_string(count) + " files in " + known.string());
}

void give_noise() {
    constexpr int kFiles = 100;
    constexpr size_t kLongest = 600;
    TestDice dice;
    for (const Program& program : kPrograms) {
        printf("%s: noise\n", program.name);
        fflush(stdout);
        program.take({});
        for (int i = 0; i < kFiles; i++) {
            std::vector<uint8_t> file(1 + dice.below(kLongest));
            // Half of them are letters, which get further into a text.
            for (uint8_t& byte : file) byte = static_cast<uint8_t>(i % 2 ? dice.roll() >> 8 : ' ' + dice.below(95));
            program.take(view(file));
        }
    }
}

// None of these files has a reason to ask for much. Two of them once took 512 MB and 1.7 GB.
void check_memory() {
#if defined(__linux__)
    constexpr long kMost = 300 * 1024;  // KB, with room for the checks of a compiler
    rusage used = {};
    getrusage(RUSAGE_SELF, &used);
    check(used.ru_maxrss < kMost, "it took " + std::to_string(used.ru_maxrss) + " KB");
#endif
}

}  // namespace

int main() {
    give_known_files();
    give_noise();
    check_memory();
    return result();
}
