// How clean the form of a body is (docs/BODIES.md): what of it nobody ever sees, what runs through something else or lies on it, what is smaller than a
// pixel, what hangs in the air, and what is only seen because it is drawn later than what is before it. The small tests ask it of all bodies
// (tests/catalogue_meshes.cpp), and the page shows it.
//
// Plain data in and out. It needs neither a window nor the game.
#pragma once

#include <cstdint>
#include <vector>

#include "catalogue/bodies.h"

namespace beyond {

// The two forms of a body: for High, Best and an eye behind the player, and for Low and Medium
enum class Level : uint8_t { kNear, kFar };
constexpr int kLevels = 2;

struct Mesh {
    enum Number {
        kHidden,    // triangles that are never seen,
        kThrough,   // faces that run through others,
        kTwice,     // and that lie on others.
        kSpare,     // Triangles that could go, because the faces beside them go on in the same plane,
        kEmpty,     // and that have no area.
        kSmall,     // Of the triangles that the camera of the game sees those that are too small,
        kThin,      // those that are thinner than a pixel,
        kDense,     // and all of them
        kFans,      // Corners in which more than ten faces meet
        kFloating,  // Parts that nothing holds
        kLater,     // Of a thousand parts of what the camera of the game sees so many lie behind something nearer, and are only there because they come later
        kLeans,     // Degrees that it leans back or forward (lean.h)
        kNumbers,
    };
    int numbers[kNumbers] = {};
    int triangles = 0, faces = 0, parts = 0;  // Parts have no corner in common.
    double covered = 0;                       // square pixels of the game that it covers for that camera
    double hanging = 0;                       // and those of its undersides that have nothing close below them
    int leans[2] = {};                        // as an eye sees it that goes around it, and as the game draws it

    // What is wrong with a face, for a picture
    enum Mark : uint16_t { kIsHidden = 1, kIsThrough = 2, kIsTwice = 4, kIsSpare = 8, kIsSmall = 16, kHangs = 32, kIsFloating = 64 };
    std::vector<uint16_t> marks;  // of each face, in the order of Built::seen and Built::behind
};
// `drawn` is what the game itself draws of it, in its order, and all numbers for the camera of the game are of that. Without it nobody can tell what comes later,
// or whether it leans only there.
Mesh measure(const Body& body, const Built& whole, const Built* drawn, Level level);

struct MeshLimit {
    const char* name;       // in lists,
    const char* wrong;      // and in words
    double most[kLevels];   // More of it is too much: of a hundred, for each pixel, or in all.
    double small[kLevels];  // The same for a small thing: its form needs more on fewer pixels.
    bool is_plain;          // it needs no judgement, so nothing new may have it
};
extern const MeshLimit kMeshLimits[Mesh::kNumbers];
// A number as its limit has it, that limit for this mesh, and how many that are
double share_of(const Mesh& mesh, int number);
double most_of(const Mesh& mesh, Level level, int number);
double enough_of(const Mesh& mesh, Level level, int number);

}  // namespace beyond
