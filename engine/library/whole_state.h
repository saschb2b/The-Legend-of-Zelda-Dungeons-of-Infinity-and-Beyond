// The state between two steps. The guest already has this version of the game and its large data files.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace beyond {

struct Engine;
struct Packed;

struct WholeState {
    using Block = std::vector<uint8_t>;
    using Packs = std::vector<std::shared_ptr<const Packed>>;  // the large data of the guest's own game
    static Block pack(Engine& engine, std::string& error, Packs* keep = nullptr);
    static bool unpack(Engine& engine, const Block& packed, std::string& error, const Packs& kept = {});
    static uint32_t sum(Engine& engine, std::string* parts = nullptr);
    // Which of several things is hit first (world/bodies.h). It hangs on who has asked about whom, so it differs as soon as one device alone asks for something.
    // The sum sees that only when something goes another way because of it.
    static uint32_t order(Engine& engine);

private:
    struct Packing;
};

}  // namespace beyond
