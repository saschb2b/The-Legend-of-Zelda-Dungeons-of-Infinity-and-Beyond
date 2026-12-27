// Builds the scenery of a room (props.h). The shapes that are made of single tiles are in prop_shapes.cpp, and stairs in stairs.cpp.
#pragma once

#include <cstdint>
#include <vector>

#include "view/hedges.h"
#include "view/meadow.h"
#include "view/modeller.h"
#include "view/plants.h"
#include "view/props.h"
#include "view/snow_caps.h"

namespace beyond {

struct VillageBody;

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
        double trunk = 0;  // the middle of a tree, for Props::grown
    };
    // How a face looks: its normal, its light from above, what it is made of and which half of the canvas has its picture.
    struct Look {
        double across = 0, down = 0, light = 1;
        int matter = 0;
        bool overhead = false;
    };
    static constexpr double kInset = 0.13;  // keeps the pixels beside a picture out of it, which the shader blends that far
    static Corner corner(double x, double y, double z, const Look& look, double light, double u, double v);

    // It has to stay until it is done. `leaves` says whether every leaf is there, or only nets that show pictures of plants (plants.h), and
    // `sight` from where.
    explicit PropBuilder(Props& props, bool leaves = true, const PlantSight& sight = {}) : props_(props), leaves_(leaves), sight_(sight) {}
    // The land goes on behind the southern edge of the room, so a tree whose crown reaches in from there has a trunk as well. Before the first step
    void show_feet() { shows_feet_ = true; }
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
    // A tree that no tile of the room shows, on the land around it (uplands.h). False as long as its wood still grows
    bool add_beyond(const Tree& tree, double size, double x, double y, double z);
    // Where something touches the floor, all around a point. `dark` is from 0 to 255.
    void add_foot(int row, double x, double y, double z, double wide, double deep, int dark, bool round);
    int row_of(double y) const;  // that something with its foot there belongs to
    bool is_fine() const { return leaves_; }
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
    void add_village_body(const VillageBody& body, const Piece& piece, Order order, double x, double y, double z, bool mirrored);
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
    void add_upon(int plane, int column, int row);
    void add_table_thing(const VillageBody& body, const Order& order, const Vector& at, double wide, bool mirrored, bool raised);
    // Turns something around that was built as the sheet shows it, if the room has it the other way round. Its middle is at `x`.
    static void turn(double x, std::vector<Corner>& corners);
    // A model (models.h) that stands there, whose picture begins at `u` and `v`
    void place_model(void (*model)(Modeller&), const Vector& at, double u, double v, std::vector<Corner>& to);
    void add_faces(const SolidFaces& faces, const Order& order);

    void add_tile(int plane, int column, int row);
    void add_stand(const Tile& tile);
    void add_front(const Tile& tile);
    void add_top(const Tile& tile);
    bool is_leafy(int plane, int column, int row) const;
    void add_hedge(const Tile& tile);
    void add_kerb(const Tile& tile, const HedgeTile& hedge);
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
    };
    void keep(const Order& order, const Corner* corners, size_t count);
    void put_face(const Face& face);
    void put_meadow(const Meadow& meadow, int group, int row);
    uint32_t count_quads() const { return static_cast<uint32_t>(props_.corners.size() / 4); }
    Props& props_;
    const bool leaves_;
    const PlantSight sight_;
    int stage_ = 0;
    int part_ = 0;  // of that stage, if it has several
    std::vector<Face> faces_;
    std::vector<Corner> corners_;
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
    bool copies_ = false;  // the present tile is shown a second time, turned around an edge of the room
    double mirror_ = 0;    // that edge
};

}  // namespace beyond
