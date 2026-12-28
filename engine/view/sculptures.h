// Figures that are grown or carved: beasts, faces, statues. The scripts in engine/tools/models make them with Blender, and what comes out lies in
// game/models as files of our own format. Each stands in a room like the models of models.h: in the same materials, light and shadows. How open every
// place is to the light and how worn it is are part of the file, so nobody has to guess that here.
//
// A file (engine/tools/models/sculpture.py writes it) has the same figure for the better and for the lighter qualities. Its faces lie in the order in which
// one sees them from where the viewer is, once for the walls that one looks at and once for those at the sides. An eye that goes around it (all_around.h)
// gets all of them. A file that is damaged is none, and then the body that is built from shapes stands there.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "view/modeller.h"

namespace beyond {

// How a closed figure stands that was carved after a relief of its drawing. `foot`: how high its foot is, or below 0 for all others. `lean`: how much further out than in the drawing its front stands in the rows 0, 4, 8 and
// so on. Its script prints these numbers (Lean in engine/tools/models/skin.py).
struct Stance {
    double foot = -1;
    std::array<double, 9> lean{};
};

class Sculpture {
public:
    enum Name : uint8_t { kDemon, kTuskedMask, kTortoise, kGreyTortoise, kHornedMask, kBoar, kOwl, kWizard, kWatcher, kKnight, kIdol, kFairy, kNames };

    static std::string file_of(Name name);  // its place in the pack
    static bool set(Name name, Bytes file, std::string& error);
    // All of them, before the title, so that no room waits for them. `read` gives the file at such a place. One that is missing or damaged is left out, and the
    // log says so.
    static void load(const std::function<bool(const std::string& path, std::vector<uint8_t>& to)>& read);
    static bool has(Name name);
    // What one sees from the south, in the order in which it is drawn, or all its sides in no order: for its shadow, and for the picture in a wet floor.
    enum Sides : bool { kSeen, kAllSides };
    // Puts one of them where the drawing is, whose upper left corner is the beginning of that space. False if there is none. What shines is as bright as its
    // picture, wherever it stands: a statue before it shoots.
    static bool show(Name name, const Modeller& to, Sides sides = kSeen, bool shines = false);

    bool read(Bytes file, std::string& error);
    // Two pixels of the drawing. All colours between them are those of one material, from what is worn and in the light to what lies deep.
    // Or twice the same colour of the paint box.
    struct Tint {
        Modeller::Paint light, dark;
        bool level = false;  // A pedestal was level in the drawing too.
        bool calm = false;   // It is large and round: a small light on it (Surface::small) would end at the sides of its faces.
    };
    // It is symmetric to the column 0. `tints` has one for every number of a paint in the file; a number behind its end is the last.
    void add(const Modeller& to, const std::vector<Tint>& tints, Sides sides = kSeen, const Stance& stance = {}) const;
    bool is_empty() const { return grades_.empty(); }

private:
    struct Point {
        float x, y, z, right, down, out;  // its place in pixels, and the way it faces
        uint8_t open, tone;
    };
    struct Face {
        uint16_t corners[4];
        uint8_t paint;
    };
    struct Grade {
        std::vector<Point> points;
        std::vector<Face> faces;
        std::vector<std::vector<uint16_t>> orders;  // numbers of faces, those of the other half with the highest bit
    };
    std::vector<Vector> views_;  // for every order the way to the viewer
    std::vector<Grade> grades_;  // from the best
    bool has_halves_ = false;    // it has one of both, and the other one is the same as in a mirror
};

}  // namespace beyond
