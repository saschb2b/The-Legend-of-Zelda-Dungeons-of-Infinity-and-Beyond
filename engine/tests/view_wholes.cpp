// What is one whole thing for an eye that goes around the player (view/wholes.h).
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/wholes.h"

using namespace beyond;

namespace {

uint32_t next = 0;  // Each part has a quad of its own, by which it is found again

WholePart body(float left, float top, float right, float bottom, float low, float high) {
    WholePart part;
    part.quads = {next++, 1, Props::kOnUpper, Props::kBodies};
    part.place = {left, top, right, bottom};
    part.low = low;
    part.high = high;
    part.is_body = true;
    return part;
}
WholePart face(float left, float top, float right, float bottom, float low, float high) {
    WholePart part = body(left, top, right, bottom, low, high);
    part.is_body = false;
    return part;
}
WholePart owned(WholePart part, int own, int house = -1) {
    part.own = own;
    part.house = house;
    return part;
}

struct Found {
    Props props;
    explicit Found(const std::vector<WholePart>& parts) { find_wholes(parts, props); }

    // To which whole thing a part belongs, below 0 to none
    int of(const WholePart& part) const {
        for (size_t whole = 0; whole < props.wholes.size(); whole++) {
            const Props::Whole& one = props.wholes[whole];
            for (uint32_t at = one.first; at < one.first + one.count; at++) {
                if (props.quads[at].first == part.quads.first) return static_cast<int>(whole);
            }
        }
        return -1;
    }
    size_t count() const { return props.wholes.size(); }
};

// A wall that is made of tiles is left out block by block where nobody sees it, but nothing beside it goes with it.
void test_walls() {
    WholePart wall = face(0, 0, 8, 8, 0, 50), top = face(8, 0, 16, 8, 20, 50);
    const WholePart sign = face(2, 8, 8, 9, 10, 24);
    wall.stays = top.stays = true;
    const Found found({wall, sign, top});
    check(found.count() == 2 && found.of(wall) == found.of(top) && found.of(wall) != found.of(sign), "what stays is never in one piece with what goes");
    check(found.props.wholes[static_cast<size_t>(found.of(wall))].stays && !found.props.wholes[static_cast<size_t>(found.of(sign))].stays, "and says so");
}

void test_bodies() {
    const WholePart table = body(40, 40, 72, 56, 0, 14), jug = body(50, 44, 56, 50, 14, 24), chair = body(80, 40, 92, 52, 0, 16);
    const Found found({table, chair, jug});
    check(found.count() == 2 && found.of(table) == found.of(jug) && found.of(table) != found.of(chair), "what stands on a table goes with it, a chair beside it does not");
    const Props::Whole& whole = found.props.wholes[static_cast<size_t>(found.of(table))];
    check(whole.place.left == 40 && whole.place.right == 72 && whole.low == 0 && whole.high == 24 && whole.count == 2 && whole.house < 0, "with a box around both");

    const WholePart carpet = body(0, 0, 60, 60, 0, 1);
    check(Found({carpet}).count() == 0, "what lies flat hides nobody");
    const WholePart below = body(40, 40, 72, 56, -22, -8);
    const Found floors({table, below});
    check(floors.count() == 2 && floors.of(table) != floors.of(below), "one floor has nothing to do with the other");
}

// A curtain stays at its window when the counter that touches it goes, and all that hangs together there is one thing.
void test_hung() {
    const WholePart counter = body(48, 60, 104, 84, 0, 14);
    WholePart curtain = body(40, 70, 48.2f, 90, 10, 34), rod = body(40, 66, 43, 94, 32, 35), nail = face(41, 80, 45, 82, 6, 20);
    curtain.hangs = rod.hangs = nail.hangs = true;
    const Found found({counter, curtain, rod, nail, face(44, 82, 48, 84, 0, 12)});
    check(found.of(counter) >= 0 && found.of(curtain) >= 0 && found.of(counter) != found.of(curtain), "what hangs on a wall does not go with what stands before it");
    check(found.of(curtain) == found.of(rod), "but with what hangs there beside it");
    const Props::Whole& single = found.props.wholes[static_cast<size_t>(found.of(nail))];
    check(single.count == 1, "nor do single faces there go with those of tiles");
}

void test_long() {
    std::vector<WholePart> fence;
    for (int i = 0; i < 12; i++) fence.push_back(body(static_cast<float>(i * 16), 100, static_cast<float>(i * 16 + 16), 104, 0, 16));
    const Found found(fence);
    check(found.count() > 3, "a long fence does not go as a whole: " + std::to_string(found.count()));
    bool all = true;
    for (const WholePart& post : fence) all = all && found.of(post) >= 0;
    check(all, "but all of it can go");
    const WholePart wall = body(0, 200, 200, 208, 0, 30), lamp = face(20, 208, 24, 212, 10, 22);
    const Found long_one({wall, lamp});
    check(long_one.count() == 2 && long_one.of(wall) != long_one.of(lamp), "a body that is long by itself is one thing");
}

void test_tiles() {
    const WholePart top = face(32, 32, 40, 40, 12, 12), front = face(32, 40, 40, 40, 0, 12), far = face(96, 32, 104, 40, 0, 12);
    const Found found({top, front, far});
    check(found.count() == 2 && found.of(top) == found.of(front) && found.of(top) != found.of(far), "faces of tiles that lie together are put together");
}

// A house and a hedge know to whom their faces belong, however far these lie apart.
void test_owned() {
    const WholePart roof = owned(body(0, 0, 160, 80, 40, 70), 0, 0), front = owned(face(0, 80, 160, 80, 0, 40), 0, 0), sign = owned(face(150, 82, 158, 84, 20, 30), 0, 0);
    const WholePart hedge = owned(face(160, 78, 168, 86, 0, 13), 5), end = owned(face(260, 78, 268, 86, 0, 13), 5), other = owned(face(168, 86, 176, 94, 0, 13), 6);
    const Found found({roof, hedge, front, end, sign, other});
    check(found.count() == 3 && found.of(roof) == found.of(front) && found.of(roof) == found.of(sign), "all of a house goes together");
    check(found.of(hedge) == found.of(end) && found.of(hedge) != found.of(roof) && found.of(other) != found.of(hedge), "a hedge goes as far as its corner, and not with the house that it touches");
    check(found.props.wholes[static_cast<size_t>(found.of(roof))].house == 0 && found.props.wholes[static_cast<size_t>(found.of(hedge))].house < 0, "and one knows which of them is a house");
}

// Crowns touch each other. Each goes with its own trunk, and says below which height one sees past that.
void test_trees() {
    WholePart crown = owned(body(0, 0, 60, 60, 0, 120), 1), beside = owned(body(50, 0, 110, 60, 0, 120), 2);
    crown.leaves = 62, beside.leaves = 58;
    const WholePart wood = owned(body(18, 20, 42, 44, 0, 96), 1), its = owned(body(68, 20, 92, 44, 0, 96), 2);
    const Found found({crown, beside, wood, its});
    check(found.count() == 2 && found.of(crown) == found.of(wood) && found.of(beside) == found.of(its) && found.of(crown) != found.of(beside), "a tree goes with its trunk, and without the next one");
    check(found.props.wholes[static_cast<size_t>(found.of(crown))].leaves == 62, "and one sees him below its leaves");
}

void test_shades() {
    WholePart table = body(40, 40, 72, 56, 0, 14);
    const WholePart chair = body(80, 40, 92, 52, 0, 16);
    table.shades = {next++, 1, Props::kOnUpper, Props::kShades};
    const Found found({table, chair});
    const Props::Whole& whole = found.props.wholes[static_cast<size_t>(found.of(table))];
    check(whole.count == 2 && found.props.quads.size() == 3, "the shades of a table are apart from it, and go when it goes");
    bool is_there = false;
    for (uint32_t at = whole.first; at < whole.first + whole.count; at++) is_there = is_there || found.props.quads[at].first == table.shades.first;
    check(is_there && found.props.wholes[static_cast<size_t>(found.of(chair))].count == 1, "with nothing else");
}

// The logs of a bridge are flat and lie side by side for as long as it takes. Whoever walks below sees past all of it.
void test_decks() {
    std::vector<WholePart> logs;
    for (int i = 0; i < 24; i++) {
        WholePart log = owned(body(static_cast<float>(i * 8), 100, static_cast<float>(i * 8 + 8), 132, -3, 3), 9);
        log.is_deck = true;
        logs.push_back(log);
    }
    WholePart other = owned(body(192, 100, 200, 132, -3, 3), 10);
    other.is_deck = true;
    logs.push_back(other);
    logs.push_back(body(40, 90, 48, 98, 0, 16));
    const Found found(logs);
    check(found.count() == 3 && found.of(logs.front()) == found.of(logs[23]) && found.of(logs.front()) != found.of(other), "all logs of a bridge are one, however long that is");
    const Props::Whole &bridge = found.props.wholes[static_cast<size_t>(found.of(logs.front()))], &post = found.props.wholes[static_cast<size_t>(found.of(logs.back()))];
    check(bridge.is_deck && bridge.place.right == 192 && !post.is_deck, "and one knows that people walk on it");
}

// Nothing is drawn twice and nothing forgotten.
void test_all() {
    std::vector<WholePart> parts;
    for (int i = 0; i < 300; i++) {
        const float x = static_cast<float>(i * 37 % 400), y = static_cast<float>(i * 53 % 300), wide = static_cast<float>(4 + i % 5 * 9);
        WholePart part = i % 3 ? body(x, y, x + wide, y + 6, 0, 20) : face(x, y, x + 8, y + 8, 0, 20);
        if (i % 7 == 0) part = owned(part, i % 4);
        parts.push_back(part);
    }
    const Found found(parts);
    std::vector<uint32_t> firsts;
    for (const Props::Quads& quads : found.props.quads) firsts.push_back(quads.first);
    std::sort(firsts.begin(), firsts.end());
    check(firsts.size() == parts.size() && std::adjacent_find(firsts.begin(), firsts.end()) == firsts.end(), "each part belongs to one whole thing");
    uint32_t after = 0;
    bool in_order = true;
    for (const Props::Whole& whole : found.props.wholes) in_order = in_order && whole.first == after && whole.count > 0, after = whole.first + whole.count;
    check(in_order && after == found.props.quads.size(), "whose parts lie one after another");
}

}  // namespace

int main() {
    test_walls();
    test_bodies();
    test_hung();
    test_long();
    test_tiles();
    test_owned();
    test_trees();
    test_shades();
    test_decks();
    test_all();
    return result();
}
