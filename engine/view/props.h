// Scenery made of tiles: houses, trees, fences, furniture, stairs and grass, which rise from the floor. Which tiles these are is in
// sheet.h, and what whole pieces of furniture look like in pieces.h.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#if defined(__3DS__)
#include <memory>
#endif
#include <vector>

#include "draw/graphics.h"
#include "view/cells.h"
#include "view/kerb_boards.h"
#include "view/mealtime.h"
#include "view/plants.h"
#include "view/sheet.h"
#include "view/solids.h"
#include "view/thing_shapes.h"

namespace beyond {

struct Piece;

constexpr double kPropRise = kSolidRise;
constexpr double kRampartHigh = 32 * kPropRise;  // of the way on top of the castle's outer wall (rampart.h)
constexpr double kLogHigh = 3.4;    // the back of a log over the ropes of its bridge
constexpr double kBarsRise = 0.83;  // of bars in the same way as of a sprite, which is 1. As long as the floor behind them looks

// Where something stands that the flat picture shows somewhere.
struct Spot {
    double y = 0, z = 0;  // on the floor and above it
    double foot = 0;      // the row of the flat picture that touches it
    double order = 0;     // things further south are in front
    double aside = 0;     // from its place in the flat picture, on a wall beside the floor
    bool step = false;    // whether everything can stand there and not only what the game has put there
    bool wall = false;    // of a house, or the front of a counter
};

struct PropCell {
    Prop prop;
    uint8_t first = 0;   // the lowest tile layer that belongs to it. Those above it on this plane do too
    bool cover = false;  // the upper floor is here
    Matter::Kind matter = Matter::kStone;
    bool inside = false;  // of a wall or behind falling water, where nobody sees it
    uint8_t grows = 0;    // what grows here (growth.h)
    uint8_t layer = 0;    // the tile layer that shows something small here,
    uint16_t upon = 0;    // and that tile of the sheet, with kMirrored if the level has it turned. 0: none
    uint8_t hung = 0;     // the tile layer that shows something here that hangs on the wall (hangings.h), counted from 1. 0: none
    uint16_t tile = 0;     // the tile of the sheet that gives it its shape,
    uint16_t decor = 0;    // and the uppermost one that lies on that. 0: none
    uint8_t over = 0;      // the tile layer of that, counted from 1
    bool rampart = false;  // of the castle's outer wall
    bool whole = false;    // build_props says it: this is a part of a whole piece
    bool house = false;    // or of a house (houses.h)
    uint8_t taken = 0;     // the tile layer whose picture is left out, because a piece with a body stands before this. Counted from 1

    static constexpr uint16_t kMirrored = 0x8000;
    // Whether its picture lies with those of the floors below the player even if the tile is over the player.
    bool is_one_body() const { return whole || rampart; }
    // Whether this tile layer has a part of it here, or something small that stands on it.
    bool shows_prop(int map) const { return prop.shape != Prop::kFlat && map >= first; }
    bool shows_upon(int map) const { return upon && map == layer; }
    bool shows_hung(int map) const { return hung == map + 1 || taken == map + 1; }

    bool operator==(const PropCell& other) const {
        return prop == other.prop && first == other.first && cover == other.cover && matter == other.matter && inside == other.inside &&
               grows == other.grows && layer == other.layer && upon == other.upon && hung == other.hung && tile == other.tile && decor == other.decor &&
               over == other.over;
    }
};

struct Props {
    // The tiles of a room lie on three planes: on the lower floor, on the upper one and over the player.
    enum Plane { kLower, kUpper, kOver, kPlanes };
    // They are drawn in groups: on the lower floor, there too but with upper parts that reach in front of the upper floor, on the upper
    // floor, and on top of its walls. At last where all of them touch the two floors, what hangs on the walls of both, the trees that the title
    // only shows on its way into the game (grove.h), what is seen of the castle's wall where somebody has blown it open (rampart.h), and the trees
    // around the village (uplands.h).
    enum Group { kOnLower, kReachingUp, kOnUpper, kOnWalls, kFeetLower, kFeetUpper, kHungLower, kHungUpper, kNearTrees, kBreach, kBeyond, kGroups };
    // In each of them what grows has shaders of its own (plants.h). In every second row it comes first, and in the others last, so that half as many
    // pieces are enough. `y` is where the row begins. What trees stand on is apart from their leaves, because only the picture itself shows that:
    // shadows and water have a plainer one, which is among the leaves (WoodKind::kPlain).
    // For an eye that goes around the player what has no form of its own is apart from the bodies on which it lies (is_soft): it is drawn after all of them.
    enum Kind { kPlants, kBodies, kWood, kShades, kKinds };
    bool has_shades() const { return starts.size() > static_cast<size_t>(int{kShades} * kGroups * rows + 1); }
    static bool begins_with_bodies(double y) { return std::fmod(std::floor(y / kTile), 2) > 0; }

    int width = 0, height = 0;     // tiles
    double x = 0, y = 0;           // where they start in the room
    std::vector<PropCell> cells;   // the planes one after another
    std::vector<LavaPit> pits;     // in the lower floor
    bool adjoins[2] = {};          // On its left and on its right lies another room, which one sees from here,
    bool seen_beside = false;      // and not only on the way into it, because the window shows more than the game's picture.
    bool snows = false;            // snow lies on them (snow_caps.h),
    bool evening = false;          // and lanterns light them (lanterns.h)
    std::vector<Rectangle> signs;  // of the shops, on their roofs in the flat picture
    std::vector<KerbBoard> kerb_boards;  // along the walls around the village, for an eye that sees them from the side
    Season season;                 // or it is another time of the year there (season.h)
    bool pumpkins = false;         // Somebody has carved some (pumpkins.h).
    // Four for each quad, with the colours of solids.h. u and v are the place in the flat room, and `kOverhead` more in u says that the
    // picture lies with the tiles over the player. Those of feet run from -1 to 1. Their red is how dark they are, and their blue is 255
    // for something round.
    static constexpr float kOverhead = 65536;
    // So much more says that u and v are a place on the canvas with the flat pictures, whatever part of the room that shows.
    static constexpr float kOnCanvas = 131072;
    std::vector<Corner> corners;
#if defined(__3DS__)
    // Stores ordered prop corners in 96 KiB chunks (multiple of 4 so every quad is contiguous),
    // avoiding a ~2 MiB contiguous props.corners allocation on New 3DS.
    struct CornerChunks {
        static constexpr size_t kChunk = 4096;
        std::vector<std::unique_ptr<Corner[]>> chunks;
        size_t total = 0;

        size_t size() const { return total; }
        bool empty() const { return total == 0; }
        const Corner& operator[](size_t index) const { return chunks[index / kChunk][index % kChunk]; }
        void clear() {
            std::vector<std::unique_ptr<Corner[]>>().swap(chunks);
            total = 0;
        }
        void append(const Corner* src, size_t n) {
            size_t pos = 0;
            while (pos < n) {
                const size_t block = total / kChunk, off = total % kChunk;
                if (block == chunks.size()) chunks.push_back(std::make_unique<Corner[]>(kChunk));
                const size_t take = std::min(n - pos, kChunk - off);
                std::copy_n(src + pos, take, chunks[block].get() + off);
                total += take;
                pos += take;
            }
        }
    };
    bool chunked = false;
    CornerChunks corner_chunks;
    size_t corner_count() const { return chunked ? corner_chunks.size() : corners.size(); }
    const Corner* quad_at(size_t index) const { return chunked ? &corner_chunks[index] : &corners[index]; }
#endif
    // They are sorted by rows of pixels from north to south. What is made of tiles stands in every fourth one, and only what grows in all of them.
    static constexpr double kRow = 2;
    int rows = 0;
    std::vector<uint32_t> starts;  // the first quad of every row of one group after the other, bodies after plants, and at last the end
    PlantSet plants = kNoPlants;   // the pictures that it shows of those (plant_page.h). None where they have every leaf
    // So far north and south of its row lies what grows there, crowns and all, as long as no wind moves it.
    struct Spread {
        float north = 0, south = 0;
    };
    Spread spreads[kGroups];

    // The walls of a house, which are drawn with what stands at its back: someone in the doorway comes after them, but still under the
    // roof. This says where they really stand.
    struct Wall {
        int group = 0;
        double order = 0, foot = 0;     // both in the room
        uint32_t first = 0, count = 0;  // quads
    };
    std::vector<Wall> walls;

    // Trees, whose roots the meadow grows around.
    struct Trunk {
        double x = 0, y = 0, wide = 0;  // its middle on the ground, and half as wide as it is
        bool lower = false;
        int wood = 0;         // the variant of its roots, and whether that is turned around (wood_over)
        bool turned = false;
        bool of_forest = false;  // see forest_trees.h
    };
    std::vector<Trunk> trunks;
    // What lies on two posts over a way, a village's gate: its place on the ground, and how high its lower side is. Light gets below it.
    struct Beam {
        float left = 0, back = 0, right = 0, front = 0, low = 0;
        bool statue = false;  // A lamp shines past it as through bars, but window light has its whole outline.
    };
    std::vector<Beam> beams;
    // The bars of a cell and the beam on them, from wall to wall: whatever of a body there gets higher than `low`. A lamp shines through between them, and in the same way past a
    // statue that is slender from there on (slender_from).
    std::vector<Beam> bars;
    // The boards of a bridge: their place on its floor. They are bodies, but one walks on them, and shadows lie there as on a floor.
    struct Boards {
        Rectangle place;
        bool lower = false;
    };
    std::vector<Boards> boards;
    // The quads of every tree of the title's place, where many stand beside the picture (Grove::each_seen): its middle and the row of its foot.
    struct Grown {
        double x = 0, y = 0;
        uint32_t first = 0, count = 0;
        bool later = false;  // one of kNearTrees
    };
    std::vector<Grown> grown;
    // Those of what hangs on its walls and swings when something goes by (hung_things.h): the number says which of RoomModel::hangings it is.
    struct Hung {
        int number = 0;
        uint32_t first = 0, count = 0;
    };
    std::vector<Hung> hung;
    // What burns in a stove or on a candle, or is hot (RoomFire::Kind): the middle of its drawing, and the row of the piece that is drawn before it.
    struct Fire {
        double x = 0, y = 0, z = 0, order = 0;
        bool lower = false;
        uint8_t kind = 0;
        double sleeps = 0;
    };
    std::vector<Fire> fires;
    // Whose house it is: the floor, and the number of the room there. None is -1. They cook their own meals (meals.h),
    struct Home {
        int floor = 0, room = -1;
        Mealtime when;
    };
    Home home;
    // and what is still hot steams (steam.h): from where, how much, up to 1, and how high that rises.
    struct Hot {
        static constexpr double kHigh = 23;
        double x = 0, y = 0, z = 0, much = 0, high = kHigh;
        double order = 0;  // the row of the piece of furniture, which is drawn before it
        bool lower = false;
    };
    std::vector<Hot> hot;
    // The nest of the hen in the farmer's bed (hen.h): where she sits in it, and after which row she is drawn
    struct Nest {
        bool there = false;
        double x = 0, y = 0, z = 0, order = 0;
    } nest;
    // What rises over the castle's outer wall: its middle on the ground, half of its size, and how high its top lies.
    struct Raised {
        double x = 0, y = 0, wide = 0, deep = 0, high = 0;
        bool round = false;
    };
    std::vector<Raised> raised;
    Raised hull;  // around all of them
    // For an eye behind the player: on which tiles of the ground that wall stands, and where of it somebody may blow a way through it. Nothing: there is none.
    enum Walled : uint8_t { kNoWall, kWalled, kMayOpen };
    std::vector<uint8_t> walled;
    double wall_over(double at_x, double at_y, bool is_open) const;  // how high it stands there, with its merlons, and where none is, lower than any ground
    // The edge of that wall, as far as ivy may hang from it: from the west to the east, and where on the ground it is.
    struct Coping {
        double left = 0, right = 0, y = 0, z = 0;
    };
    std::vector<Coping> copings;
    // Where the pole of a weathercock stands on the lower floor (weathercock.h)
    struct Pole {
        double x = 0, y = 0;
        bool there = false;
    };
    Pole pole;

    // What lies on the walls of a house: where it is on the ground, and how high it rises there. All count from the edge inwards: where its slopes
    // begin behind the rim, and where they end at a field that is level. One of boards has a single slope, down to the front.
    struct Roof {
        // So far inside of its edges its slopes begin behind the rim, and end at the field on top of them. Those in the front are the longest. The field is arched.
        static constexpr double kFoot = 5.4, kAside = 15.2, kBack = 15.6, kFront = 18.6, kLow = 0.8, kHigh = 13.5, kBoardsHigh = 9;
        double left = 0, back = 0, right = 0, front = 0;
        bool boards = false;
        double slope_aside = kAside, slope_front = kFront;
        double rise(double at_x, double at_y) const;  // below 0 beside it
        // The place of a corner after a part of the way up the slopes, and how high they are there
        struct Place { double x, y, z; };
        Place corner(bool is_right, bool is_front, double part) const;
        static double rise_after(double part);
        double size() const;  // of its slopes: less than 1 on a small one
        double arch() const;  // so much higher than its edges is the middle of the field
        // The place on the ground below what the game's flat picture shows there.
        double find_row(double at_x, double drawn_y) const;
    };
    std::vector<Roof> roofs;
    std::vector<Rectangle> houses;  // the ground on which one stands

    const PropCell& cell(int plane, int column, int row) const;  // an empty one outside of the room

    // Nothing reaches further south of its row than the walls of the largest house.
    static constexpr double kDeepest = 148;

    // The quads of a group whose row lies north of `to` but not of `from`, both in the room.
    struct Range {
        uint32_t first = 0, count = 0;
    };

    // Whole things (wholes.h), only for an eye that goes around the player: the box of each and which of `quads` are its own.
    struct Quads {
        uint32_t first = 0, count = 0;
        Group group = kOnUpper;
        Kind kind = kBodies;
    };
    struct Whole {
        Rectangle place;
        float low = 0, high = 0;
        uint32_t first = 0, count = 0;
        int house = -1;   // which one of these it is
        float leaves = 0;  // how high over its foot those of a tree begin. Below them one sees past its trunk
        bool is_deck = false;  // One walks on it, so it is only in the way of somebody below it.
        bool stays = false;    // It is a wall. What cannot be seen of it is left out, but the eye keeps out of its way (EyeRooms::top_at).
        bool is_barrier = false;  // Low dungeon rail, parapet or village fence that stays visible in shoulder view.
    };
    std::vector<Whole> wholes;
    std::vector<Quads> quads;
    std::vector<Quads> soils;  // For the same eye: the damp ground around each trunk, which are the first quads of its wood
    std::vector<uint32_t> crystal_quads;  // sorted quad indices that carry Matter::kCrystal
    std::vector<uint32_t> globe_quads;    // sorted quad indices that carry a crystal globe (flags 128..191)
    std::vector<uint32_t> window_quads;   // sorted quad indices painted with of_window()
    std::vector<uint32_t> pool_quads;     // sorted quad indices with Matter::kWet and flags >= 128
    Range between(Group group, double from, double to, Kind kind = kBodies) const;
    // The same for all that grows there, piece by piece from north to south: the wood of a row comes before its leaves.
    template <typename Draw>
    void each_grown(Group group, double from, double to, Draw&& draw) const {
        const uint32_t *const wood = first_of(group, kWood), *const leaves = first_of(group, kPlants);
        const int first = row_of(from), last = std::max(row_of(to), first);
        const auto put = [&](const uint32_t* starts_of, int row, int end) {
            if (starts_of[end] > starts_of[row]) draw(Range{starts_of[row], starts_of[end] - starts_of[row]});
        };
        int begun = first;
        for (int row = first; row < last; row++) {
            if (wood[row] == wood[row + 1]) continue;
            put(leaves, begun, row);
            put(wood, row, row + 1);
            begun = row;
        }
        put(leaves, begun, last);
    }

    // Where something is that the game shows at a point, if scenery carries it. `lower` asks for the lower floor.
    bool find_spot(double at_x, double at_y, bool lower, Spot& spot) const;
    // The same for the roof of a house, which lies over everything that stands.
    bool find_roof(double at_x, double at_y, Spot& spot) const;

    // Whether the dark in the way into the hut (houses.h) covers this place, and whether the flat picture shows a roof there.
    bool is_dark(double at_x, double at_y) const;
    bool is_below_roof(double at_x, double at_y) const;

    // Whether a whole piece of this shape has its left end and its foot there.
    bool has_shape(ThingShape shape, double left, double foot, bool lower) const;

    // Whether scenery keeps the main light from a point so high over this floor.
    bool blocks(double at_x, double at_y, double high, bool lower) const;

    // --- For those who build them ------------------------------------------------------------------------------------
    struct Stretch {
        int first = 0, last = 0;
    };
    Stretch rows_of_top(int plane, int column, int row) const;  // the rows of a top in one column
    int foot_of(int plane, int column, int row) const;          // the row below everything that carries this tile
    bool is_on_lower(int plane, int column, int foot) const;    // whether what has its foot there stands on the lower floor
    double rise_of_roof(int column, int row) const;             // of the upper left corner of that tile, over the roof's edge
    void raise(const Raised& body);

private:
    int row_of(double at) const { return static_cast<int>(std::clamp(std::ceil((at - y) / kRow), 0.0, static_cast<double>(rows))); }
    const uint32_t* first_of(Group group, Kind kind) const { return starts.data() + (int{kind} * kGroups + group) * rows; }
    int tiles_to_edge(int column, int row, int across, int down) const;
    double height_of_top(const PropCell& cell, double at_x, double at_y) const;
    const Piece* piece_at(int plane, int column, int row, int& left, int& top, bool& mirrored) const;
};

// `cells` holds the three planes, width * height tiles each. `leaves` is for the PropBuilder.
Props build_props(std::vector<PropCell> cells, int width, int height, double x, double y, bool leaves = true);

}  // namespace beyond
