// The game file of the original: data/load.cpp and its neighbours. The real one is needed, GAME_FILE in the environment. It has 5 MB, so a file is
// not the game but a list of changes to it: a place and a number for each.
#include "data/game.h"

#include <algorithm>

#include "tests/fuzz/input.h"

namespace beyond {

namespace {

// Where the parts of the file begin, so that small numbers reach each of them.
std::vector<uint32_t> parts_of(Bytes all) {
    std::vector<uint32_t> parts;
    for (size_t at = 8; all.has(at, 8); at += 8 + size_t{all.u32(at + 4)}) parts.push_back(static_cast<uint32_t>(at));
    return parts;
}

}  // namespace

void fuzz_game(Bytes changes) {
    static const char* const game_file = getenv("GAME_FILE");
    must(game_file != nullptr, "GAME_FILE says where the original's game file is");
    static const std::vector<uint8_t> original = read_file(game_file);
    static const std::vector<uint32_t> parts = parts_of(view(original));
    must(!parts.empty(), "it is a game file");
    Pieces in(changes);
    std::vector<uint8_t> file = original;
    const uint8_t cut = in.byte();
    while (in.left() > 0) {
        const size_t part = in.byte() % parts.size(), at = size_t{parts[part]} + (in.number() & 0xFFFFFF);
        const uint8_t how = in.byte();
        if (!view(file).has(at, 4)) continue;
        uint32_t number = view(file).u32(at);
        if (how < 64) number = in.number();
        else if (how < 128) number += static_cast<uint32_t>(static_cast<int8_t>(in.byte()));
        else if (how < 192) number = ~uint32_t{0} >> (how % 32);
        else number = static_cast<uint32_t>(file.size()) - how % 16;
        memcpy(&file[at], &number, sizeof number);
    }
    if (cut > 200) file.resize(file.size() * (cut - size_t{200}) / 56);
    Game game;
    std::string error;
    const bool good = load_game(std::move(file), game, error);
    must(good == error.empty(), "there is a reason if a game file is wrong");
}

}  // namespace beyond
