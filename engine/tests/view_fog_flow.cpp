// The fog that lies on the ground and flows (view/fog_flow.h).
#include <cmath>
#include <cstring>

#include "system_checks.h"
#include "view/fog_flow.h"

using namespace beyond;

namespace {

constexpr float kTrunkX = 122, kTrunkY = 122, kTrunk = 9, kWall = 60, kBuilt = 100;
constexpr Rectangle kPart{0, 0, 240, 240};

FogFlow::Ground meadow(const void*, float, float) {
    FogFlow::Ground ground;
    ground.rest = 1;
    return ground;
}

FogFlow::Ground with_trunk(const void* self, float x, float y) {
    FogFlow::Ground ground = meadow(self, x, y);
    if (std::hypot(x - kTrunkX, y - kTrunkY) < kTrunk) ground.open = 0;
    return ground;
}

// A room without any fog of its own, that ends at a wall in the west
FogFlow::Ground hall(const void*, float x, float) {
    FogFlow::Ground ground;
    ground.open = ground.seen = x < kWall ? 0.0f : 1.0f;
    return ground;
}

// One that is built only when somebody gets close to it: until then nobody knows what lies in the north.
FogFlow::Ground until_built(const void* is_there, float x, float y) {
    FogFlow::Ground ground = meadow(nullptr, x, y);
    if (y < kBuilt && !*static_cast<const bool*>(is_there)) ground.open = ground.seen = ground.rest = 0;
    return ground;
}

struct Field {
    FogFlow flow;
    FogFlow::Ask ask;
    Rectangle part = kPart;
    int64_t step = 1000;

    explicit Field(FogFlow::Ask ground, int cell = 4, int every = 1) : ask(ground) {
        flow.open(cell, every);
        flow.go_on(step, part, nullptr, ask, {});
    }
    void run(int steps, const std::vector<Stir>& stirs = {}, const std::vector<FogFlow::Source>& sources = {}) {
        for (int i = 0; i < steps; i++) flow.go_on(++step, part, nullptr, ask, i == 0 ? stirs : std::vector<Stir>{}, sources);
    }
    float mean(float x, float y, float far) const {
        float all = 0;
        int count = 0;
        for (float down = y - far; down <= y + far; down += 4) {
            for (float across = x - far; across <= x + far; across += 4, count++) all += flow.at(across, down).much;
        }
        return all / static_cast<float>(count);
    }
};

void check_quiet() {
    Field field(meadow);
    bool sound = true;
    float least = 9, most = 0;
    for (int i = 0; i < 20; i++) {
        field.run(30);
        const float much = field.mean(120, 120, 80);
        sound = sound && std::isfinite(much) && field.flow.thickest() <= FogFlow::kMost;
        least = std::min(least, much);
        most = std::max(most, much);
    }
    check(sound, "there is never more of it than can be shown");
    check(least > 0.6f && most < 1.1f, "and about as much as should lie there: " + std::to_string(least) + " to " + std::to_string(most));
}

void check_same_again() {
    Field one(with_trunk), other(with_trunk);
    Stir stir;
    stir.kind = Stir::kBlows;
    stir.x = stir.y = 90;
    stir.far = 30;
    stir.strength = 2;
    one.run(5, {stir});
    other.run(5, {stir});
    bool same = one.flow.rows() == other.flow.rows();
    for (int row = 0; row < one.flow.rows() && same; row++) same = std::memcmp(one.flow.now(row), other.flow.now(row), sizeof(FogFlow::Air) * static_cast<size_t>(one.flow.columns())) == 0;
    check(same, "the same steps give the same fog");
}

void check_trunk() {
    Field with(with_trunk), without(meadow);
    float through = 0, around = 0;
    for (int i = 0; i < 12; i++) {
        with.run(20);
        without.run(20);
        const FogFlow::Air inside = with.flow.at(kTrunkX, kTrunkY);
        through = std::max(through, std::hypot(inside.across, inside.down));
        for (const float side : {-14.0f, 14.0f}) {
            const FogFlow::Air here = with.flow.at(kTrunkX, kTrunkY + side), free = without.flow.at(kTrunkX, kTrunkY + side);
            around = std::max(around, std::hypot(here.across - free.across, here.down - free.down));
        }
    }
    check(through == 0, "nothing flows through a trunk");
    check(around > 0.03f, "but around it: " + std::to_string(around));
}

void check_blow(int cell, int every) {
    Field struck(meadow, cell, every), other(meadow, cell, every);
    Stir stir;
    stir.kind = Stir::kBlows;
    stir.x = stir.y = 120;
    stir.far = 36;
    stir.strength = 2.4f;
    stir.lasts = 6;
    struck.run(14, {stir});
    other.run(14);
    const float soon = struck.mean(120, 120, 12) / other.mean(120, 120, 12);
    check(soon < 0.55f, "a blow clears the ground: " + std::to_string(soon));
    struck.run(220);
    other.run(220);
    const float later = struck.mean(120, 120, 12) / other.mean(120, 120, 12);
    check(later > 0.75f, "and it comes back: " + std::to_string(later));
}

void check_walk() {
    Field walked(meadow), other(meadow);
    for (int i = 0; i < 60; i++) {
        Stir stir;
        stir.x = 60 + static_cast<float>(i);
        stir.y = 120;
        stir.across = 1;
        walked.run(1, {stir});
        other.run(1);
    }
    const float behind = walked.mean(110, 120, 4) / other.mean(110, 120, 4), beside = walked.mean(100, 160, 8) / other.mean(100, 160, 8);
    check(behind < 0.75f, "who walks leaves a lane: " + std::to_string(behind));
    check(std::fabs(beside - 1) < 0.1f, "and nobody sees it from far away: " + std::to_string(beside));
}

// The part that is worked out goes along with the picture. What one sees may not change by that.
void check_moving() {
    Field still(with_trunk), moving(with_trunk);
    still.run(40);
    moving.run(40);
    float most = 0;
    for (int i = 0; i < 40; i++) {
        moving.part = {kPart.left + static_cast<float>(i), kPart.top + static_cast<float>(i) / 2, kPart.right + static_cast<float>(i), kPart.bottom + static_cast<float>(i) / 2};
        still.run(1);
        moving.run(1);
        for (float y = 90; y < 170; y += 8) {
            for (float x = 90; x < 170; x += 8) most = std::max(most, std::fabs(still.flow.at(x, y).much - moving.flow.at(x, y).much));
        }
    }
    check(most < 0.06f, "it stays the same when the picture moves: " + std::to_string(most));
}

void check_pour() {
    Field room(hall);
    room.flow.go_inside(true);
    room.run(200);
    check(room.flow.thickest() == 0, "a room without any has none");
    FogFlow::Source source;
    source.pour.x = 110;
    source.pour.y = 100;
    source.pour.down = 0.55f;
    source.pour.wide = 13;
    for (int i = 0; i < 100; i++) {
        source.gone += 0.3f;
        room.run(1, {}, {source});
    }
    check(room.mean(110, 112, 6) > 0.7f, "it lies thick before the edge: " + std::to_string(room.mean(110, 112, 6)));
    check(room.mean(110, 130, 6) > 0.15f, "and runs on from there: " + std::to_string(room.mean(110, 130, 6)));
    check(room.mean(kWall - 10, 110, 4) == 0, "but not through a wall");
    check(room.mean(210, 210, 12) < 0.02f, "nor through the whole room: " + std::to_string(room.mean(210, 210, 12)));
    room.run(500);
    check(room.flow.thickest() < 0.03f, "after some seconds it is gone: " + std::to_string(room.flow.thickest()));
}

// A room with much of it does not begin in one picture.
void check_pieces() {
    constexpr int kRows = 8;
    Field all(meadow);
    FogFlow flow;
    flow.open(4, 1, kRows);
    int64_t step = 1000;
    int full = 0;
    bool grows = true;
    for (int i = 1; i <= 20; i++) {
        // The camera goes on to the south while the first rows come.
        const float down = static_cast<float>(i / 2 * 4);
        flow.go_on(++step, {kPart.left, kPart.top + down, kPart.right, kPart.bottom + down}, nullptr, &meadow, {});
        int rows = 0;
        for (int row = 0; row < flow.rows(); row++) rows += flow.now(row)[flow.columns() / 2].much > 0.5f;
        grows = grows && rows >= full && rows - full <= kRows + 1;
        full = rows;
    }
    check(grows, "it begins some rows at a time");
    check(full == flow.rows() && std::fabs(flow.at(120, 160).much - all.flow.at(120, 160).much) < 0.4f, "and then all of it is there");
}

// A room that comes late lies in it like one that was there from the beginning.
void check_late() {
    constexpr int kRows = 8;
    bool is_there = false;
    Field all(meadow);
    FogFlow flow;
    flow.open(4, 1, kRows);
    const auto run = [&](int steps) {
        for (int i = 0; i < steps; i++) {
            all.run(1);
            flow.go_on(all.step, kPart, &is_there, &until_built, {});
        }
    };
    run(60);
    const float before = flow.at(120, 60).much, south = flow.at(120, 180).much;
    is_there = true;
    run(20);
    check(before == 0 && flow.at(120, 60).much < 0.2f, "nobody asks by himself");
    flow.ask_again();
    run(1);
    const bool begins = flow.at(120, 10).much > 0.5f && flow.at(120, 60).much < 0.2f;
    run(12);
    const float north = flow.at(120, 60).much / all.flow.at(120, 60).much, other = flow.at(120, 180).much;
    check(begins && std::fabs(north - 1) < 0.25f, "what is known later has its fog at once, some rows at a time: " + std::to_string(north));
    check(std::fabs(other - all.flow.at(120, 180).much) < 0.1f && south > 0.5f, "and that of the rest does not begin anew");
}

// The window gets another shape, or one edge of the picture stays where the land ends while the other one goes on. What was seen stays as it was.
void check_shape() {
    constexpr int kRows = 8;
    constexpr Rectangle kWide{-120, 0, 360, 240};
    Stir stir;
    stir.kind = Stir::kBlows;
    stir.x = stir.y = 90;
    stir.far = 30;
    stir.strength = 2;
    Field stays(meadow);
    stays.run(5, {stir});
    Field gets_wide = stays;
    stays.run(2);
    gets_wide.part = kWide;
    gets_wide.run(2);
    float other = 0;
    for (float y = 20; y < 220; y += 4) {
        for (float x = 20; x < 220; x += 4) other = std::max(other, std::fabs(stays.flow.at(x, y).much - gets_wide.flow.at(x, y).much));
    }
    check(other < 0.1f, "in a wider picture the fog lies as before: " + std::to_string(other));
    check(gets_wide.flow.at(-60, 200).much > 0.5f && gets_wide.flow.at(300, 20).much > 0.5f, "and at both sides as if it had always been there");

    FogFlow flow;
    flow.open(4, 1, kRows);
    int64_t step = 1000;
    const auto least_in = [&](float x) {
        float least = 9;
        for (int row = 0; row < flow.rows(); row++) least = std::min(least, flow.at(x, flow.y(row)).much);
        return least;
    };
    for (int i = 0; i < 12; i++) flow.go_on(++step, kPart, nullptr, &meadow, {});
    float least = 9, beside = 9;
    for (int i = 0; i < 90; i++) {
        const float right = kPart.right + static_cast<float>(i / 3 * 4);
        flow.go_on(++step, {kPart.left, kPart.top, right, kPart.bottom}, nullptr, &meadow, {});
        least = std::min(least, least_in(120));
        beside = std::min(beside, least_in(right - 6));
    }
    check(least > 0.4f, "while one edge of the picture stays the fog does not begin anew: " + std::to_string(least));
    check(beside > 0.4f, "and what comes into it has some at once: " + std::to_string(beside));

    flow.go_on(++step, {-240, 0, 600, 240}, nullptr, &meadow, {});
    const float north = flow.at(-120, 10).much, south = flow.at(-120, 230).much;
    for (int i = 0; i < 12; i++) flow.go_on(++step, {-240, 0, 600, 240}, nullptr, &meadow, {});
    check(least_in(120) > 0.4f && north > 0.5f && south == 0 && least_in(-120) > 0.4f, "much more at once comes some rows at a time");

    // The next change comes before all of the last one is there.
    flow.go_on(++step, {-480, 0, 840, 240}, nullptr, &meadow, {});
    for (int i = 0; i < 12; i++) flow.go_on(++step, {-480, 40, 840, 240}, nullptr, &meadow, {});
    check(least_in(-400) > 0.4f && least_in(800) > 0.4f, "and no row of it is left out when its northern edge goes on: " + std::to_string(least_in(-400)));
    flow.clear();
    for (int i = 0; i < 30; i++) flow.go_on(++step, {kPart.left, kPart.top, kPart.right + 4 * static_cast<float>(i), kPart.bottom}, nullptr, &meadow, {});
    check(least_in(120) > 0.4f, "it comes while the picture gets wider in every step: " + std::to_string(least_in(120)));
}

}  // namespace

int main() {
    check_quiet();
    check_shape();
    check_pieces();
    check_late();
    check_same_again();
    check_trunk();
    check_blow(4, 1);
    check_blow(8, 2);
    check_walk();
    check_moving();
    check_pour();
    return result();
}
