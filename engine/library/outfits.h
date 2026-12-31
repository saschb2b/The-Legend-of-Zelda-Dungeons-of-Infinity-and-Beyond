// Device-local pictures for a visit. Neither the offer nor the wearers belong to a saved or shared game.
#pragma once

#include <array>
#include <unordered_map>

#include "net/packets.h"

namespace beyond {

class Drawing;
struct Engine;
struct Instance;

class Outfits {
public:
    void offer(Engine& engine, bool enabled, int sheet, int palette);
    void connect(Packets* packets);  // after a meeting has advanced, also when the previous visit has ended
    void prepare(Engine& engine, Packets* packets);  // before drawing, with a current graphics context
    void finish() { drawing_ = false; }
    void clear(Drawing& drawing);                  // keep the local offer for the next visit

    bool wearing(int who) const;
    int palette(int who) const;
    int pose(int who, int base) const;
    int actor(const Instance* instance, int who, int base) const;

private:
    struct Look {
        int sheet = -1;  // already installed, independent of online sharing
        Packets::Outfit picture;
        int palette = -1;
        std::unordered_map<int, int> poses;
    };
    bool make(Engine& engine, int who, Look& look);
    std::array<Look, 4> looks_;
    Packets::Block offer_;
    bool enabled_ = false, drawing_ = false;
    int stand_ = -1, hero_ = -1, death_ = -1;
};

}  // namespace beyond
