// What the ground of every area is like: how its stones lie and how they are cut, how they are worn, what has come between them and what
// grows there. Everything else about the ground reads this table (ground_slabs.h, ground_looks.h).
//
// The design is the game's: size, pattern and hue of the stones are those of its drawing, weathered (Tint::full). What is ours is their body.
// To give an area another ground, change its lines in ground_styles.cpp. Which tiles show it says ground_reader.cpp.
#pragma once

#include <cstdint>

#include "view/ground_paint.h"

namespace beyond {

struct GroundStyle {
    static constexpr int kAreas = 12;  // kinds of dungeons on the game's sheet
    enum Kind : uint8_t {
        kNothing,                      // no ground, or none that this knows
        // Of stone, area by area
        kCastle, kRose, kCellar, kPrison, kDungeon, kWoven, kSewers, kDrains, kTiles, kRuins, kGreyRuins, kChevrons, kShells, kRock, kBasalt, kVeined, kMarble, kInlaid, kScales,
        // Of stone, in several of them
        kPlates, kPavement, kCobbled, kSteps, kDoorstep, kSunken, kPotPlate, kButton,
        kBoards, kDunes, kGarden, kTrodden, kClay, kGravel, kSpikes, kRug, kRugHem,
        kArcade, kArcadeHem, kWaxed,   // the carpet in the hall of the arcade, and the stones around its stage
        // What the game lays there as a thing (ground_pieces.h)
        kPieces, kUpward = kPieces, kDownward, kLeftward, kRightward, kSwitch, kSwitchDown, kSunk, kWarp,
        kCloths,                       // carpets, one kind for each area, and so on
        kHems = kCloths + kAreas, kKerbs = kHems + kAreas, kKinds = kKerbs + kAreas,
        kWoodenKerb = kKerbs + 5,      // the one of houses, which also runs around the village
    };
    // Whether somebody has laid such a stone on top of whatever is there.
    static constexpr bool is_laid(uint8_t kind) { return kind == kSteps || kind == kDoorstep; }
    enum Sort : uint8_t { kNone, kStones, kWood, kSand, kSoil, kPath, kCloth, kHem, kKerb, kTeeth, kPiece };
    Sort sort = kNone;
    uint8_t moves = 0;                 // 1 to 4 for a floor that does, in the order of the kinds from kPieces on

    // How stones and boards lie, in pixels.
    enum Way : uint8_t {
        kShared,                       // close together: the edge of each runs halfway to its neighbours
        kDrawn,                        // each with the outline of its drawing
        kCourses,                      // in rows of their own
        kScaly,                        // like the scales of a fish, with a small one between them
    };
    struct Laying {
        Way way = kShared;
        float gap = 0.27f;             // half of a joint. Below 0 a stone is larger than its drawing
        float uneven = 0.5f;           // how much that differs from stone to stone
        float far = 14;                // the furthest that a side lies from the middle
        float aside = 0;               // so far a stone may lie beside its place,
        float sizes = 0;               // so much larger or smaller it may be than its drawing,
        float fewer = 0;               // and so many are missing, whose neighbours are larger,
        float patchy = 0;              // in some places so many more or less of them
        float round = 0.9f;            // the radius of its corners,
        float broken = 1;              // how much of its sharp ones has broken off,
        float chipped = 0;             // and how many of the others have
        float lift = 0.1f, tilt = 0.012f;  // how much higher or lower it may lie, and how much it may lean on each pixel
        float sunk = 0;                // How many have sunk by half a pixel to one since,
        float astray = 0;              // how many of the others stand higher than their neighbours, lie lower or lean by themselves,
        float waves = 0;               // and how high the long waves of the earth are on which all of them lie
        float slant = 0;               // so much all of them lean to the north, where each lies under the next one,
        float loose = 0;               // and so loose are those beside nothing
        float inlaid = 0;              // so much smaller are those that are drawn light, and the dark ones around them larger
        bool whole = false;            // no neighbour lies over what the drawing has of them, nor they over a neighbour
        bool traced = false;           // where the drawing is dark there is no stone, so its outline may go inwards
        bool seamless = false;         // all of them are one piece without a joint, over which the drawing runs on
        float high = 8, least = 14, most = 18;  // of kCourses: a row, and how long its stones are
    } laying;

    // How a stone is cut and worn.
    struct Shape {
        float bevel = 0.9f, deep = 0.32f;  // so wide is its worn edge, and so deep it goes down
        float dome = 0.03f;            // how much higher the middle is
        float rough = 0.05f;           // how uneven the top is,
        float wobble = 0.10f;          // and its outline
        float fold = 0;                // how much both of its halves fall off from a line through it
        float faces = 0;               // how steeply those three fall off into which it has broken,
        float cleft = 0;               // and how much darker it is right above the next ones, in the lower right
        float carved = 0;              // how high the lines of the drawing stand on it
        float frame = 0;               // so wide is the frame around it,
        bool notched = false;          // which has a small square in each corner and in the middle of each side,
        bool cornered = false;         // and lines that cut off its corners
        float ring = 0;                // so far from the edge a strip of the lighter ones is let into those that are drawn dark. It lies flush
        float thin = 0;                // so wide to both sides is the line that is cut in along the frame, in place of a frame that stands out
        float cracked = 0;             // how many have a hairline that runs in from their edge,
        float halved = 0;              // and how many it has broken in two, whose halves lean to each other
        float disc = 0;                // so large is a round part in its middle, which stands out a little
        float rubbed = 0;              // so wide is the edge that feet and years have rubbed pale, on all sides alike
        float silt = 0;                // so high stands what water has laid there (ground_silt.h),
        float swells = 0;              // on long soft waves that are so high
        float ribs = 0;                // so high the ribs that are drawn stand over the fields between them (ground_carving.h). Both are flat,
        float lean = 0;                // and each plate of them leans that much, in pixels for each of its own, at most
        float ridges = 0;              // so high is the grain of its rock: fine ridges, all of them one way (Grit::kGrain). Where one walks they are worn
    } shape;

    struct Tint {
        Paint colour = 0x6b7277;       // of stones that have no drawing. For the others it says how bright they are,
        float own = 0.5f;              // and the drawing has so much to say about that,
        float full = 0.80f;            // but its hue is theirs, and so full. 0: all of it is this colour
        float tones = 0.05f, hues = 0; // how different stones are
        float rim = 0.05f;             // how much lighter an edge is worn,
        float shade = 0.12f;           // and how much darker it is where two meet
        float band = 0;                // how much lighter its frame and its lines are,
        float line = 0;                // and where the lines of its drawing are
        float clouds = 0;              // of marble
        float grain = 1;               // how lively one stone is by itself,
        float trodden = 0.13f;         // how much lighter where one walks,
        float edges = 0.10f, reach = 20;  // and how much darker along walls and in corners, over so many pixels
        float fields = 0, field = 56;  // how much the stones of one delivery differ from those of the next one, and how many pixels wide it lies
        float swapped = 0;             // how many single ones have been replaced since
        float lit = 0;                 // how much lighter its upper left side is by itself, and darker the lower right one, as on a dome in the drawing
        Paint line_of_light;           // and along the edge there
        Paint hollow, line_of_shade;   // what lies between ribs, and in the furrows that are drawn darkest
        float pale = 0;                // how much lighter a rubbed edge is. The smallest stones are all edge
        float sorts = 0;               // how much the skin of one stone differs from that of another: smooth ones, and others full of pits
        // Two other colours of its rock, as so many times its own red, green and blue (kin_of): the hue stays that of the drawing, and nothing gets lighter or darker.
        Paint kin[2];
        float apart = 0;               // so much of one of them a single stone may have,
        float stained = 0;             // and so much all of the floor in soft patches that do not care about joints,
        bool veined = false;           // or in veins
        // What comes from everywhere comes from the upper left a little more. The lighter qualities show with that how high something is. In the full one lamps do it, so
        // far from one a floor would look flat: 1 gives it as much as those have.
        float above = 0;
    } tint;
    float gloss = 0.5f, polish = 0.3f; // how much it shines, and how much more where one walks,
    float crests = 0;                  // and how much the crests of its ridges do, but only here and there
    float glints = 0;                  // how much a chipped edge does, on a few of its stones,
    float open = 0;                    // and so much of that anywhere in the open middle of a room, away from its walls
    // What a floor that is smooth shows of what is above it (polish_shaders.h). 1 is all of it, as a mirror does
    struct Carries {
        float things = 0;              // who and what stands on it, upside down,
        float flames = 0;              // torches, as streaks towards the eye,
        float panes = 0;               // windows, as pale fields,
        float rain = 0;                // and how much of a film has come in below those
    } carries;

    // What is between stones.
    struct Joint {
        Paint dark = 0x43464a, light = 0x6b6a66;
        float high = -0.5f;
        float rough = 0.10f;
        float gap = 0.26f;             // half of it, where two stones would touch
        bool full = true;              // of dust where one walks
        float metal = 0;
        float gloss = 0.05f;           // of one that is full and no metal
        float crumbs = 0;              // how many bits of stone lie in it where nobody walks,
        float fills = 0.55f;           // so much of its depth where one walks. Between low domes hardly any: dust that lies higher than their edges is a bright wire beside each
    } joint;

    // What creeps out of joints over the stones, in patches: moss, slime, dust.
    struct Cover {
        Paint dark, light;
        float often = -9;              // 0: in half of all places, less far below it
        float patchy = 0;              // how much that changes from place to place,
        float edges = 0;               // and how much more there is where nobody walks
        float high = 0.2f, gloss = 0;
        float creep = 0.55f;           // how much less there is for each pixel from a joint,
        float soft = 0.35f;            // and how thin it runs out
    } cover;

    // What lies about where nobody walks (ground_litter.h).
    enum What : uint8_t { kBare, kStraw, kLeaf, kChip, kBone, kShell, kTwig, kRoot };
    struct Litter {
        What what = kBare;
        float often = 0;               // how surely some of it lies at a place in a corner,
        int many = 1;                  // and how many pieces lie together there, at most
    } litter[2];
    float roots = 0;                   // how often one comes out of the foot of a wall
    float rubble = 0;                  // and a chip of the same stone lies by itself where nobody walks
    float crumbs = 0;                  // how much of what a wall has lost lies at its foot, on a border too,
    Paint crumb;                       // and what colour that has
    float sooty = 0;                   // how black it is below a torch on the wall
    // What has gathered on all of it since nobody sweeps. How much lies at a place says one function, which also knows how much a foot takes away there
    // (RoomModels::dust_at).
    struct Dust {
        float edge = 0, open = 0;      // from 0 to 1: how much there is right at the foot of a wall, and where none is near,
        float fades = 1 / 26.0f;       // how much less for each pixel in between,
        float patchy = 0;              // and how much that differs from place to place
        Paint colour = 0x968f83;       // pale and dry, whatever it lies on
        float dry = 0;                 // how much of it lies only on what stands out, because it is damp in the hollows. There a film of it has softened what is carved
        float swept = 0.75f;           // how much of it feet have taken away where one walks from door to door,
        float veil = 0;                // and how much lighter that film makes the hollows
        bool any() const { return edge > 0 || open > 0; }
        float at(float nearby, float blotch, float walked) const {
            return unit((open + (edge - open) * square(unit(1 - nearby * fades))) * (1 + patchy * blotch)) * (1 - swept * walked);
        }
    } dust;

    // Ground without any stones.
    struct Earth {
        Paint dark, light;
        float pebbles = 0, tracks = 0, rough = 1;
        float gravel = 0;              // how much of it lies there
    } earth;

    // Of a carpet: cloth, hem and cords
    struct Weave {
        Paint cloth, hem, thread, cord;
        float metal = 0;
        bool fringe = false;           // its threads end loose in the north and in the south
        bool shines = false;           // threads and beads that shine are sewn onto it (arcade_carpet.h)
        float woven = 0;               // how much one sees of its threads, each over one and under the next. At 0 it has a pile
    } weave;

    float damp = 0;                    // how much water comes through the floor,
    float pools = 0;                   // how much of it stands in hollows,
    float trickle = 0;                 // and how much runs along the walls
    float verge = 0;                   // so wide is a row of light stones where the floor ends over nothing
    float track = 0;                   // how smooth the raised sides of stones are where something large has crawled for years, and how full of powder the joints (ground_track.h)
    bool outdoors = false;             // the stones lie in earth
    bool sandy = false;                // sand has been blown over it
    // For an eye close to the ground it gets a body (ground_bodies.h). In pixels:
    struct Near {
        float high = 0;                // how high its stones stand out of the earth,
        float varies = 0;              // how differently, as a part of that,
        float leans = 1;               // how many times as much they lean there,
        float heaps = 0;               // and how high the earth lies between them
        bool outdoors = false;         // Only there. Indoors it is still a painted floor.
    } near;
    bool has_body() const { return near.high > 0 || near.heaps > 0; }
    float keeps = 0;                   // how deep a foot sinks into what lies on it, from 0 to 1. Its print stays there
};
const GroundStyle& style_of(int kind);

}  // namespace beyond
