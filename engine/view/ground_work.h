// What one walks on in a room, from its plan (ground.h) to the pictures that the graphics processor draws it with. That is most of the work for a
// room, so it is done in small portions, after its model is there: the painter (ground_painter.h) paints some rows, and the graphics processor
// gets them as soon as they are finished. A whole floor of ten million bytes would hold up a picture.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "core/png.h"
#include "draw/graphics.h"
#include "view/ground.h"
#include "view/ground_cast.h"
#include "view/ground_form.h"
#include "view/ground_painter.h"
#include "view/grit.h"

namespace beyond {

// One of the two floors of a room, as the graphics processor and the skins of walls want it.
struct GroundModel {
    // What is known at once:
    int tiles = 0;                  // a block with those tiles that show nothing else
    std::vector<uint8_t> is_whole;  // which these are,
    std::vector<uint8_t> is_mostly; // and all whose shine comes from the ground
    std::vector<uint8_t> hidden;    // those that nobody saw when it was read. They are empty (GroundPlan::hidden)
    GroundForm form;                // its broad heights
    float keeps = 0;                // how deep the prints of feet are there (GroundStyle::keeps)
    GroundStyle::Carries carries;   // and what it shows of what is above it
    std::vector<uint8_t> dust;      // how much of it lies on every tile, 255 for as much as there can be. Empty: there is none
    GroundStyle::Dust dusty;        // and what it is like
    // And what is painted:
    Pixels picture;                 // as ground_painter.h makes it. Empty for a room without any that is known, and as long as it is not done
#if defined(__3DS__)
    BandedPixels banded_picture;    // 32-row banded ground picture used by Miniature on New 3DS
#endif
    GroundSkin skin;
    int paint = 0, texture = 0;     // both of them. The alpha of the first is how much it covers. 0: nothing
    GroundPainter::Lines rows;      // that are there of the first: all, or for a while only what somebody sees (GroundWork::begin_with)
    uint64_t sum = 0;               // another one for another picture, 0 for none
    float shown = 0;                // how much of it is to be seen, from 0 to 1. One that comes late appears softly
    std::shared_ptr<const GroundCast> cast;  // what of it has a body for an eye close to the ground (ground_bodies.h). Often none

    bool has_skin() const { return tiles && texture && shown >= 0.5f; }  // whether that is to be seen
    void remove(Graphics& graphics) const;  // what the graphics processor has of it
    // Takes over what was painted for the same place before,
    void take(GroundModel& other);
    // but not where there is none now. That is good enough until all of it is painted anew.
    void leave_out(Graphics& graphics, const GroundPlan& plan);
};

class GroundWork {
public:
    // The grit has to stay. In the lighter qualities, which are not `full`, a floor has fewer texels and light of its own.
    GroundWork(Graphics& graphics, const Grit& grit, bool full) : graphics_(graphics), grit_(grit), full_(full) {}
    ~GroundWork();
    GroundWork(const GroundWork&) = delete;
    GroundWork& operator=(const GroundWork&) = delete;

    // How much work it is, in thousandths of a millisecond on a PC (spare_time.h)
    static float takes(int texels) { return static_cast<float>(texels) * kTexel; }
    static int texels_in(float time) { return static_cast<int>(time / kTexel); }

    void add(bool upper, GroundPlan plan);           // a floor that is to be painted
    void take(bool upper, GroundWork& other);        // or one that another has begun
    // The windows are found after the plan, and before anything is painted, and only then does whoever built a floor say what has happened to it.
    void let_in(bool upper, std::vector<GroundPlan::Drip> drips);
    void mark(bool upper, std::vector<GroundTrace> traces);
    const GroundPlan* plan(bool upper) const { return floors_[upper].painter ? &floors_[upper].painter->ground() : nullptr; }  // nullptr: nothing to do there
    bool shows_part(bool upper) const { return floors_[upper].is_shown; }  // whether the model of that floor has some rows of it already
    bool find_form(bool upper, GroundModel& model);  // goes on until its broad heights are known, and then gives them. False if nothing was left to do
    // Somebody sees these rows of pixels of both floors. They come first, and are shown as soon as they are done. The skin comes with the rest.
    void begin_with(int top, int bottom);
    // Goes on, for about so many texels: 0 for as many as fit into a picture (GroundPainter::step). A floor that is done goes to its model, which shows
    // it at once, unless that should happen `softly`. Gives how many that took, 0 if nothing was left to do.
    int step(GroundModel (&ground)[2], int texels = 0, bool softly = false);
    bool paints() const;  // whether the next step does. Before that it finds out what to paint, however many texels it may

private:
    static constexpr float kTexel = 0.1f;
    struct Floor {
        std::unique_ptr<GroundPainter> painter;
        int paint = 0, texture = 0;  // as in GroundModel
        GroundPainter::Lines seen;   // by somebody
        bool is_shown = false;       // the model has the first of them already
    };
    static constexpr int kNone = 2;
    int next() const;
    void send(Floor& floor);
    static void show(Floor& floor, GroundModel& model, bool softly);
    void finish(Floor& floor, GroundModel& model, bool softly);

    Graphics& graphics_;
    const Grit& grit_;
    const bool full_;
    Floor floors_[2];
};

}  // namespace beyond
