// The engine's side of game/engine.h: what this game's own C code can see and do.
#pragma once

#include <cstdint>
#include <vector>

#include "vm/Value.h"

namespace gm {
class Runner;
}
struct Call;

struct Engine {
    explicit Engine(gm::Runner& rt);
    ~Engine();

    // C functions that take the place of the game's scripts and events, by code entry.
    using Script = void (*)(Engine*, Call*);
    bool replaces(int32_t code) const {
        return static_cast<size_t>(code) < scripts.size() && scripts[static_cast<size_t>(code)];
    }
    gm::Value run(int32_t code, gm::Instance* self, gm::Instance* other, int argc, gm::Value* args);

    void save();
    void restore();
    void drawOn(int surface);
    void drawOn(int surface, int left, int top, int width, int height, double x, double y);
    void drawTiles(int layer, uint32_t (*pick)(Engine*, void*, int, int, uint32_t), void* context);

    gm::Runner& rt;
    std::vector<Script> scripts;

private:
    struct Saved;
    std::vector<Saved> saved_;
};
