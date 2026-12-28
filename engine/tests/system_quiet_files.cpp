// The texts that nobody waits for: what the game sees of them and when, what the disk has when the program is killed at any moment, and that a slow or
// full one changes nothing for the game. All of it lies in test_system_quiet_files.tmp, which is removed before and afterwards.
#include <SDL.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <csignal>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "core/random.h"
#include "system/files.h"
#include "system/quiet_files.h"
#include "system/real_files.h"
#include "tests/system_checks.h"

using namespace beyond;
namespace fs = std::filesystem;

namespace {

const char* const kFolder = "test_system_quiet_files.tmp";

// What another start of the program finds
std::string text_on_disk(const fs::path& saves, const char* name) {
    std::vector<uint8_t> file;
    std::string text;
    if (!read_file((saves / name).string(), file)) return "<nothing>";
    return QuietFiles::unpack(file, text) ? text : "<damaged>";
}

struct Place {
    fs::path root, saves;
    Files files;
    std::string error;

    explicit Place(const char* name) : root(fs::path(kFolder) / name), saves(root / "saves") {
        fs::create_directories(root / "game");
        std::ofstream(root / "game/game.droid") << "the game";
        check(files.open((root / "game").string(), saves.string(), error), "open " + error);
    }
};

void check_order() {
    Place place("order");
    {
        QuietFiles quiet(place.files);
        check(quiet.read("stairs-0").empty(), "nothing yet");
        quiet.write("stairs-0", "first");
        check(quiet.read("stairs-0") == "first" && text_on_disk(place.saves, "stairs-0") == "<nothing>", "for the game alone");
        quiet.send();
        quiet.wait();
        check_same(text_on_disk(place.saves, "stairs-0"), "first", "for everybody");
        for (const char* text : {"second", "third"}) quiet.write("stairs-0", text), quiet.write("stairs-1", text), quiet.send();
        quiet.remove("stairs-1");
        check(quiet.read("stairs-1").empty() && quiet.read("stairs-0") == "third", "the last word counts");
        quiet.wait();
        check(text_on_disk(place.saves, "stairs-0") == "third" && !fs::exists(place.saves / "stairs-1"), "on the disk, too");
        quiet.remove("stairs-1");
        quiet.write("stairs-0", "last");
        quiet.send();
    }
    check_same(text_on_disk(place.saves, "stairs-0"), "last", "whoever goes waits for it");
    QuietFiles again(place.files);
    check_same(again.read("stairs-0"), "last", "the next start finds it");
    again.write("stairs-0", "not sent");
    check(text_on_disk(place.saves, "stairs-0") == "last", "nothing goes by itself");
}

// A tent that could not write its players takes nothing away.
void check_players() {
    Place place("players");
    QuietFiles quiet(place.files);
    quiet.write("stairs-0", "floor");
    quiet.wait();
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    if (geteuid() == 0) return;
    const std::string players = "players";
    const Bytes bytes{reinterpret_cast<const uint8_t*>(players.data()), players.size()};
    fs::permissions(place.saves, fs::perms::owner_read | fs::perms::owner_exec);
    check(place.files.write("Users", bytes, place.error) && !place.files.settle(place.error), "the disk refuses the players");
    quiet.remove_after_players("stairs-0");
    quiet.send();
    check(quiet.read("stairs-0") == "floor", "so the floor stays");
    fs::permissions(place.saves, fs::perms::owner_all);
    place.files.try_again();
    check(place.files.settle(place.error), "now it takes them");
    quiet.send();
    quiet.wait();
    check(quiet.read("stairs-0").empty() && !fs::exists(place.saves / "stairs-0"), "and the floor goes");
#endif
    quiet.write("stairs-0", "floor");
    quiet.remove_after_players("stairs-0");
    quiet.write("stairs-0", "another");
    quiet.wait();
    check_same(text_on_disk(place.saves, "stairs-0"), "another", "one that is written again stays");
    quiet.remove_after_players("nothing");
    quiet.wait();
    check(!fs::exists(place.saves / "nothing"), "nothing to remove");
}

// An unreadable floor can still be removed: only its folder needs to be writable for that.
void check_unreadable() {
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    if (geteuid() == 0) return;
    Place place("unreadable");
    const fs::path floor = place.saves / "stairs-0";
    {
        QuietFiles before(place.files);
        before.write("stairs-0", "the floor before");
        before.send();
    }
    fs::permissions(floor, fs::perms::none);
    fs::create_directory(place.saves / "Users.new");
    QuietFiles quiet(place.files);
    quiet.remove_after_players("stairs-0");
    const uint8_t players[] = {1, 2, 3};
    check(place.files.write("Users", {players, sizeof players}, place.error) && !place.files.settle(place.error), "the tent cannot save");
    quiet.wait();
    if (fs::exists(floor)) fs::permissions(floor, fs::perms::owner_all);
    check_same(text_on_disk(place.saves, "stairs-0"), "the floor before", "even an unreadable floor waits for the players");
    fs::remove(place.saves / "Users.new");
    place.files.try_again();
    check(place.files.settle(place.error), "the tent can save again");
    quiet.wait();
    check(!fs::exists(floor), "only now is the old floor gone");
#endif
}

void check_sealed() {
    Place place("sealed");
    QuietFiles quiet(place.files);
    quiet.write("stairs-0", "before");
    quiet.wait();
    place.files.seal(true);
    quiet.write("stairs-0", "another");
    quiet.remove("stairs-0");
    quiet.wait();
    check(quiet.read("stairs-0") == "before" && text_on_disk(place.saves, "stairs-0") == "before", "nothing changes in a sealed folder");
}

// Cut off anywhere, and with any byte changed
void check_damage() {
    std::string text, back;
    for (int i = 0; i < 3000; i++) text += std::to_string(i * i) + ",";
    const std::vector<uint8_t> whole = QuietFiles::pack(text);
    check(QuietFiles::unpack(whole, back) && back == text, "whole");
    int read_anyway = 0;
    for (size_t size = 0; size < whole.size(); size++) read_anyway += QuietFiles::unpack({whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size)}, back) || !back.empty();
    check_same(read_anyway, 0, "cut off");
    for (size_t at = 0; at < whole.size(); at++) {
        std::vector<uint8_t> other = whole;
        other[at] ^= 0x10;
        read_anyway += QuietFiles::unpack(other, back) && back != text;
    }
    check_same(read_anyway, 0, "damaged");
    Place place("damage");
    std::ofstream(place.saves / "stairs-0", std::ios::binary) << "beyond text 1\r\n";
    std::ofstream(place.saves / "stairs-1", std::ios::binary) << "";
    QuietFiles quiet(place.files);
    check(quiet.read("stairs-0").empty() && quiet.read("stairs-1").empty(), "the game finds nothing there");
}

// A floor that is too large to read back must not take the place of one that works.
void check_large() {
    Place place("large");
    {
        QuietFiles quiet(place.files);
        quiet.write("stairs-0", "the floor before");
        quiet.wait();
        quiet.write("stairs-0", std::string((16 << 20) + 1, 'a'));
        quiet.send();
    }
    check_same(text_on_disk(place.saves, "stairs-0"), "the floor before", "the next start can still read the floor");
}

// The folder goes while somebody plays, and the next floor is there again.
void check_folder() {
    Place place("folder");
    QuietFiles quiet(place.files);
    quiet.write("stairs-0", "one floor");
    quiet.wait();
    fs::remove_all(place.saves);
    quiet.write("stairs-0", "the next");
    quiet.wait();
    check_same(text_on_disk(place.saves, "stairs-0"), "the next", "a new folder");
}

// Much to pack and to write is slower than any card. The game must not notice.
void check_waits() {
#if !defined(__EMSCRIPTEN__)
    Place place("slow");
    Random random(7);
    std::string large;
    for (int i = 0; i < 400000; i++) large += std::to_string(random.draw());
    QuietFiles quiet(place.files);
    const auto begin = std::chrono::steady_clock::now();
    const auto passed = [&] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count(); };
    quiet.write("large", std::move(large));
    quiet.send();
    double longest = passed();
    for (int i = 0; i < 200; i++) {
        const double before = passed();
        quiet.write("stairs-0", std::string(5000, 'x') + std::to_string(i));
        quiet.send();
        longest = std::max(longest, passed() - before);
    }
    const double sent = passed();
    quiet.wait();
    printf("      sent after %.1f ms, the longest call took %.2f ms\n", sent, longest);
    check(sent < 200 && longest < 100, "nobody waits for it");
#endif
}

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
void check_full() {
    Place place("full");
    QuietFiles quiet(place.files);
    quiet.write("stairs-0", "the floor before");
    quiet.wait();
    Random random(3);
    std::string large;
    for (int i = 0; i < 40000; i++) large += std::to_string(random.draw());
    signal(SIGXFSZ, SIG_IGN);
    rlimit before{};
    getrlimit(RLIMIT_FSIZE, &before);
    rlimit small = before;
    small.rlim_cur = 20000;
    if (setrlimit(RLIMIT_FSIZE, &small) != 0) return;
    quiet.write("stairs-0", large);
    quiet.wait();
    check(text_on_disk(place.saves, "stairs-0") == "the floor before" && place.files.trouble() == Files::Trouble::kNone, "a full disk keeps the one before, and nobody is told");
    check(!fs::exists(place.saves / "stairs-0.new"), "nothing is left over");
    quiet.remove("stairs-0");
    quiet.wait();
    check(!fs::exists(place.saves / "stairs-0"), "one can remove it there");
    setrlimit(RLIMIT_FSIZE, &before);
}

// Killed at any moment while it writes one after the other: what the next start finds is whole, and not older than what had arrived.
void check_killed() {
    Place place("killed");
    Random random(11);
    int found = 0, wrong = 0, older = 0;
    for (int round = 0; round < 60; round++) {
        int ways[2];
        if (pipe(ways) != 0) return;
        const pid_t child = fork();
        if (child == 0) {
            QuietFiles quiet(place.files);
            for (int number = 1;; number++) {
                quiet.write("stairs-0", "{" + std::string(static_cast<size_t>(3000 + number % 7), 'a') + std::to_string(number) + "}");
                quiet.wait();
                [[maybe_unused]] const auto told = ::write(ways[1], &number, sizeof number);
            }
        }
        close(ways[1]);
        SDL_Delay(random.draw() % 25);
        kill(child, SIGKILL);
        waitpid(child, nullptr, 0);
        int arrived = 0, number = 0;
        while (read(ways[0], &number, sizeof number) == static_cast<ssize_t>(sizeof number)) arrived = number;
        close(ways[0]);
        const std::string text = text_on_disk(place.saves, "stairs-0");
        if (text == "<nothing>") {
            older += arrived > 0;
            continue;
        }
        found++;
        wrong += text.empty() || text.front() != '{' || text.back() != '}';
        const size_t digits = text.find_last_of('a') + 1;
        older += wrong == 0 && atoi(text.c_str() + digits) < arrived;
        fs::remove(place.saves / "stairs-0");
    }
    printf("      killed 60 times, %d of them left a text\n", found);
    check(found > 10 && wrong == 0 && older == 0, "whole and not too old");
}
#endif

void check_dice() {
    Random one(5), other(6);
    for (int i = 0; i < 1234; i++) one.draw();
    const Random::State state = one.state();
    std::vector<uint32_t> first, second;
    for (int i = 0; i < 100; i++) first.push_back(one.draw());
    other.put_back(state);
    for (int i = 0; i < 100; i++) second.push_back(other.draw());
    check(first == second, "the dice go on from where they were");
}

}  // namespace

int main() {
    std::error_code ignored;
    fs::remove_all(kFolder, ignored);
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    check_killed();  // before any other thread is there
#endif
    check_order();
    check_large();
    check_folder();
    check_players();
    check_unreadable();
    check_sealed();
    check_damage();
    check_waits();
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    check_full();
#endif
    check_dice();
    fs::remove_all(kFolder, ignored);
    return result();
}
