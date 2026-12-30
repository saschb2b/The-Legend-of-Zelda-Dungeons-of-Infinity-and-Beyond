// Whether one sees at a glance that a door is open, and whether there is light behind it (view/way_shaders.h). As in the game's drawing its way is nearly black, and lit
// at one end only unless the light of a known room falls all the way to the threshold. No game.
#include <algorithm>
#include <array>
#include <numeric>
#include <string>

#include "draw/graphics.h"
#include "draw_context.h"
#include "system_checks.h"
#include "view/all_around.h"
#include "view/doorways.h"
#include "view/prop_builder.h"
#include "view/props.h"
#include "view/shader_set.h"
#include "view/shader_tools.h"
#include "view_test_halls.h"

using namespace beyond;

namespace {

constexpr int kWide = 21, kHigh = 26;  // of an opening

using Rows = std::array<int, kHigh>;

// How bright the middle of a way to the north is, from the threshold up to the lintel. One looks into it from above, as in the game.
Rows look_into(Graphics& graphics, const ShaderSet& shaders, int target, int mesh, int floor, int skin, bool lit_there, float threshold = 0, float aside = 0) {
    graphics.set_target(target);
    graphics.clear(0);
    graphics.set_view(0, 0, kWide, kHigh, {0, 0, kWide, kHigh});
    graphics.set_matrix(Graphics::kWorld, Matrix{{1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1}});  // the opening stands, and the target lies
    graphics.set_shader(shaders[ShaderSet::kWay]);
    put(graphics, "Canvas", {1, 1, 1, 1});
    put(graphics, "Strength", {1, 0, 1});
    put(graphics, "Ambient", {0.7f, 0.7f, 0.7f});
    put(graphics, "EyeAt", {kWide / 2.0f + aside, 200, 230});
    put(graphics, "Side", {0, kWide, 0, 0});
    put(graphics, "Out", {0, -1, lit_there ? 1.0f : 0.0f, 0});
    put(graphics, "Lintel", {0, kHigh});
    put(graphics, "Post", {0, 1});
    put(graphics, "Threshold", {threshold, threshold, threshold});
    if (lit_there) put(graphics, "Next", {0.6f, 0.6f, 0.6f});
    put_texture(graphics, "Structure", skin, Graphics::kFiltered);
    put(graphics, "OnSkin", {0, 0, 1, 1});
    graphics.draw_mesh(mesh, 0, 1, floor);
    graphics.set_shader(-1);
    graphics.reset_target();
    Rows rows{};
    for (int row = 0; row < kHigh; row++) {
        uint8_t pixel[4];
        graphics.read(target, {kWide / 2, row, 1, 1}, pixel);
        rows[static_cast<size_t>(row)] = pixel[1];
    }
    return rows;
}

void test_ends(Graphics& graphics, Quality quality) {
    ShaderSet shaders(graphics);
    shaders.choose(quality);
    const auto one_pixel = [&](uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) {
        Pixels pixel;
        pixel.width = pixel.height = 1;
        pixel.rgba = {red, green, blue, alpha};
        return graphics.add_texture(pixel);
    };
    // Its ground, and two skins of it: that of a plate as it is drawn, and that of a joint, which lies deep and is dark (skin_shaders.h)
    const int floor = one_pixel(128, 128, 128, 255), plate = one_pixel(130, 130, 132, 128), joint = one_pixel(130, 60, 40, 128), target = graphics.add_surface(kWide, kHigh);
    const Corner corners[4] = {{0, 0, 0, 0xffffffff, 0, 0}, {kWide, 0, 0, 0xffffffff, 0, 0}, {kWide, 0, kHigh, 0xffffffff, 0, 0}, {0, 0, kHigh, 0xffffffff, 0, 0}};
    const int mesh = graphics.add_mesh(corners, 1);
    for (const bool lit_there : {true, false}) {
        Rows rows = look_into(graphics, shaders, target, mesh, floor, plate, lit_there), joints = look_into(graphics, shaders, target, mesh, floor, joint, lit_there);
        for (Rows* const one : {&rows, &joints}) {
            if (!lit_there) std::reverse(one->begin(), one->end());  // from the dark end to the one that is lit
        }
        std::string seen;
        for (const int row : rows) seen += " " + std::to_string(row);
        const std::string where = "in quality " + std::to_string(static_cast<int>(quality) + 1) + (lit_there ? " a way to a room with light" : " a way into the dark");
        check(rows[kHigh - 1] > 60, where + " is lit at its end:" + seen);
        check(*std::max_element(rows.begin(), rows.begin() + kHigh / 2) < 28, where + " is nearly black in its other half:" + seen);
        check(*std::max_element(rows.begin(), rows.begin() + kHigh * 3 / 4) < rows[kHigh - 1] / 2, where + " has light on its last rows alone:" + seen);
        const int plates = std::accumulate(rows.begin(), rows.begin() + kHigh / 2, 0), between = std::accumulate(joints.begin(), joints.begin() + kHigh / 2, 0);
        if (quality > Quality::kSmallest) check(between * 4 < plates * 3, where + " shows the joints of its ground in the dark too: " + std::to_string(between) + " beside " + std::to_string(plates));
    }
    const Rows spill = look_into(graphics, shaders, target, mesh, floor, plate, true, 0.60f);
    const Rows seams = look_into(graphics, shaders, target, mesh, floor, joint, true, 0.60f);
    const Rows dark = look_into(graphics, shaders, target, mesh, floor, plate, false, 0.60f);
    check(dark == look_into(graphics, shaders, target, mesh, floor, plate, false), "no light from a dark room even with a previous sample");
    check(spill.front() > 32 && spill.front() + 8 < spill[kHigh / 2] && spill[kHigh / 2] + 8 < spill.back(), "light reaches the mouth and grows towards the far sill");
    bool even = true;
    for (size_t i = 1; i < spill.size(); i++) even = even && spill[i] >= spill[i - 1] - 1 && spill[i] <= spill[i - 1] + 8;
    check(even, "no dark band between the far sill and the floor of the room");
    if (quality > Quality::kSmallest) check(seams[kHigh / 2] * 4 < spill[kHigh / 2] * 3, "the light still shows the joints of the recessed floor");
    // From far to one side the same column shows the floor at its foot and the wall further in.
    const Rows side = look_into(graphics, shaders, target, mesh, floor, plate, true, 0, 400);
    const Rows beside = look_into(graphics, shaders, target, mesh, floor, plate, true, 0.60f, 400);
    check(beside.front() > side.front() && std::equal(side.begin() + kHigh / 2, side.end(), beside.begin() + kHigh / 2), "the light stays off the sides of the passage");
    graphics.remove_block(mesh);
    for (const int one : {floor, plate, joint, target}) graphics.remove_texture(one);
}

struct Side { const char* name; int across, down; double goes; };  // the way out there, and how far the eye's line goes on for every pixel down
constexpr Side kSides[] = {{"to the north", 0, -1, 0.9}, {"to the south", 0, 1, -0.4}, {"to the west", -1, 0, 0.5}, {"to the east", 1, 0, 0.5}};

// One in the middle of a wall. There are four for every kind of dungeon: framed and blown open, with one floor and with two.
constexpr int kEach = 4;
struct Way {
    const Side& side;
    const bool two;
    const Room room;
    const BuiltHall built;
    Doorway doorway;
    Props props;

    Way(const Side& its, int which) : side(its), two(which % 2 != 0), room(make_hall(which / kEach, two)), built(room) {
        const int first = kHallRoof + (two ? kHallWall : 0), last = kHallSize - first - kHallWall, middle = (kHallSize - Doorway::kColumns) / 2;
        doorway.kind = which / kEach;
        doorway.look = which % kEach / 2 ? DoorLook::kBlown : DoorLook::kFramed;
        doorway.door.across = side.across;
        doorway.door.down = side.down;
        doorway.door.lower = two;
        doorway.door.x = (side.across ? side.across < 0 ? first : last : middle) * kTile;
        doorway.door.y = (side.down ? side.down < 0 ? first : last : middle) * kTile;
        props.width = room.columns;
        props.height = room.rows;
        props.cells = built.cells.props;
        PropBuilder to(props);
        add_doorway(to, doorway, built.relief);
        while (to.step()) {}
        to.finish();
    }
};

// How far one sees into a way depends on what hangs from its lintel. The lit end begins right there, so no kind of dungeon may hide it, and none may have a way that ends at once.
void test_lintels() {
    for (const Side& side : kSides) {
        double least = 1000, most = 0;
        for (int which = 0; which < kFloorKinds * kEach; which++) {
            const Way way(side, which);
            const WallFrame::Place foot = way.doorway.frame.at(Door::kWide / 2, Door::kDeep, 0);
            const double deep = way.doorway.lintel.out - (foot.x * side.across + foot.y * side.down) + side.goes * (way.doorway.lintel.up - foot.z);
            least = std::min(least, deep);
            most = std::max(most, deep);
        }
        check(least > 12 && most < 28, std::string("one looks into the ways ") + side.name + " from " + std::to_string(least) + " to " + std::to_string(most) + " pixels deep");
    }
}

// For an eye that goes around the player a frame gets out of the way in one piece, its posts and the lintel over them, although these are drawn one after the other. Only the shade
// of the two posts lies flat on the wall and stays there.
void test_as_one() {
    constexpr size_t kFlat = 2;
    AllAround::set(true);
    for (const Side& side : kSides) {
        int apart = 0;
        std::string which_ones;
        for (int which = 0; which < kFloorKinds * kEach; which++) {
            const Way way(side, which);
            size_t all = 0, most = 0;
            for (int group = 0; group < Props::kGroups; group++) all += way.props.between(static_cast<Props::Group>(group), -1e6, 1e6).count;
            for (const Props::Whole& whole : way.props.wholes) {
                size_t faces = 0;
                for (uint32_t i = whole.first; i < whole.first + whole.count; i++) faces += way.props.quads[i].kind == Props::kBodies ? way.props.quads[i].count : 0;
                most = std::max(most, faces);
            }
            if (most > 0 && most + kFlat == all) continue;
            apart++;
            which_ones += " " + std::to_string(which) + ": " + std::to_string(most) + " of " + std::to_string(all);
        }
        check(apart == 0, std::string("the frames of ways ") + side.name + " go as one," + which_ones);
    }
    AllAround::set(false);
}

}  // namespace

int main() {
    test_lintels();
    test_as_one();
    if (!test::open_context(64, 64, false)) return 1;
    {
        Graphics graphics;
        std::string error;
        if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
        for (int quality = 0; quality < kQualities; quality++) test_ends(graphics, static_cast<Quality>(quality));
        graphics.stop();
    }
    test::close_context();
    return result();
}
