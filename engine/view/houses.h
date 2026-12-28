// The houses of the village. The game's tiles say where one stands, what its roof is covered with, and where its front has a door and
// windows. The rest is built here after its drawings: a thick rim of wood around calm slopes and a raised field, and below it a low light front
// (house_roofs.cpp, house_fronts.cpp). The design is the game's, the making is ours.
//
// Nothing stands where the game lets somebody walk, and what reaches out from a wall lies over the line of its foot by a few pixels only.
#pragma once

#include <cstdint>
#include <vector>

#include "view/cells.h"
#include "view/modeller.h"
#include "view/prop_builder.h"
#include "view/props.h"
#include "view/vector.h"

namespace beyond {

struct House {
    enum class Cover : uint8_t { kBlue, kRed, kGreen, kGolden, kPlanks, kLeaves };
    enum class Front : uint8_t { kPlaster, kRubble, kBlocks, kGolden };
    static constexpr int kFrontRows = 2;
    static constexpr double kWall = kFrontRows * kTile * kPropRise;  // how high its eaves are

    int left = 0, top = 0, columns = 0, rows = 0;  // of the roof in the game's picture, in tiles. The front lies below it
    Cover cover = Cover::kBlue;
    Front front = Front::kPlaster;
    bool lower = true;                             // it stands on the lower floor
    int door = -1;                                 // where the opening of its door begins, in pixels from its left end. Below 0: there is none
    // On its roof, counted from the same corner: a leaf, a petal that is pink, red, golden or white, or a leaf in autumn, golden, orange, red or like copper
    enum FallenKind : uint8_t { kLeaf, kPinkPetal, kRedPetal, kGoldenPetal, kWhitePetal, kGoldenLeaf, kOrangeLeaf, kRedLeaf, kCopperLeaf, kFallenKinds };
    struct Fallen { double x, y; FallenKind kind; };
    std::vector<Fallen> fallen;
    std::vector<int> windows, jars;                // the middle of each window and of each bottle on its wall, in the same way
    int seed = 0;                                  // makes one differ from the next
    enum Glow : uint8_t { kFaint, kGolden, kBright };
    bool open = false;                             // it is a shop, and no shop here ever closes
    bool snows = false;                           // also when the evening light has come on
    Glow glow = kFaint;                            // of the lamps in it, as one sees it from outside: more in winter, and most of it in the evening
    double x = 0, y = 0, z = 0;                    // in the room: its upper left corner on the ground that it stands on

    double wide() const { return columns * kTile; }
    double deep() const { return rows * kTile; }
    // The game draws them low, so that one sees over them. An eye behind the player (AllAround) sees them so many times as high: he has to fit through their
    // doors.
    static double tall();
    bool overgrown() const { return cover == Cover::kLeaves; }
    bool grows_herbs() const { return front == Front::kPlaster && cover == Cover::kBlue && !open; }  // Doris, beside the falls
    // Of all who live behind windows somebody at 0 is awake the whole night, and at 1 goes to bed first. Nobody lights a lamp behind black glass.
    static constexpr double kNobody = 2;
    double sleeps(size_t window) const;
    // The same for the lanterns beside its door. They burn the whole night, and none of them has the flame of a window or of the other one (Burning::home_of).
    double lantern(int which) const;
};

// All whose tiles are known. What has other ones stays as they are.
std::vector<House> find_houses(const Props& props);
// Where its roof is, counted from its upper left corner on the ground.
std::vector<Props::Roof> roofs_of(const House& house);

// Whoever builds one: its upper left corner on the ground is at 0, and the foot of its front at house.deep(). `shades` gets the shade below its
// eaves, which goes to the same place as what is built. The first of them also builds its other three sides if somebody can see them (AllAround).
void add_front(const ModelSpace& ground, const House& house, bool fine, std::vector<Corner>& wall);
void add_roof(Modeller& to, const House& house, std::vector<Corner>& shades);
void add_ground(Modeller& to, const House& house);

// Like a hedge, the herbs on the sill are drawn leaf by leaf, apart from the wall.
std::vector<Corner> herbs_on_sill(const ModelSpace& space, const House& house, bool fine);

// And what lies and hangs there in winter (house_snow.cpp). Its corners are where they are in the room already.
void lay_snow_on(const House& house, bool fine, std::vector<Corner>& roof);

// What the house of the jeweller has on its roof, its front, and the leaf of its door, which stands upright (golden_shop.cpp)
void add_stage(Modeller& to, const House& house, const Props::Roof& roof);
void add_golden_front(Modeller& to, const House& house);
void add_golden_leaf(Modeller& leaf, const Modeller::Paint& heart);

// Builds one of them, counted from 0, and says in `props` which tiles are its own and where its roof is. False if there are not so many.
bool build_house(PropBuilder& builder, Props& props, int number, bool fine);

// The hut in the south: a mat of reed on four pillars (reed_hut.cpp). The part in its middle reaches further to the front, on two pillars of its own.
struct Hut {
    static constexpr int kPillarRows = 3;
    static constexpr double kHigh = kPillarRows * kTile * kPropRise;

    int left = 0, top = 0, columns = 0, rows = 0;  // of the mat behind that in the game's picture, in tiles
    int in = 0, out = 0;                           // the part in the middle begins so many tiles further in, and is so long
    bool lower = true;
    int seed = 0;
    double x = 0, y = 0, z = 0;                    // in the room, like that of a house
};
std::vector<Hut> find_huts(const Props& props);
void add_hut(Modeller& to, const Hut& hut, bool front);  // one of its two parts: the hero can stand between their pillars
void add_inside(Modeller& to, const Hut& hut);           // the dark below both, into which he goes between those in the front
void build_huts(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
