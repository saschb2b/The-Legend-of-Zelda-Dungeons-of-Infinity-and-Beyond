// The walls of a room that is seen from all around (all_around.h). Around a floor they are the same on all four sides: those that one sees from the
// south everywhere else, with more of their stones above, which lose themselves in the dark. Where a door is they are open. One sees only their faces:
// from behind there is nothing of them, so an eye that got into a wall still sees the room.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/door.h"
#include "view/upper_storey.h"
#include "view/wall_courses.h"
#include "view/wall_drawing.h"
#include "view/walls.h"

namespace beyond {

class ClosedWalls {
public:
    static constexpr double kMore = 82;                     // pixels that they go on over the others
    static constexpr double kNight = 104;                   // over the floor: from here on there is no light any more (relief_shaders.h)
    static constexpr double kLeft = 5.5, kRight = 26.5, kRow = 7;  // of a door's drawing: from one side of the opening to the other, and its upper edge

    // Those of a room without courses show the game's drawing. Of a house `drawing` tells which tile of it is which piece of a wall.
    ClosedWalls(const Walls& walls, const WallCourses* courses, const WallDrawing* drawing, const std::vector<Door>& doors, CellGrid::Over over = CellGrid::kDark);
    // One of their faces: which way it looks, where it stands, as x or y, where its corners begin, and whether it is the dark upper storey of an interior wall
    struct Face {
        int across, down;
        double line;
        size_t first;
        bool above = false;
    };
    // Adds the part of them that has the pictures of a floor, face by face. All quads go around their corners the same way, seen from the room.
    void add(CellGrid::Storey storey, std::vector<Corner>& to, std::vector<Face>& faces) const;
    // Where a gate breaks through the foot of the storey on this wall. Its faces are still in Modeller order.
    static void open_gates(const StoreySite& site, const UpperStorey::Run& run, size_t first, std::vector<Corner>& to);
    // A face of a cliff that wall_faces.h has built, without what stands in the way of who goes through one of these doors
    static void open_cliffs(const Walls& walls, const std::vector<Door>& doors, const Corner* quad, std::vector<Corner>& to);

private:
    using Run = WallCourses::Run;
    using Way = WallCourses::Way;
    struct Opening {
        Way way;
        double line, from, to, top;
        bool lower;
    };
    static std::vector<Opening> openings_of(const Walls& walls, const std::vector<Door>& doors);
    bool is_solid(int column, int row) const;
    bool has_face(Way way, int line, int at) const;
    bool has_storey(const Run& run) const;  // of the building (upper_storey.h). A wall that juts into the room has none, and one in the south only in a house.
    bool is_inner(const Run& run) const;    // Floor of this room lies beyond its line, so its dark upper storey would stand before lit floor.
    void add_inner_caps(CellGrid::Storey storey, std::vector<Corner>& to) const;
    int thickness(Way way, int line, int at) const;
    void find(Way way);
    void add_run(const Run& run, CellGrid::Storey storey, std::vector<Corner>& to) const;
    void add_drawing(const Run& run, std::vector<Corner>& to) const;
    void close_corners(const Run& run, size_t first, std::vector<Corner>& to) const;
    // So many pixels away from there the drawing shows what a wall that stands alone has at a place, so many tiles from its foot.
    struct Away { double x = 0, y = 0; };
    Away find_piece(const Run& run, double x, double y, int deep) const;
    bool opens(const Run& run, const Opening& opening) const;
    static void cut_below(std::vector<Corner>& quads, size_t first, double height);
    static void turn(const Run& run, size_t first, std::vector<Corner>& quads);  // All of them go around their corners the same way, seen from the room.

    const Walls& walls_;
    const WallCourses* const courses_;
    const WallDrawing* const drawing_;
    const CellGrid::Over over_;
    const std::vector<UpperStorey::Run> storeys_;
    std::vector<Opening> openings_;
    std::vector<Run> runs_;  // all of their faces without a height
    double floor_west_ = 1e9, floor_east_ = -1e9, floor_north_ = 1e9, floor_south_ = -1e9;
};

}  // namespace beyond
