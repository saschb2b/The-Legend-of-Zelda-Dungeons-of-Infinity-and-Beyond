// All pieces of what has broken in one room (shards.h): those on their way, and those that have come to rest. They lie there as long as nobody touches them. Feet push
// them aside, a blast throws them about again, and when there are too many of them the ones furthest away from whatever breaks now are gone, small ones first.
//
// Plain data in and out, so it can be tested by itself. Places are those of the engine's room.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/shard_faces.h"
#include "view/shards.h"

namespace beyond {

class KeptShards {
public:
    static constexpr int most_of(bool fine) { return fine ? 110 : 72; }  // The coarse pieces are fewer and larger.

    struct Lying {
        FlyingShard piece;
        std::vector<Corner> corners;          // what one sees of it,
        ShardShade shade;                     // and the soft dark below it
    };

    void add(Breakage broken, bool fine);     // Something breaks now.
    void keep_free(const std::vector<Vector>& places);  // Something to pick up lies there (Breakage::treasures), and what lies there already goes aside.
    void push(double x, double y, bool low);  // Somebody's feet are there,
    void blow(double x, double y, double much);  // or a blast, up to 1 strong.
    void step(const Breakage::Ground& ground);
    void look_again();                        // Another eye sees them from now on (add_lying).

    std::vector<Breakage>& flying() { return flying_; }
    const std::vector<Breakage>& flying() const { return flying_; }
    const Breakage& woken() const { return woken_; }  // what has lain there already
    const std::vector<Lying>& lying() const { return lying_; }
    bool is_busy() const { return !flying_.empty() || !woken_.pieces.empty(); }  // Otherwise no step costs anything.
    uint32_t version() const { return version_; }     // another one when something else lies there
    int count() const;

    // How hard something has met the floor in the last step, and its size in pixels: the one that one hears best. For BrokenThings::hear
    struct Landing {
        double hard = 0, large = 0, rings = 1;
    };
    const Landing& landing() const { return landing_; }
    // One of them has fallen into water in the last step: where it went through the surface, and its size in pixels.
    struct Sunk {
        Vector at;
        double weight = 0;
        bool is_low = false;
    };
    const std::vector<Sunk>& sunk() const { return sunk_; }

private:
    void wake(size_t number);
    void lie_down(FlyingShard& piece);
    bool leave_the_others(Breakage& broken) const;
    void make_place(const Vector& from, int most);

    std::vector<Breakage> flying_;
    Breakage woken_;
    std::vector<Lying> lying_;
    uint32_t version_ = 0;
    Landing landing_;
    std::vector<Sunk> sunk_;
};

}  // namespace beyond
