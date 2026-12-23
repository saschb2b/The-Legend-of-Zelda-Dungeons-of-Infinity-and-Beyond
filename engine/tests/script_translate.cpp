// Tries the translator with the real code of the game.
//
//   test_script_translate REFERENCE          translates every piece of code of every game file of the reference folder
//   test_script_translate show GAME NAME     prints a function: GameMaker's instructions, and ours below them
#include <chrono>
#include <string>

#include "script/scripts.h"
#include "tests/files.h"

using namespace beyond;

namespace beyond {
struct Engine {};
}  // namespace beyond

namespace {

bool read_game(const std::string& path, Game& game) {
    std::string error;
    if (load_game(path, game, error)) return true;
    printf("wrong: %s: %s\n", path.c_str(), error.c_str());
    return false;
}

int show(const std::string& path, const std::string& name) {
    Game game;
    if (!read_game(path, game)) return 1;
    Memory memory;
    Engine engine;
    Scripts scripts(memory, engine);
    scripts.load(game);
    int found = 0;
    for (size_t code = 0; code < game.codes.size(); code++) {
        if (game.codes[code].name.find(name) == std::string_view::npos) continue;
        printf("%s\n", scripts.show(static_cast<int>(code)).c_str());
        found++;
    }
    return found > 0 ? 0 : 1;
}

void translate(const std::string& path, Failures& failures) {
    if (!has_file(path)) return;
    Game game;
    if (!failures.check(read_game(path, game), path)) return;
    Memory memory;
    Engine engine;
    Scripts scripts(memory, engine);
    scripts.load(game);
    const auto start = std::chrono::steady_clock::now();
    for (const std::string& error : scripts.translate_all()) failures.check(false, error);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    printf("%s: %zu pieces of code in %.3f s\n", path.c_str(), game.codes.size(), seconds);
}

}  // namespace

int main(int count, char** arguments) {
    if (count == 4 && std::string(arguments[1]) == "show") return show(arguments[2], arguments[3]);
    if (count != 2) return printf("what to do is at the top of tests/script_translate.cpp\n"), 2;
    Failures failures;
    for (const char* game : {"game", "oracle", "pictures", "trace"}) translate(std::string(arguments[1]) + "/game/" + game + ".droid", failures);
    if (failures.count > 0) printf("%d mistakes\n", failures.count);
    return failures.count > 0;
}
