// What the HD-2D view works out for its figures with plain numbers: where light comes from on a card (view/figure_light.h), what somebody is
// like for it (view/figure_matter.h), where their pictures lie on the page (view/figure_page.h), and who stands in front of whom (view/things.h).
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/figure_light.h"
#include "view/figure_matter.h"
#include "view/figure_page.h"
#include "view/figures.h"
#include "view/kept_cells.h"

using namespace beyond;

namespace {

bool is_near(double a, double b, double most = 0.001) { return std::fabs(a - b) <= most; }

// --- Light -----------------------------------------------------------------------------------------------------------

void test_ways() {
    const TiltedCamera camera;
    const float cosine = static_cast<float>(camera.cosine()), sine = static_cast<float>(camera.sine());
    const FigureLight::Way eye = way_on_card(camera, 0, sine, cosine);
    check(is_near(eye.across, 0) && is_near(eye.down, 0) && is_near(eye.ahead, 1), "a card faces the eye");
    const FigureLight::Way east = way_on_card(camera, 1, 0, 0);
    check(is_near(east.across, 1) && is_near(east.down, 0) && is_near(east.ahead, 0), "the east is at its right");
    const FigureLight::Way above = way_on_card(camera, 0, 0, 1);
    check(above.down < -0.5f && above.ahead > 0.5f, "light from above comes from its upper edge, and reaches its front");
    const FigureLight::Way behind = way_on_card(camera, 0, -1, 0);
    check(behind.down < 0 && behind.ahead < 0, "a lamp in the north is behind it");
    const FigureLight::Way way = way_on_card(camera, 0.48f, -0.6f, 0.64f);
    check(is_near(std::hypot(way.across, way.down, way.ahead), 1), "a way keeps its length");
}

// --- On a coarse scene -----------------------------------------------------------------------------------------------

// Where the picture shows a point of the flat one, in pixels of the game.
struct Seen {
    double x, y;
};
Seen seen_at(const TiltedCamera& camera, const Matrix& view, double x, double y) {
    const auto times = [](const Matrix& matrix, const double (&from)[4], double (&to)[4]) {
        for (int row = 0; row < 4; row++) {
            to[row] = 0;
            for (int column = 0; column < 4; column++) to[row] += static_cast<double>(matrix.at[column * 4 + row]) * from[column];
        }
    };
    const double flat[4] = {x, y, 0, 1};
    double eye[4], shown[4];
    times(view, flat, eye);
    times(camera.projection(), eye, shown);
    return {(shown[0] / shown[3] + 1) * camera.width() / 2, (shown[1] / shown[3] + 1) * camera.height() / 2};
}

void test_pixels() {
    TiltedCamera camera;
    camera.aim(1);
    const auto is_whole = [](double at) { return is_near(at, std::round(at), 0.01); };
    bool are_whole = true, keep_size = true, are_close = true, stay_together = true;
    for (int step = 0; step < 200; step++) {
        camera.x = 1700 + step * 0.37;
        camera.y = 900 + step * 0.61;
        // Somebody whose picture lies between the pixels of the game, and what he holds beside him.
        const double middle = camera.x + 20 + step, foot = camera.y + 210 - step, left = middle - 8.3, top = foot - 23.6;
        const Spot spot{foot, 0, foot};
        const TiltedCamera::Moved by = camera.moved(spot, middle);
        const Matrix view = camera.in_pixels(by, left, top);
        const Seen corner = seen_at(camera, view, left, top), other = seen_at(camera, view, left + 16, top + 24), foot_there = seen_at(camera, view, middle, foot);
        are_whole = are_whole && is_whole(corner.x) && is_whole(corner.y);
        keep_size = keep_size && is_near(other.x - corner.x, 16, 0.01) && is_near(other.y - corner.y, 24, 0.01);
        const TiltedCamera::Point room = camera.project(middle, foot, 0);
        are_close = are_close && std::fabs(foot_there.x - room.x) <= 0.51 && std::fabs(foot_there.y - room.y) <= 0.51;
        const Seen held = seen_at(camera, camera.in_pixels(by, left + 11, top + 9), left + 11, top + 9);
        stay_together = stay_together && is_near(held.x - corner.x, 11, 0.01) && is_near(held.y - corner.y, 9, 0.01);
    }
    check(are_whole, "where the scene has one pixel for each of the game, those of a figure are whole ones of it");
    check(keep_size, "as many as in the flat picture, however far away it is");
    check(are_close, "and its feet are where the room has them");
    check(stay_together, "what somebody holds stays at its place in his hand");
}

// --- Matter ----------------------------------------------------------------------------------------------------------

Stand stand_of(const ThingType& type) {
    Stand stand;
    stand.type = &type;
    return stand;
}

void test_matter() {
    ThingType type;
    type.matter = Matter::kFigure;
    type.clear = 0.5f;
    type.glow = 0.2f;
    Stand stand = stand_of(type);
    const FigureMatter usual = matter_of(stand);
    check(usual.gloss == kSurfaces[Matter::kFigure].gloss && usual.clear == 0.5f && usual.glow == 0.2f, "a creature is what its kind is");
    check(!usual.in_ice && usual.grey == 0, "and nothing else as long as nothing happens to it");

    stand.condition = Stand::kFrozen;
    check(matter_of(stand).in_ice && matter_of(stand).gloss == usual.gloss, "somebody frozen has ice around him, and stays himself in there");
    for (const Stand::Condition condition : {Stand::kStruck, Stand::kBurning, Stand::kShocked}) {
        stand.condition = condition;
        check(matter_of(stand).shines && !usual.shines, "whoever is hit, burns or is under current keeps the colours that the game gives him then");
    }
    stand.condition = Stand::kPetrified;
    check(matter_of(stand).gloss == kSurfaces[Matter::kStone].gloss && matter_of(stand).clear == 0 && matter_of(stand).glow == 0, "stone is only stone");
    check(matter_of(stand).grey == 0, "whose colour the game has given it");
    check(matter_of(stand).whitens > 0.5f && usual.whitens == 0, "and no torch takes that away from it");
    type.armed = true;
    check(!stand.has_metal(), "armour that is stone is no metal, though all of it is grey now");
    stand.condition = Stand::kFrozen;
    check(stand.has_metal(), "but in ice it still is");
}

void test_waking() {
    ThingType type;
    type.matter = Matter::kIron;
    Stand stand = stand_of(type);
    const float iron = kSurfaces[Matter::kIron].metal, stone = kSurfaces[Matter::kStone].metal;
    float last = stone;
    bool grows = true;
    for (int step = 10; step >= 0; step--) {
        stand.asleep = static_cast<float>(step) / 10;
        const FigureMatter matter = matter_of(stand);
        grows = grows && (step == 10 ? is_near(matter.metal, stone) && matter.grey > 0.1f && matter.grey < 0.3f : matter.metal > last);
        last = matter.metal;
    }
    check(grows && is_near(last, iron), "a statue that wakes up is stone in its own colours at first, and becomes more and more what it is");
    check(matter_of(stand).grey == 0, "with all of its colours in the end");
}

// What one sees of somebody half there: how much of the ground, and how light what he is drawn with becomes.
struct Shown {
    float ground, colour;
};
Shown shown_by(const Stand& stand, const FigureGhost& ghost) {
    const float covers = stand.figure.seen * ghost.denser;
    return {1 - covers, covers * ghost.darker};
}

void test_ghosts() {
    ThingType type;
    Stand stand = stand_of(type);
    stand.figure.seen = 0.5f;
    const FigureGhost usual = ghost_of(stand, false);
    check(usual.denser == 1 && usual.darker == 1 && usual.fades == 0, "whoever is only half there is drawn like that");
    // The flat view draws him over the ground and both over black, with the same part of all three
    bool are_same = true;
    for (int part = 1; part < 20; part++) {
        const float cover = static_cast<float>(part) / 20, kept = cover * cover + 1 - cover;
        stand.figure.seen = cover;
        const Shown shown = shown_by(stand, ghost_of(stand, true));
        are_same = are_same && is_near(shown.ground, kept * (1 - cover)) && is_near(shown.colour, kept * cover);
    }
    check(are_same, "but held up he is as dark as in the flat view, with as much of the ground behind him");
    stand.figure.seen = 1;
    check(ghost_of(stand, true).denser == 1 && ghost_of(stand, true).darker == 1, "until all of him is there");

    type.spirit = 0.55f;
    const float kept = 0.55f * 0.55f + 1 - 0.55f, flat = kept * (1 - 0.55f);
    float last = 0;
    bool comes = true;
    for (const float seen : {0.05f, 0.2f, 0.35f, 0.55f}) {
        stand.figure.seen = seen;
        const FigureGhost ghost = ghost_of(stand, seen < 0.3f);
        const float covers = seen * ghost.denser;
        comes = comes && covers > last && covers < 1 && ghost.fades > 0;
        last = covers;
    }
    const FigureGhost ghost = ghost_of(stand, true);
    const Shown shown = shown_by(stand, ghost);
    check(comes, "a ghost comes little by little, and one always sees something through him");
    check(shown.ground > 0.05f && shown.ground < flat / 2, "but much less than in the flat view, where no ground is as light as snow");
    check(is_near(shown.colour, kept * 0.55f, 0.05), "his colours are as dark as there");
    const Colour lines = ghost.shines * last + Colour{1, 1, 1} * shown.ground;
    check(lines.green > lines.red && lines.green > lines.blue && lines.green < flat / 2, "and his black lines are green, but stay dark before snow, too");
}

// --- The page --------------------------------------------------------------------------------------------------------

void test_cells() {
    Stand stand;
    stand.figure = {{128, 96, 64, 96}, 200.5f, 40.25f, 4};
    const Rectangle part = FigurePage::part_of(stand, FigurePage::kWidth, FigurePage::kHeight), place = FigurePage::place_of(stand);
    check(is_near(part.left, 128.0 / FigurePage::kWidth) && is_near(part.bottom, 192.0 / FigurePage::kHeight), "a cell is a part of the page");
    check(is_near(place.left, 200.5) && is_near(place.top, 40.25), "whose corner is a place in the flat picture");
    check(is_near(place.right - place.left, 16) && is_near(place.bottom - place.top, 24), "a fine one has more pixels for the same size");
}

// --- Order -----------------------------------------------------------------------------------------------------------

// Only a cell with another picture is drawn anew, wherever it is in the list.
void test_kept_cells() {
    KeptCells cells;
    const Area one{0, 0, 20, 30}, two{21, 0, 16, 16}, wide{21, 0, 18, 16};
    cells.begin();
    check(!cells.keep(one, 7) && !cells.keep(two, 8), "at first there is nothing");
    cells.begin();
    check(cells.keep(one, 7) && !cells.keep(two, 9), "what looks the same stays");
    cells.begin();
    check(cells.keep(two, 9) && !cells.keep(one, 0), "also in another order. Nobody knows what may change");
    cells.begin();
    check(!cells.keep(one, 0) && !cells.keep(wide, 9), "nor does another size stay");
    cells.begin();
    check(!cells.keep(two, 9), "and what somebody else has drawn over is gone");
    cells.forget();
    cells.begin();
    check(!cells.keep(two, 9), "like everything on a new canvas");
}

void test_order() {
    ThingType type, painted;
    painted.kind = ThingType::kPainted;
    std::vector<Stand> stands;
    const auto add = [&](const ThingType& what, int level, double order, bool tall = false) {
        Stand stand = stand_of(what);
        stand.level = level;
        stand.spot.order = order;
        stand.tall = tall;
        stand.object = static_cast<int>(stands.size());
        stands.push_back(stand);
    };
    add(type, kLevelUpper, 20);
    add(type, kLevelLower, 30);
    add(painted, kLevelUpper, 40);
    add(type, kLevelUpper, 50);
    add(type, kLevelUpper, 50.5);
    add(type, kLevelLower, 60, true);
    std::vector<int> seen;
    double done = 0;
    bool in_order = true;
    const auto go = [&](int level, RoomModels::Which which) {
        seen.clear();
        done = -INFINITY;
        each_from_the_back(stands, level, which, [&](double from, double to) {
            in_order = in_order && to > from && from >= done;
            done = to;
        }, [&](const Stand& stand) {
            in_order = in_order && done > stand.spot.order + 4;
            seen.push_back(stand.object);
        });
        return seen;
    };
    check(go(kLevelUpper, RoomModels::kEvery) == std::vector<int>{0, 3, 4}, "everybody on a level comes once, but not what is part of the floor");
    check(in_order && std::isinf(done), "after the scenery that stands behind them, and in the end comes what is left of it");
    check(go(kLevelLower, RoomModels::kEvery) == std::vector<int>{1, 5}, "the lower floor has its own");
    check(go(kLevelLower, RoomModels::kTall) == std::vector<int>{5}, "and those in rooms that have only that one can be asked for alone");
}

// --- For an eye that goes around -------------------------------------------------------------------------------------

// Where the picture has a point of a card, and how far away the canvas takes that for, from -1 to 1
struct InPicture {
    double x, y, far;
};
InPicture place_of(const TiltedCamera& camera, const Matrix& view, double x, double y) {
    const Matrix all = view * camera.projection();
    const auto row = [&](int at) { return static_cast<double>(all.at[at]) * x + static_cast<double>(all.at[4 + at]) * y + static_cast<double>(all.at[12 + at]); };
    return {(row(0) / row(3) + 1) * camera.width() / 2, (row(1) / row(3) + 1) * camera.height() / 2, row(2) / row(3)};
}

// The hero, his shield and his lantern stand at the same place, one drawn over the other.
void test_pieces() {
    constexpr double kStep = 1.0 / 32768;  // of a canvas with 16 bits for the depths
    bool are_apart = true, are_together = true;
    for (const double turn : {0.0, 77.0, 180.0, 290.0}) {
        for (const double away : {46.0, 88.0, 160.0}) {
            TiltedCamera camera;
            camera.take(TiltedCamera::Follow{128, 100, 30, away, 12, turn});
            Stand below, above;
            below.spot = above.spot = {100, 0, 130};
            above.over = 1;
            for (const double x : {120.0, 136.0}) {
                for (const double y : {106.0, 130.0}) {
                    const InPicture one = place_of(camera, camera.standing(below.spot, 128, Figures::before_of(below)), x, y), other = place_of(camera, camera.standing(above.spot, 128, Figures::before_of(above)), x, y);
                    are_apart = are_apart && one.far - other.far > 2 * kStep;
                    are_together = are_together && is_near(one.x, other.x, 0.01) && is_near(one.y, other.y, 0.01);
                }
            }
        }
    }
    check(are_apart, "what is drawn over somebody is nearer than he is, from every side");
    check(are_together, "and stays where it is in the picture");
}

}  // namespace

int main() {
    test_ways();
    test_pixels();
    test_matter();
    test_waking();
    test_ghosts();
    test_cells();
    test_kept_cells();
    test_order();
    test_pieces();
    return result();
}
