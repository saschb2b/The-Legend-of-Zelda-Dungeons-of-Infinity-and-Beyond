// The year in the village (view/season.h): what trees and bushes are like in spring and in autumn (view/season_leaves.h), what lies on the roofs then, the leaves that somebody has raked
// together (view/raked_leaves.h), and the pumpkins at the end of October (view/pumpkins.h). view_ground.cpp has what lies on the ground.
#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "system_checks.h"
#include "tests/model_pack.h"
#include "view/all_around.h"
#include "view/cells.h"
#include "view/houses.h"
#include "view/models.h"
#include "view/prop_builder.h"
#include "view/pumpkins.h"
#include "view/raked_leaves.h"
#include "view/season_leaves.h"
#include "view/village_models.h"
#include "view_scenery.h"

using namespace beyond;

namespace {

using Corners = std::vector<Corner>;

int kind_of(const Corner& corner) { return static_cast<int>(corner.colour >> 24 & 31); }
bool is_dark_in_the_dark(const Corner& corner) { return kind_of(corner) == Matter::kShade && !(corner.colour >> 24 & kLies); }
int count_of(const Corners& corners, Matter::Kind kind) {
    return static_cast<int>(std::count_if(corners.begin(), corners.end(), [&](const Corner& corner) { return kind_of(corner) == kind; })) / 4;
}

// --- Pumpkins --------------------------------------------------------------------------------------------------------

void test_pumpkins() {
    std::set<size_t> forms;
    for (const bool fine : {true, false}) {
        ShapeFaces pot;
        add_shape(ThingShape::kPot, {}, fine ? kFineShapes : kCoarseShapes, pot);
        const Extent usual = extent_of(pot.seen);
        for (int which = 0; which < kPumpkins; which++) {
            const std::string who = "pumpkin " + std::to_string(which) + (fine ? ": " : " with fewer faces: ");
            ShapeFaces faces;
            add_pumpkin(which, {}, fine, faces);
            const Extent size = extent_of(faces.seen);
            check(size.left > usual.left - 1 && size.right < usual.right + 1 && size.front < usual.front + 1.5 && size.high > usual.high - 3 && size.high < usual.high + 5 && size.low > -0.6 && size.low < 2, who + "it is as large as a pot" + told(size) + told(usual));
            check(faces.feet.size() == pot.feet.size() && std::fabs(faces.feet[0].x - pot.feet[0].x) < 0.6 && std::fabs(faces.feet[0].y - pot.feet[0].y) < 1.5, who + "and stands where that does");
            const int bright = count_of(faces.seen, Matter::kFire), light = count_of(faces.seen, Matter::kShade), all = static_cast<int>(faces.seen.size() / 4);
            check(bright > 10, who + "light comes out of its face: " + std::to_string(bright));
            check(light > 2 && std::none_of(faces.seen.begin(), faces.seen.end(), is_dark_in_the_dark), who + "it comes through its skin and falls on what is around it, in a dark room, too");
            // What shines through the skin lies on that. The two others are on the ground and in the air.
            Corners body, shines;
            for (size_t i = 0; i + 3 < faces.seen.size(); i += 4) {
                const bool is_light = kind_of(faces.seen[i]) == Matter::kShade, is_large = std::fabs(faces.seen[i].x - faces.seen[i + 3].x) > 12;
                if (!is_large) (is_light ? shines : body).insert((is_light ? shines : body).end(), faces.seen.begin() + static_cast<ptrdiff_t>(i), faces.seen.begin() + static_cast<ptrdiff_t>(i) + 4);
            }
            const Extent skin = extent_of(body), lit = extent_of(shines);
            check(lit.left > skin.left - 0.1 && lit.right < skin.right + 0.1 && lit.front < skin.front + 0.1 && lit.high < skin.high && lit.low > skin.low - 0.1, who + "the light in its skin stays there" + told(lit) + told(skin));
            check(count_of(faces.mirrored, Matter::kShade) == 0 && !faces.mirrored.empty(), who + "a mirror below it has no light and shade");
            check(all < (fine ? 240 : 130), who + "it has " + std::to_string(all) + " faces");
            // The face looks to the south, and nothing of it is on the other side.
            const bool looks = std::all_of(faces.seen.begin(), faces.seen.end(), [](const Corner& corner) { return kind_of(corner) != Matter::kFire || corner.y > -3.9f; });
            check(looks, who + "it looks at us");
            if (fine) forms.insert(faces.seen.size());
        }
    }
    check(forms.size() == kPumpkins, "no two of them are alike");
    // It is the same wherever it stands.
    ShapeFaces here, there;
    SolidPlace place;
    add_pumpkin(1, place, true, here);
    place.x = place.u = 16, place.y = 5;
    add_pumpkin(1, place, true, there);
    // A few faces are seen from their very edge: whether those are left out depends on the last digits of a place.
    const Extent first = extent_of(here.seen), second = extent_of(there.seen);
    const bool same = is_near(first.left + 16, second.left) && is_near(first.right + 16, second.right) && is_near(first.back + 5, second.back) && is_near(first.front + 5, second.front) && is_near(first.high, second.high);
    const int more = static_cast<int>(there.seen.size() / 4) - static_cast<int>(here.seen.size() / 4);
    check(same && std::abs(more) < 8, "it looks the same wherever it stands: " + std::to_string(more) + " faces more" + told(first) + told(second));
}

// He throws them as he throws a pot, and then one sees all of their sides (view/tossing.h).
void test_thrown_pumpkins() {
    for (int which = 0; which < kPumpkins; which++) {
        const std::string who = "pumpkin " + std::to_string(which) + " in the air: ";
        const auto seen_from = [&](double x, double y, double z) {
            SolidPlace place;
            place.eye[0] = x, place.eye[1] = y, place.eye[2] = z;
            ShapeFaces faces;
            add_pumpkin(which, place, true, faces);
            return faces.seen;
        };
        const auto without_light = [](const Corners& corners) {
            Corners body;
            std::copy_if(corners.begin(), corners.end(), std::back_inserter(body), [](const Corner& corner) { return kind_of(corner) != Matter::kShade; });
            return body;
        };
        ShapeFaces standing;
        add_pumpkin(which, {}, true, standing);
        const Corners front = seen_from(0, 0.559, 0.829), back = seen_from(0, -1, 0), below = seen_from(0, 0, -1);
        const Extent usual = extent_of(without_light(standing.seen)), now = extent_of(without_light(front));
        check(is_near(usual.left, now.left) && is_near(usual.right, now.right) && is_near(usual.front, now.front) && is_near(usual.high, now.high) && is_near(usual.low, now.low, 0.5), who + "from the front it is what it was" + told(usual) + told(now));
        check(count_of(front, Matter::kFire) == count_of(standing.seen, Matter::kFire) && count_of(back, Matter::kFire) == 0, who + "nobody sees its face from behind");
        const auto lie = [](const Corners& corners) {
            int count = 0;
            for (size_t i = 0; i + 3 < corners.size(); i += 4) count += std::all_of(&corners[i], &corners[i] + 4, [](const Corner& corner) { return kind_of(corner) == Matter::kShade && std::fabs(corner.z) < 0.5f; });
            return count;
        };
        check(lie(standing.seen) == 1 && lie(front) == 0, who + "its light does not lie at its foot any more");
        const Extent foot = extent_of(without_light(below));
        check(foot.low < 0.6 && foot.right - foot.left > 0.9 * (usual.right - usual.left) && !without_light(back).empty(), who + "and it has a back and a foot" + told(foot));
    }
}

// Those on the benches of the village
void test_benches() {
    int count = 0;
    for (int row = 0; row < 128; row++) {
        for (int column = 0; column < Sheet::kColumns; column++) {
            const VillageBody* const body = find_village_body(column, row);
            if (!body || !body->carved) continue;
            count++;
            for (int seed = 0; seed < 12; seed++) {
                Corners usual, carved;
                Modeller to(space_on_floor(0, 0, 0, 0, 0), true, usual), other(space_on_floor(0, 0, 0, 0, 0), true, carved);
                body->model(to, seed), body->carved(other, seed);
                const Extent before = extent_of(usual), now = extent_of(carved);
                check(now.left > before.left - 2 && now.right < before.right + 2 && now.front < before.front + 2 && now.high > before.high + 8, "a pumpkin sits on a bench, and not beside it" + told(now));
                Corners pumpkin(carved.begin() + static_cast<ptrdiff_t>(usual.size()), carved.end());
                const Extent own = extent_of(pumpkin);
                check(own.right < 14 || own.left > 18, "and leaves room for one who wants to sit there" + told(own));
            }
        }
    }
    check(count == 1, "one kind of bench has them: " + std::to_string(count));
}

// --- Leaves ----------------------------------------------------------------------------------------------------------

Season spring(double far) { return {Season::kSpring, static_cast<float>(far)}; }
Season autumn(double far) { return {Season::kAutumn, static_cast<float>(far)}; }

struct Share {
    double gone = 0, blossoms = 0, green = 0;
    std::set<int> colours;
};
Share share_of(const Tree& tree, const Season& season, int variant) {
    constexpr int kLeaves = 400;
    Tree there = tree;
    there.season = season;
    const SeasonCrown crown(there, variant);
    Share share;
    for (int i = 0; i < kLeaves; i++) {
        const SeasonLeaf leaf = crown.leaf(1, (i + 0.5) / kLeaves);
        share.gone += leaf.what == SeasonLeaf::kGone ? 1.0 / kLeaves : 0;
        share.blossoms += leaf.what == SeasonLeaf::kBlossom ? 1.0 / kLeaves : 0;
        share.green += leaf.what == SeasonLeaf::kGreen && (leaf.colours == tree.colours || leaf.colours == kLateLeaves) ? 1.0 / kLeaves : 0;
        if (leaf.what != SeasonLeaf::kGone) share.colours.insert(leaf.colours);
    }
    return share;
}

void test_crowns() {
    constexpr int kVillage = 6;
    int with_blossoms = 0, all = 0;
    for (const Tree& tree : all_trees(kVillage)) {
        if (!tree.has_crown()) continue;
        double most_bare = 0, least_bare = 1;
        std::set<std::set<int>> looks;
        for (int variant = 0; variant < kTreeVariants; variant++) {
            const Share usual = share_of(tree, {}, variant), may = share_of(tree, spring(0.5), variant), early = share_of(tree, autumn(0.02), variant), october = share_of(tree, autumn(0.4), variant), late = share_of(tree, autumn(1), variant);
            check(usual.gone == 0 && usual.blossoms == 0, "on every other day a crown is as it was");
            all++, with_blossoms += may.blossoms > 0.1;
            check(may.gone == 0, "nothing falls off in spring");
            check(early.green + early.blossoms > october.green && late.gone >= october.gone && october.gone >= early.gone, "leaves turn, and then they fall");
            check(late.gone < 0.9, "some stay until December: " + std::to_string(late.gone));
            most_bare = std::max(most_bare, late.gone), least_bare = std::min(least_bare, october.gone);
            looks.insert(october.colours);
        }
        check(looks.size() > 1 || kTreeVariants == 1, "two trees of a kind are not alike in autumn");
        check(least_bare < 0.35, "some keep their leaves for long: " + std::to_string(least_bare));
    }
    check(with_blossoms * 2 > all, "most have blossoms in spring: " + std::to_string(with_blossoms) + " of " + std::to_string(all));

    // Each leaf turns once, and none turns back.
    bool forward = true;
    for (int i = 0; i < 60; i++) {
        const auto is_turned = [&](double far) { return leaf_of_hedge(autumn(far), false, (i % 10) / 9.0, (i / 10) / 5.0).colours != kLateLeaves; };
        for (double far = 0; far < 1; far += 0.05) forward = forward && (!is_turned(far) || is_turned(far + 0.05));
    }
    check(forward, "a hedge gets golden from day to day, and not green again");
    check(leaf_of_hedge({}, false, 0.9, 0.9).colours == kHedgeColours && leaf_of_hedge({}, true, 0.9, 0.9).colours == kVineColours && count_hedge_blossoms({}, 1, 1) <= 1, "on every other day it is as it was");
    float usual[60 * 4] = {}, same[60 * 4] = {};
    for (int i = 0; i < 60 * 4; i++) usual[i] = same[i] = static_cast<float>(i);
    colour_season({}, same);
    check(std::equal(std::begin(usual), std::end(usual), std::begin(same)), "and so are its colours");
}

// --- What lies about -------------------------------------------------------------------------------------------------

Props build_on(const Room& room, bool fine, const Season& season, bool square = false) {
    Props props = room.look();
    props.season = season;
    props.pole.there = square;
    PropBuilder builder(props, fine);
    while (builder.step()) {}
    builder.finish();
    return props;
}

// The large ones of the forest also stand around the village.
void test_old_trees() {
    const auto of = [](bool snows, const Season& season, int variant) {
        Tree tree = large_tree();
        tree.snows = snows, tree.season = season;
        return grow_tree(tree, variant).crown;
    };
    const auto part = [](const Corners& crown, auto&& is_so) { return static_cast<double>(std::count_if(crown.begin(), crown.end(), is_so)) / static_cast<double>(crown.size()); };
    const auto is_shape = [](const Corner& corner, PlantShape shape) { return (corner.colour >> 24 & 7) == static_cast<uint32_t>(shape); };
    const auto is_snow = [&](const Corner& corner) { return is_shape(corner, PlantShape::kBlossom) && static_cast<int>(corner.v) >> 18 == static_cast<int>(LeafForm::kClump); };
    const auto is_blossom = [&](const Corner& corner) { return is_shape(corner, PlantShape::kBlossom) && !is_snow(corner); };
    std::set<std::set<uint32_t>> looks;
    int white = 0;
    for (int variant = 0; variant < kTreeVariants; variant++) {
        const Corners usual = of(false, {}, variant), winter = of(true, {}, variant), may = of(false, spring(0.5), variant), october = of(false, autumn(0.4), variant);
        check(part(usual, is_snow) == 0 && part(usual, is_blossom) == 0, "on every other day an old tree is as it was");
        check(winter.size() == usual.size() && part(winter, is_snow) > 0.2 && part(winter, is_snow) < 0.6, "snow takes the place of leaves on the upper side of its boughs: " + std::to_string(part(winter, is_snow)));
        check(may.size() == usual.size(), "nothing falls off in spring");
        white += part(may, is_blossom) > 0.3;
        check(october.size() > usual.size() * 6 / 10 && october.size() <= usual.size(), "nobody sees through it in autumn: " + std::to_string(october.size() * 100 / usual.size()) + " of 100");
        std::set<uint32_t> colours;
        for (const Corner& corner : october) {
            if (is_shape(corner, PlantShape::kLeaf)) colours.insert(corner.colour >> 27);
        }
        looks.insert(colours);
    }
    check(white >= 3 && white < kTreeVariants, "some are full of blossoms, and some are not: " + std::to_string(white));
    check(looks.size() > 2, "and in autumn each is another one: " + std::to_string(looks.size()));
}

void test_roofs() {
    constexpr int kColumn = 8, kRow = 6, kWide = 12, kHigh = 6;
    Room room;
    room.house(kColumn, kRow, kWide, kHigh);
    const auto house_in = [&](const Season& season) {
        Props props = room.look();
        props.season = season;
        return find_houses(props).front();
    };
    check(house_in({}).fallen.empty() && house_in(spring(0.5)).fallen.empty(), "without a tree beside it nothing lies on a roof");
    const House house = house_in(autumn(0.5));
    check(house.fallen.size() > 5 && house.fallen.size() < 60, "in autumn the wind brings some leaves to every roof: " + std::to_string(house.fallen.size()));
    bool on_it = true;
    for (const House::Fallen& leaf : house.fallen) on_it = on_it && leaf.x > 3 && leaf.x < house.wide() - 3 && leaf.y > 3 && leaf.y < house.deep() - 3 && leaf.kind >= House::kGoldenLeaf;
    check(on_it, "and they lie on it");
    for (const bool fine : {true, false}) {
        const Extent usual = extent_of(bodies(build_on(room, fine, {}), Props::kOnLower)), now = extent_of(bodies(build_on(room, fine, autumn(0.5)), Props::kOnLower));
        check(is_near(usual.left, now.left, 0.5) && is_near(usual.right, now.right, 0.5) && is_near(usual.back, now.back, 0.5) && is_near(usual.front, now.front, 0.5) && now.high < usual.high + 2, "the house stays as large as it is" + told(now));
    }
}

void test_heap() {
    const Room room;
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also with fewer faces";
        check(build_on(room, fine, {}, true).corners.empty() && build_on(room, fine, spring(0.5), true).corners.empty() && build_on(room, fine, autumn(0.5)).corners.empty(), "nobody rakes leaves together on other days or in other rooms" + way);
        const Props there = build_on(room, fine, autumn(0.5), true);
        const Extent size = extent_of(bodies(there, Props::kOnWalls));
        AllAround::set(true);
        const Extent raised = extent_of(bodies(build_on(room, fine, autumn(0.5), true), Props::kOnWalls));
        AllAround::set(false);
        check(raised.low > kWallHeight - 1.5 && raised.low < kWallHeight + 0.5 && is_near(raised.high, size.high + kWallHeight, 0.3), "the heap and rake rest on the ledge from all sides" + way + told(raised));
        check(bodies(there, Props::kOnLower).empty() && size.left > kLeft + 440 && size.right < kLeft + 505 && size.back > kTop + 440 && size.front < kTop + 475 && size.low > -1.5 && size.high < 14, "they lie on the rocks beside the square" + way + told(size));
    }
}

}  // namespace

int main() {
    open_models();
    test_pumpkins();
    test_thrown_pumpkins();
    test_benches();
    test_crowns();
    test_old_trees();
    test_roofs();
    test_heap();
    return result();
}
