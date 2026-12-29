// Figures that are carved (view/sculptures.h): each file in game/models is what its script makes today, it costs no more than the body from shapes
// that it replaces, and one that is damaged is none.
#include "view/sculptures.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "core/sha256.h"
#include "tests/files.h"
#include "view/models.h"
#include "view/models_parts.h"
#include "view/props.h"
#include "view/solids.h"
#include "view/still_things.h"
#include "view_bodies.h"

using namespace beyond;

namespace {

const std::string kCheckout = BEYOND_CHECKOUT;  // from CMakeLists.txt

struct Figure {
    Sculpture::Name name;
    void (*add)(Modeller&);  // it, or what is built from shapes if there is none
    bool is_on_wall;
    Bounds bounds;           // aside, down the drawing or to the south, and out of the wall or the floor
    bool is_laid_back = false;  // From above it lies behind its drawing. Its bounds are the columns and the rows of that, which end with the plinth, and how far out of it something stands.
};

void add_watcher(Modeller& to) {
    ShapeFaces shape;
    add_still_thing(ThingShape::kBeamos, {}, 0, to.is_fine(), shape);
    to.corners() = std::move(shape.seen);
}
void add_fairy(Modeller& to) { add_fairy_statue(to); }

const std::vector<Figure>& figures() {
    static const std::vector<Figure> all = {
        {Sculpture::kDemon, kFortressModels.pieces[2], false, {{0, 4, -0.1}, {32, 32.1, 35}}},
        {Sculpture::kTuskedMask, kFortressModels.murals[1], true, {{-0.5, -3, -0.1}, {32.5, 21, 21}}},
        {Sculpture::kTortoise, kLanmolaModels.pieces[0], false, {{0, 0, -0.1}, {32, 32, 27}}},
        {Sculpture::kGreyTortoise, kMoldormModels.pieces[0], false, {{0, 0, -0.1}, {32, 32, 27}}},
        {Sculpture::kHornedMask, kFortressModels.murals[0], true, {{-1.5, -3, -0.1}, {33.5, 23, 19}}},
        {Sculpture::kBoar, find_great_mural_model(1), true, {{0, -1, -0.1}, {64, 24, 20}}},
        {Sculpture::kWatcher, add_watcher, false, {{0, -12, -0.1}, {16, 0, 43}}},
        {Sculpture::kOwl, kRuinsModels.pieces[2], false, {{0, 0, -30}, {32, 32.1, 12}}, true},
        {Sculpture::kWizard, kFortressModels.pieces[0], false, {{0, 0, -30}, {32, 32.1, 12}}, true},
        {Sculpture::kIdol, kTempleModels.pieces[0], false, {{0, 0, -30}, {32, 32.1, 12}}, true},
        {Sculpture::kKnight, kFortressModels.pieces[1], false, {{0, 0, -30}, {32, 32.1, 12}}, true},
        {Sculpture::kFairy, add_fairy, false, {{0, 11, 2.9}, {32, 23, 34}}},
    };
    return all;
}

// As one sees it: on the floor, or on the wall in the north. That leans back a little, and the rows of a drawing are further apart there.
Corners build_as_seen(const Figure& figure, bool fine) {
    ModelSpace space = space_on_floor(0, 0, 0, 0, 0);
    if (figure.is_on_wall) {
        space.down = {0, 0.3333, -1.4167};
        space.out = cross(space.right, unit(space.down));
    }
    Corners corners;
    Modeller to(space, fine, corners);
    figure.add(to);
    const Vector first = figure.is_laid_back ? Vector{0, 5.47, 17.9} : Vector{};  // where the first row of its drawing is
    if (figure.is_laid_back) space.down = {0, 0.829, -0.559}, space.out = {0, 0.559, 0.829};
    for (Corner& corner : corners) {  // back to pixels of the drawing
        const Vector at = Vector{static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)} - first;
        corner.y = static_cast<float>(dot(at, space.down) / dot(space.down, space.down)), corner.z = static_cast<float>(dot(at, space.out));
    }
    return corners;
}

std::vector<uint8_t> file_of(Sculpture::Name name) { return read_file(kCheckout + "/game/" + Sculpture::file_of(name)); }

std::string stem_of(Sculpture::Name name) {
    const std::string file = Sculpture::file_of(name);
    const size_t from = file.rfind('/') + 1;
    return file.substr(from, file.rfind('.') - from);
}

// Whoever changes a script makes its figure again, and that counts for the scripts that it uses, too. The file knows the first eight bytes of their checksum.
void test_scripts() {
    const auto script = [](const std::string& name) {
        std::vector<uint8_t> text = read_file(kCheckout + "/engine/tools/models/" + name + ".py");
        text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());  // as the checkout of a Windows may have them
        return text;
    };
    const std::vector<uint8_t> common = script("sculpture"), skin = script("skin"), carving = script("carving");
    const std::string uses_skin = "\nfrom skin import";
    for (const Figure& figure : figures()) {
        const std::string name = stem_of(figure.name);
        const std::vector<uint8_t> file = file_of(figure.name), own = script(name);
        Sha256 sum;
        sum.add(view(own));
        if (std::search(own.begin(), own.end(), uses_skin.begin(), uses_skin.end()) != own.end()) sum.add(view(skin));
        sum.add(view(common));
        sum.add(view(carving));
        const std::string prefix = "Carving ";
        // An artist's ordinary Blender export no longer comes from a script.
        if (std::search(file.begin(), file.end(), prefix.begin(), prefix.end()) == file.end()) continue;
        const auto stamp = prefix + sum.finish().substr(0, 16);
        check(!own.empty() && std::search(file.begin(), file.end(), stamp.begin(), stamp.end()) != file.end(),
              Sculpture::file_of(figure.name) + " comes from engine/tools/models/" + name + ".py as it is now");
    }
}

void test_bodies() {
    for (const Figure& figure : figures()) {
        const std::string name = stem_of(figure.name);
        const std::vector<uint8_t> file = file_of(figure.name);
        std::string error;
        Sculpture::set(figure.name, {}, error);
        const Corners fine_before = build_as_seen(figure, true), coarse_before = build_as_seen(figure, false);
        check(Sculpture::set(figure.name, view(file), error), name + " can be read: " + error);
        const Corners fine = build_as_seen(figure, true), coarse = build_as_seen(figure, false);
        check(fine.size() != fine_before.size(), name + " takes the place of what is built from shapes");
        check(fine.size() <= fine_before.size() && coarse.size() <= coarse_before.size(),
              name + " costs no more than that: " + std::to_string(fine.size() / 4) + " and " + std::to_string(coarse.size() / 4) + " faces instead of " +
                  std::to_string(fine_before.size() / 4) + " and " + std::to_string(coarse_before.size() / 4));
        Verdict all;
        all.add(fine, coarse, figure.bounds);
        all.tell(name, 2000);
    }
}

// The builder folds a face between its higher corners (PropBuilder::keep), and which ones these are depends on the wall. If one of its corners points inwards, one
// of its triangles would lie over the other one there. The scripts make no such faces.
void test_folds() {
    struct Wall { Vector right, down; double deep; };
    const Wall kFloor{{1, 0, 0}, {0, 1, 0}, 1}, kNorth{{1, 0, 0}, {0, 0.3333, -1.4167}, 1}, kSouth{{-1, 0, 0}, {0, -1, -0.3317}, 1}, kWest{{0, -1, 0}, {0.5, 0, -1.4167}, 0.4},
        kEast{{0, 1, 0}, {-0.5, 0, -1.4167}, 0.4};
    for (const Figure& figure : figures()) {
        std::vector<Wall> walls = {kFloor};
        if (figure.is_on_wall) walls = {kNorth, kSouth, kWest, kEast};
        if (figure.name == Sculpture::kBoar) walls = {kNorth};
        size_t faces = 0, over = 0;
        for (const Wall& wall : walls) {
            ModelSpace space = space_on_floor(0, 0, 0, 0, 0);
            space.right = wall.right, space.down = wall.down, space.out = cross(wall.right, unit(wall.down)) * wall.deep;
            for (const bool fine : {true, false}) {
                Corners corners;
                Modeller to(space, fine, corners);
                Sculpture::show(figure.name, to);
                for (size_t face = 0; face + 4 <= corners.size(); face += 4) {
                    const Corner* const quad = &corners[face];
                    const auto at = [quad](int i) { return Vector{static_cast<double>(quad[i].x), static_cast<double>(quad[i].y), static_cast<double>(quad[i].z)}; };
                    const Vector a = at(0), b = at(1), c = at(3), d = at(2), out = cross(c - a, d - b);
                    faces++;
                    if (quad[0].z + quad[3].z > quad[1].z + quad[2].z) continue;  // from a to c, as the script has made it
                    over += dot(cross(b - a, d - a), out) < 0 || dot(cross(c - b, d - b), out) < 0;
                }
            }
        }
        check(faces > 0 && over == 0, "no face of " + stem_of(figure.name) + " lies on itself: " + std::to_string(over) + " of " + std::to_string(faces));
    }
}

// Only the stone shows the warning. The dark opening and the eye that moves before it keep their own colours.
void test_warning() {
    for (const bool fine : {false, true}) {
        ShapeFaces usual, warning;
        add_still_thing(ThingShape::kBeamos, {}, 0, fine, usual);
        add_still_thing(ThingShape::kBeamos, {}, kWarns, fine, warning);
        bool shine = false, stone = false;
        for (const Corner& corner : usual.seen) {
            const auto kind = (corner.colour >> 24) & 31;
            if (kind == Matter::kStone) stone = true;
            if (kind == Matter::kGlaze && (corner.colour & (1u << 16))) shine = true;
        }
        check(shine && stone, "the watching statue has polished curves and a rough stone foot");
        size_t bright = 0, dark = 0;
        bool same = usual.seen.size() == warning.seen.size();
        for (size_t i = 0; same && i < warning.seen.size(); i++) {
            const Corner& a = usual.seen[i];
            const Corner& b = warning.seen[i];
            same = a.x == b.x && a.y == b.y && a.z == b.z && a.u == b.u && a.v == b.v;
            if (a.u >= Props::kOnCanvas) dark += a.colour == b.colour;
            else bright += (a.colour >> 24) != Matter::kFire && (b.colour >> 24) == Matter::kFire && (b.colour >> 16 & 255) == 0;
        }
        check(same && bright > 0 && dark > 0 && bright + dark == usual.seen.size(), "the warning lights every stone and leaves the dark hollow alone");
    }
}

// Steel and glaze have curved faces that can reflect a lamp. Their stands also need rough stone.
void test_polish() {
    for (const Figure& figure : figures()) {
        if (figure.name != Sculpture::kKnight && figure.name != Sculpture::kIdol && figure.name != Sculpture::kWatcher) continue;
        for (const bool fine : {true, false}) {
            const Corners seen = build_as_seen(figure, fine);
            bool shine = false, dull = false;
            for (const Corner& corner : seen) {
                const auto kind = (corner.colour >> 24) & 31;
                const bool small = corner.colour & (1u << 16);
                if (kind == Matter::kStone) dull = true;
                if (kind == (figure.name == Sculpture::kKnight ? Matter::kSteel : Matter::kGlaze) && small) shine = true;
            }
            check(shine && dull, stem_of(figure.name) + " has polished curves and rough stone");
        }
    }
}

// Whatever is wrong with a file, it is no figure or one of its own size, and then the body from shapes is there.
void test_damage() {
    TestDice dice;
    for (const Figure& figure : figures()) {
        const std::string name = stem_of(figure.name);
        const std::vector<uint8_t> file = file_of(figure.name);
        Sculpture one;
        std::string error;
        bool all_short = true;
        for (size_t size = 0; size < file.size(); size += size < 64 ? 1 : 1 + dice.below(97)) all_short = all_short && !one.read(view(file).part(0, size), error) && one.is_empty() && !error.empty();
        check(all_short, "a part of " + name + " is no figure");
        size_t read = 0, most = 0;
        for (int i = 0; i < 400; i++) {
            std::vector<uint8_t> damaged = file;
            for (int j = 0; j < 1 + i % 8; j++) damaged[i % 2 ? dice.below(damaged.size()) : dice.below(64)] = static_cast<uint8_t>(dice.roll() >> 8);
            if (!one.read(view(damaged), error)) continue;
            read++;
            most = std::max(most, build(true, [&](Modeller& to) { one.add(to, {{{}, {}}}); }).size());
        }
        check(read > 0 && most <= 4 * file.size(), "a damaged " + name + " is no larger than its file");
        check(!Sculpture::set(figure.name, view(file).part(0, file.size() / 2), error), "half of " + name + " is none");
        check(!build_as_seen(figure, true).empty(), "and what is built from shapes stands there");
        Sculpture::set(figure.name, view(file), error);
    }
}

}  // namespace

int main() {
    test_scripts();
    test_bodies();
    test_folds();
    test_warning();
    test_polish();
    test_damage();
    return result();
}
