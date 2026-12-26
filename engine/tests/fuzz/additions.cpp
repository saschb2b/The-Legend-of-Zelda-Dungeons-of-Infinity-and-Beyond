// beyond.pack, our additions over the original: data/additions.cpp. As in game.cpp a file is a list of changes to the real one, PACK_FILE in the
// environment, and GAME_FILE is the original.
#include "data/additions.h"

#include "data/game.h"
#include "tests/fuzz/input.h"

namespace beyond {

void fuzz_additions(Bytes file) {
    static const char* const game_file = getenv("GAME_FILE");
    static const char* const pack_file = getenv("PACK_FILE");
    must(game_file && pack_file, "GAME_FILE and PACK_FILE say where the original and the pack are");
    static const std::vector<uint8_t> original = read_file(game_file), pack = read_file(pack_file);
    must(!original.empty() && !pack.empty(), "both of them are there");
    Pieces in(file);
    std::vector<uint8_t> changed = pack;
    while (in.left() > 0) {
        const size_t at = in.number() % changed.size();
        changed[at] = in.byte();
    }
    Game game;
    std::string error;
    must(load_game(original, game, error), "the original can be read");
    const bool good = add_additions(view(changed), game, error);
    must(good == error.empty(), "there is a reason if a pack is wrong");
}

}  // namespace beyond
