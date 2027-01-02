// Builds the scenery of a room (props.h). The shapes that are made of single tiles are in prop_shapes.cpp, and stairs in stairs.cpp.
#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "view/hedges.h"
#include "view/meadow.h"
#include "view/modeller.h"
#include "view/neighbours.h"
#include "view/plants.h"
#include "view/props.h"
#include "view/snow_caps.h"

namespace beyond {

struct VillageBody;
class WallNiches;

// How much there is to draw of what stands in a room. Plants have every leaf, or they are nets that show pictures of them from the south (plants.h), and shapes have
// all of their faces or fewer.
struct Fineness {
    bool leaves, shapes;
    bool coarse = false;  // fewer faces under the temple floor in Low
    constexpr Fineness(bool all = true) : leaves(all), shapes(all) {}
    constexpr Fineness(bool every_leaf, bool every_face, bool trim = false) : leaves(every_leaf), shapes(every_face), coarse(trim) {}
    constexpr bool operator!=(const Fineness& other) const { return leaves != other.leaves || shapes != other.shapes || coarse != other.coarse; }
};

class PropBuilder {
public:
    // Faces of one row are drawn in this order.
    enum Turn { kSideTurn, kFrontTurn, kTopTurn, kBodyTurn, kOverheadTurn, kRoofTurn };
    // Where a face comes in the order of drawing: in a row of the group, and there by the turn and then by y and x.
    struct Order {
        int group = 0, row = 0;
        Turn turn = kBodyTurn;
        double y = 0, x = 0;
        int foot = -1;  // the row where it really stands, if that is another one
        Props::Kind kind = Props::kBodies;
        int before = 0;    // Among those of a row and a turn it comes so many places earlier (neighbours.h).
        double trunk = 0;  // the middle of a tree, for Props::grown
        int hung = -1;     // and the number of what hangs on a wall and may swing, for Props::hung
        bool stays = false;  // a low fixture in use right at his feet
        bool is_part = false;  // of a body that is built of several ones (wholes.h), however few faces it has
        bool hangs = false;    // on the wall of a house, where furniture may touch it. That makes way without it.
        bool is_barrier = false;  // low dungeon rail, parapet or village fence
    };
    static Order on_house_wall(int row) {
        Order order{Props::kHungUpper, row};
        order.hangs = true;
        return order;
    }
    // How a face looks: its normal, its light from above, what it is made of and which half of the canvas has its picture.
    struct Look {
        double across = 0, down = 0, light = 1;
        int matter = 0;
        bool overhead = false;
    };
    static constexpr double kInset = 0.13;  // keeps the pixels beside a picture out of it, which the shader blends that far
    static Corner corner(double x, double y, double z, const Look& look, double light, double u, double v);

    // It has to stay until it is done. `sight` says from where the nets of plants show them.
    explicit PropBuilder(Props& props, Fineness fine = {}, const PlantSight& sight = {}) : props_(props), leaves_(fine.leaves), fine_(fine.shapes), sight_(all_around(sight, !fine.shapes)) {}
    // The land goes on behind the southern edge of the room, so a tree whose crown reaches in from there has a trunk as well. Before the first step
    void show_feet() { shows_feet_ = true; }
    void stand_among(int walls) { walls_ = walls; }  // The kind of those of its room (SolidPlace::walls), before the first step
    // Who is told of all furniture, so that the walls behind it open (wall_niches.h). Before the first step, and it has to stay until the last one
    void tell(WallNiches* niches) { niches_ = niches; }
    // One sees the whole room from over this column, which says what of two things that stand side by side is in front. Before the first step
    void look_from(double x) { eye_ = x; }
    // One of a few steps of about the same length. False if nothing was left to do.
    bool step();
    // After that: brings everything in order. The meadow comes among the trees, if that is how it is drawn (meadow_pictures.h).
    void finish(const Meadow& meadow = {});

    // The corners are the upper left, the upper right, the lower left and the lower right one.
    void add(const Order& order, const Corner (&corners)[4]);
    // Many quads that stay together, each in the same order of its corners.
    // In winter with what lies on it.
    void add_body(const Order& order, const std::vector<Corner>& corners, SnowCap cap = {});
    // Quads of something that grows, whose corners go around them, all in the order in which they are given.
    void add_plant(Order order, const std::vector<Corner>& corners, Props::Kind kind = Props::kPlants);
    // The same of something that goes away as a whole where it stands between the eye and Link (thinning.h), with its wood apart
    void add_whole(const Order& order, const std::vector<Corner>& leaves, const std::vector<Corner>& wood);
    // A tree that no tile of the room shows, on the land around it (uplands.h). False as long as its wood still grows
    bool add_beyond(const Tree& tree, double size, double x, double y, double z);
    // Where something touches the floor, all around a point. `dark` is from 0 to 255.
    void add_foot(int row, double x, double y, double z, double wide, double deep, int dark, bool round);
    int row_of(double y) const;  // that something with its foot there belongs to
    void stay(bool stays) { own_ = stays ? kStays : -1; }  // What is added now is a wall (Props::Whole::stays), or not any more.
    // What is added now is what one walks on (Props::Whole::is_deck), the one with this number. Below 0: not any more.
    void deck(int number) { own_ = number < 0 ? -1 : kTrees - 1 - number; }
    bool is_fine() const { return fine_; }
    // Only where the trees stand in a place of which nothing but its cells is known, as if the land went on behind it
    static std::vector<Props::Trunk> find_trunks(Props& props);
    bool is_low() const { return sight_.is_low(); }

private:
    // A tile that is to be shown, and what it stands on.
    struct Tile {
        int plane, column, row;
        int foot;    // row
        int group;
        double base;
        bool is_over;  // its picture lies with the tiles over the player
    };
    // What a tile shows of the flat room.
    struct Shown {
        double left, top, right, bottom;
    };

    const Prop& prop(int plane, int column, int row) const { return props_.cell(plane, column, row).prop; }
    bool goes_on(const Tile& tile, int across, int down) const;
    Shown shown_by(const Tile& tile) const;

    // What step() does. That of which there is much gets the number of its part, and says whether another one is left.
    bool add_plane(int plane, int part);
    bool is_at_edge(int column, int columns);
    bool add_pieces(int part);
    template <void (PropBuilder::*kAdd)()>
    bool at_once(int) { return (this->*kAdd)(), false; }
    void add_piece(int plane, int column, int row, int number);
    void mark_piece(int plane, int column, int row, int number);
    struct Fence {
        int run = -1;
        bool corner = false;
    };
    Fence fence_at(int plane, int column, int row) const;
    void add_village_body(const VillageBody& body, const Piece& piece, Order order, double x, double y, double z, bool mirrored, Fence fence);
    void add_beam(const std::vector<Corner>& corners);
    void find_trees();
    void choose_wood();
    bool grow_wood() const;
    bool is_turned(double x, double y) const;
    void add_next_tree();
    void add_tree(const Tree& tree, int wood, bool has_foot, int column, Order order, double x, double y, double z);
    void plant_tree(const Tree& tree, int wood, const PlantSight& sight, double size, bool has_foot, int column, Order order, double x, double y, double z);
    bool has_part(int plane, int column, int row, int number, int at, bool mirrored) const;
    bool is_behind_post(int plane, int column, int row, const Piece& piece) const;
    bool find_whole(int plane, int column, int row, int number) const;
    bool is_mirrored(int plane, int column, int row, int number) const;
    bool is_torn(int plane, int column, int row) const;
    void add_jails();
    void add_jail(int column, int row, int tiles);
    void add_upons();
    void add_counters();
    void add_rampart();
    void add_season();
    void add_young_wood();
    void add_upon(int plane, int column, int row);
    void add_table_thing(const VillageBody& body, const Order& order, const Vector& at, double wide, bool mirrored, bool raised);
    // Turns something around that was built as the sheet shows it, if the room has it the other way round. Its middle is at `x`.
    static void turn(double x, std::vector<Corner>& corners);
    // A model (models.h) that stands there, whose picture begins at `u` and `v`
    void place_model(void (*model)(Modeller&), const Vector& at, double u, double v, std::vector<Corner>& to);
    void add_faces(const SolidFaces& faces, const Order& order, bool is_clean = false);  // where snow never stays
    void note_neighbour(double left, double right, double back, double front);
    void place_neighbours();

    void add_tile(int plane, int column, int row);
    void add_stand(const Tile& tile);
    void add_front(const Tile& tile);
    void add_top(const Tile& tile);
    bool is_leafy(int plane, int column, int row) const;
    void add_hedge(const Tile& tile);
    void find_hedges();
    int hedge_at(int plane, int column, int row) const;
    void add_kerb(const Tile& tile, const HedgeTile& hedge);
    bool is_walled(const Tile& tile, int front) const;
    void add_sides(const Tile& tile, const Props::Stretch& rows, int order, int foot);
    void add_slope(const Tile& tile);
    void add_log(const Tile& tile);
    void add_small(const Tile& tile);
    void add_low(const Tile& tile);
    Dot find_drawing(const Tile& tile) const;
    void add_low_foot(const Tile& tile);
    void add_parapet(const Tile& tile);
    void add_steps(const Tile& tile);
    void add_stairs(const Tile& tile);

    struct Face {
        Order order;
        uint32_t first;      // of its corners
        uint32_t count = 4;  // more for many quads that stay together
        int own = -1;        // to which whole it belongs, if anybody knows (wholes.h)
        int64_t body = -1;   // Of shades: the first corner of the body from which they were parted
    };
    void keep(const Order& order, const Corner* corners, size_t count);
    void part_shades();
    void put_face(const Face& face);
    void put_wholes(const std::vector<uint32_t>& begins);
    void put_meadow(const Meadow& meadow, int group, int row);
#if defined(__3DS__)
    uint32_t count_quads() const { return static_cast<uint32_t>(props_.corner_count() / 4); }
#else
    uint32_t count_quads() const { return static_cast<uint32_t>(props_.corners.size() / 4); }
#endif
    Props& props_;
    const bool leaves_, fine_;
    static PlantSight all_around(PlantSight sight, bool coarse);  // for an eye that goes around the player
    const PlantSight sight_;
    int stage_ = 0;
    int part_ = 0;  // of that stage, if it has several
    struct CornerPool {
        static constexpr size_t kChunk = 4096;  // 96 KiB per block (1024 quads), avoiding multi-megabyte vector doubling
        std::vector<std::unique_ptr<Corner[]>> chunks;
        size_t total = 0;

        size_t size() const { return total; }
        Corner& operator[](size_t index) { return chunks[index / kChunk][index % kChunk]; }
        const Corner& operator[](size_t index) const { return chunks[index / kChunk][index % kChunk]; }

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

        void copy_to(size_t first, size_t n, std::vector<Corner>& out) const {
            size_t pos = 0;
            while (pos < n) {
                const size_t cur = first + pos;
                const size_t block = cur / kChunk, off = cur % kChunk;
                const size_t take = std::min(n - pos, kChunk - off);
                out.insert(out.end(), chunks[block].get() + off, chunks[block].get() + off + take);
                pos += take;
            }
        }
#if defined(__3DS__)
        void copy_to(size_t first, size_t n, Props::CornerChunks& out) const {
            size_t pos = 0;
            while (pos < n) {
                const size_t cur = first + pos;
                const size_t block = cur / kChunk, off = cur % kChunk;
                const size_t take = std::min(n - pos, kChunk - off);
                out.append(chunks[block].get() + off, take);
                pos += take;
            }
        }
#endif
    };
    std::vector<Face> faces_;
    CornerPool corners_;
    struct Standing {
        const Tree* tree;
        const Piece* piece;
        int column, row;  // of its upper left tile, which may lie outside of the room
        int plane;        // the lowest one that has a part of it
        bool has_foot = false;
        int wood = 0;     // the variant of its trunk and its roots (wood_stock.h)
    };
    void add_trunk(const Standing& one, bool low);
    std::vector<Standing> standing_;  // trees of this room,
    size_t next_tree_ = 0;            // of which these many are built
    struct Grown {
        const Tree* tree;
        int variant;
        double size;
        bool is_low;  // for whom it is seen
        Plant look;
    };
    std::vector<Grown> trees_;  // that stand here, each kind once
    struct Built {
        void (*model)(Modeller&);
        std::vector<Corner> corners;
    };
    std::vector<Built> models_;  // the same of furniture, as if it stood in the corner of the room
    bool shows_feet_ = false;
    int walls_ = -1;
    WallNiches* niches_ = nullptr;
    std::optional<double> eye_;
    std::vector<Neighbour> neighbours_;
    std::vector<size_t> of_neighbours_;  // the face of each
    bool copies_ = false;  // the present tile is shown a second time, turned around an edge of the room
    double mirror_ = 0;    // that edge
    std::vector<int> hedges_;  // for every tile, once somebody asks: of which hedge it is one, from one corner to the next. Below 0: of none
    // Each kind has its own range of numbers. The hedges begin at zero.
    static constexpr int kTrees = 1 << 20, kDecks = 1 << 19, kFences = 1 << 18, kSquareGate = kFences - 1;
    static constexpr int kFixedPost = -2, kStays = -3;  // where two runs meet, and a wall (stay)
    int own_ = -1;                          // of the faces that are added now
    int planted_ = 0;                       // trees
};

}  // namespace beyond
