// The common part of reading a game file. Only for the files of this folder, everybody else calls load_game.
//
// tools/gamefile.py describes the file. In short: it is a row of chunks, each with a name of four letters and a size. Most
// chunks are a list of pointers to their entries. Pointers count from the beginning of the file.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/bytes.h"
#include "data/game.h"

namespace beyond {

// Reads numbers of four bytes one after the other. Those past the end of `in` are 0.
struct Cursor {
    Bytes in;
    size_t at = 0;

    size_t next(size_t size) {
        at += size;
        return at - size;
    }
    int whole() { return in.i32(next(4)); }
    uint32_t bits() { return in.u32(next(4)); }
    float real() { return in.f32(next(4)); }
    bool yes() { return bits() != 0; }
    void skip(size_t size) { at += size; }
};

// Nothing in here can touch memory outside of the file, whatever the file says: Bytes guards every number, and `list` and
// `count` guard every loop. So the code just reads on when something is wrong. `wrong` keeps the first problem, and run()
// looks for it at the end.
class Loader {
public:
    explicit Loader(Game& game) : game_(game), file_(game.bytes()) {}

    // False if the file cannot be used, with the reason in `error`.
    bool run(std::string& error);
    bool validate(std::string& error) {
        check_references();
        error = problem_;
        return good();
    }

private:
    struct Chunk {
        std::string_view name;
        size_t begin = 0, end = 0;  // of its contents
    };

    // load.cpp
    void find_chunks();
    // Goes to a chunk. The functions below then only read there.
    Cursor enter(std::string_view name);
    // Notes that something at an address of the file is not as it should be.
    void wrong(const char* what, size_t at);
    bool good() const { return problem_.empty(); }
    Cursor cursor(size_t at) const { return {file_.part(0, chunk_.end), at}; }

    // The entries of a pointer list, each at least `size` bytes long. They stand in the chunk in this order.
    std::vector<uint32_t> list(size_t at, size_t size);
    // Pointers to anywhere.
    std::vector<uint32_t> pointers(size_t at);
    // A list of plain numbers.
    std::vector<int32_t> numbers(size_t at);
    // How many entries of `size` bytes follow. 0 if they do not all lie in the chunk.
    size_t count(Cursor& in, size_t size);
    // The text that a pointer at the cursor leads to.
    std::string_view text(Cursor& in);

    void general();
    void sounds();
    void objects();
    void paths();

    // load_pictures.cpp
    void texture_items();
    int texture_item(uint32_t address) const;  // number of the entry at this address, or -1
    void textures();
    void sprites();
    void tilesets();
    void fonts();
    void shaders();
    void filters();

    // load_rooms.cpp
    void rooms();
    Game::Layer layer(size_t at);
    std::vector<uint32_t> tiles(Cursor& in, size_t wanted);
    void sequences();
    Game::Track track(Cursor& in, int depth);

    // load_scripts.cpp
    void strings();
    void codes();
    void variables();
    void functions();
    void scripts();
    void refer(size_t first, uint32_t uses, int32_t reference);

    // check.cpp
    void check_references();

    Game& game_;
    Bytes file_;
    std::vector<Chunk> chunks_;
    Chunk chunk_;                           // the one that is being read
    std::vector<uint32_t> item_addresses_;  // of texture_items, rising
    size_t tiles_ = 0;                      // of all rooms so far
    std::string problem_;
};

}  // namespace beyond
