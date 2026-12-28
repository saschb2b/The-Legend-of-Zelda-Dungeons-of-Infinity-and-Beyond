// Draws the pieces of what has broken (broken_things.h). There is no depth in a picture, so everything has its turn from the back to the front: what lies on a
// floor comes before all that stands there, as much of it with one call as is blurred alike, and what lies on a plate right after that. What is on its way
// comes between the things, and as long as the pieces of a pot hold together they follow each other as the faces of that would. The picture of an eye that goes
// around the player has depths, so there all of them come at once.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "draw/graphics.h"
#include "view/bone_picture.h"
#include "view/broken_things.h"
#include "view/look.h"
#include "view/rooms.h"

namespace beyond {

class BrokenDrawing {
public:
    BrokenDrawing(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms), bone_(graphics) {}
    void close();

    // Before a picture, `early` steps before the last one
    void begin(const Frame& frame, float early);
    // Then those of a level, a part at a time: `next` is the row of the next one, or infinity.
    void start(int level, RoomModels::Which which);
    void start() { at_ = 0, end_ = runs_.size(); }  // or all of them
    double next() const;
    bool has_glass() const { return std::any_of(runs_.begin(), runs_.end(), [](const Run& run) { return run.has_glass; }); }

    struct Run {
        int part = 0;                    // of the picture, see part_of
        double row = 0;                  // where its turn is
        const RoomModel* room = nullptr;
        bool is_low = false, lies = false;
        bool has_glass = false;          // An eye behind him sees that after all that is solid.
        FlyingShard::Shows shows = FlyingShard::kClay;
        double x = 0, y = 0;             // where it is, more or less,
        double from = 0;                 // and the y of its first piece
        int mesh = 0;
        uint32_t first = 0, count = 0;   // quads
    };
    const Run* take(double until);       // The next one whose row is not further south. nullptr: there is none
    // With the picture that its pieces show. Then the present shader has to be told of the game's pictures again (PotPictures::put).
    // `paints` is the picture of all things that are painted, and the shader knows that one already.
    void draw(const Run& run, const PotPictures& pots, int paints, bool full, const Density& density) {
        const int picture = run.shows == FlyingShard::kPaints ? paints : run.shows == FlyingShard::kBone ? bone_.put(full, density) : pots.put(density);
        graphics_.draw_mesh(run.mesh, run.first, run.count, picture);
    }

private:
    enum Part { kLower, kLowerTall, kUpper, kParts };
    static int part_of(bool is_low, bool is_tall) { return !is_low ? kUpper : is_tall ? kLowerTall : kLower; }
    struct Flying {
        const FlyingShard* piece = nullptr;
        const RoomModel* room = nullptr;
        FlyingShard::Place place;
        int part = 0;
        double row = 0, far = 0;         // its turn, and how far it is from the eye
    };
    struct Lies {
        const KeptShards::Lying* one = nullptr;
        const RoomModel* room = nullptr;
        int part = 0;
        double row = 0;
    };
    struct Known {                       // what the mesh of those that lie there was made from
        int room = -1, serial = 0;
        uint32_t version = 0;
        bool operator==(const Known& other) const { return room == other.room && serial == other.serial && version == other.version; }
    };
    void find_scenery();
    void find_things(const Frame& frame);
    double turn_of(int part, double row) const;
    bool has_scenery(int part, double from, double to) const;
    void lay(const BrokenThings& things);
    void let_fly(const Frame& frame, const BrokenThings& things, float early);
    static void add_to(std::vector<Run>& runs, const Run& next);

    Graphics& graphics_;
    const RoomModels& rooms_;
    std::vector<std::pair<int, int>> scenes_;  // the rooms in the picture: RoomModel::serial, and the mesh of their meadow
    std::vector<double> scenery_[kParts], things_[kParts];  // the rows after which some of their scenery has been drawn, or somebody who stands there
    std::vector<Known> known_;
    std::vector<Run> lying_, runs_;      // all in the mesh of what lies there, piece by piece, and those of this picture in order
    std::vector<Flying> flying_;
    std::vector<Corner> corners_;
    int lying_mesh_ = 0, flying_mesh_ = 0;  // in Graphics, and nothing before something breaks
    bool around_ = false;                // the eye of this picture goes around the player
    BonePicture bone_;
    size_t at_ = 0, end_ = 0;            // the present part in runs_
};

}  // namespace beyond
