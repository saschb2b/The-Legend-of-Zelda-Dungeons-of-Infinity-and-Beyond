// What flies through a room for a moment: it stays between the walls, comes to rest on the floor and not on the furniture, and leaves room for
// others.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "tests/system_checks.h"
#include "view/bands.h"
#include "view/embers.h"
#include "view/life.h"
#include "view/particles.h"

namespace beyond {

namespace {

// A room with a wall in the north, whose foot is a slope, and a box in its middle. South of 100 there is only the lower floor.
float ground(const void*, float x, float y, bool& low) {
    constexpr float kLower = -22, kWall = 34;
    if (y < 0) return std::min(-y * 1.4f, kWall);
    if (x > 40 && x < 50 && y > 40 && y < 50) return 10;
    low = low || y > 100;
    return low ? kLower : 0;
}
const Particles::Ground kGround{&ground, nullptr};

Particle stone(float x, float y, float z) {
    Particle stone;
    stone.x = x;
    stone.y = y;
    stone.z = z;
    stone.weight = 0.2f;
    stone.bounce = 0.4f;
    stone.life = 400;
    return stone;
}

// Where it is after so many steps.
Particle later(const Particle& particle, int steps) {
    Particles all;
    all.add(particle);
    for (int i = 0; i < steps; i++) all.step(kGround, {});
    return all.all().empty() ? Particle{} : all.all().front();
}

void test_falling() {
    const Particle rests = later(stone(20, 20, 30), 200);
    check(rests.rests && rests.z == 0 && rests.under == 0, "a stone comes to rest on the floor");
    Particle flies = stone(20, 20, 10);
    flies.up = 3;
    check(later(flies, 5).z > 10 && !later(flies, 5).rests, "one that is thrown up flies first");
    Particle down = stone(20, 90, 4);
    down.down = 1.5f;
    const Particle below = later(down, 200);
    check(below.rests && below.z == -22 && below.depth.low && below.depth.level == 0, "one that rolls over the edge lies on the lower floor");
    Particle above = stone(20, 20, 30);
    above.depth.level = 4;
    check(later(above, 2).depth.level == 4 && later(above, 200).depth.level == 2, "what fell from above all things lies among them");
    Particle leaf = stone(20, 20, 30);
    leaf.bounce = 0;
    check(later(leaf, 100).z == 0, "a leaf stays where it falls");
    for (const int steps : {1, 9, 24}) {
        Particle crumb = stone(20, 20, 6);
        crumb.land_at(29.5f, 13.25f, 0, steps, 0.13f);
        const Particle before = later(crumb, steps - 1), lies = later(crumb, steps), after = later(crumb, 80);
        check(!before.rests && lies.rests && std::hypot(lies.x - 29.5f, lies.y - 13.25f) < 0.01f && after.x == lies.x && after.y == lies.y && after.z == 0,
              "what is thrown to a place lies there after " + std::to_string(steps) + " steps, and stays");
    }
}

void test_walls() {
    Particle north = stone(20, 10, 12);
    north.down = -2;
    north.up = 1;
    const Particle back = later(north, 200);
    check(back.y > -3 && back.z < 3 && back.rests, "a wall throws a stone back");
    Particle high = stone(20, 10, 30);
    high.down = -2;
    high.up = 5;
    check(later(high, 200).y > -30, "no stone flies over a wall");
    const Particle box = later(stone(45, 45, 30), 200);
    check(box.rests && box.z == 0, "nothing stays on a box, it slides down");
}

void test_sky() {
    RoomModel room;
    for (int floor : {0, 6, 8}) {
        room.floor = floor;
        for (bool indoors : {false, true}) {
            room.relief.indoors = indoors;
            const Life::Air air = Life::Air::of(room);
            const Wings::Kinds wings = air.wings({4, true, 900});
            const bool shut = indoors && floor != 8;  // the roof of the ruins is broken
            check(wings.butterflies == (shut ? 0 : 4) && wings.birds == (shut ? 0 : 900), "no butterflies or bird shadows inside the mountain");
            check(wings.moths, "moths can still come to a flame");
            Particles motes;
            air.drift(motes, {});
            check(motes.all().empty() == shut, "no pollen, leaves or petals in a cave");
        }
    }
}

void test_life() {
    Particles all(4);
    for (int i = 0; i < 9; i++) all.add(stone(0, 10, 0), i < 3 ? 1 : 0.5f);
    check(all.all().size() == 3, "what does not matter leaves room for others");
    Particles full(4);
    for (int i = 0; i < 9; i++) full.add(stone(0, 10, 0));
    const size_t before = full.all().size();
    for (int i = 0; i < 9; i++) full.add(stone(0, 10, 0), Particles::kTells);
    check(before == 4 && full.all().size() == 13, "what the game tells the player with always comes");
    Particles told(4);
    for (int i = 0; i < 4; i++) told.add(stone(0, 10, 0), Particles::kTells);
    told.add(stone(0, 10, 0));
    check(told.all().size() == 4, "and all others make room for it");
    Particle short_one = stone(0, 10, 0);
    short_one.life = 10;
    check(later(short_one, 11).life != 10, "a particle ends with its life");
    Particle late = short_one;
    late.age = -5;
    check(late.there() == 0 && later(late, 8).age == 3, "one can come later");
    all.fade(2);
    for (int i = 0; i < 2; i++) all.step(kGround, {});
    check(all.all().empty(), "all of them go when their room is left");
}

// West of 0 there is a pond.
bool pond(const void*, float x, float, Colour& ring) {
    ring = {0, 0, 1};
    return x < 0;
}

void test_water() {
    const Particles::Ground ground{&beyond::ground, nullptr, &pond};
    const auto falls = [&](Particle particle) {
        Particles all;
        all.add(particle);
        while (!all.all().empty() && all.all().front().z > 0.5f) all.step(ground, {});
        return all.all().empty() ? Particle{} : all.all().front();
    };
    const Particle ring = falls(stone(-20, 20, 12));
    check(ring.shape == Particle::kRing && ring.colour.blue == 1 && !ring.rests, "a stone that falls into water is gone, and a ring opens there");
    check(falls(stone(20, 20, 12)).shape == Particle::kGrain, "beside it, it stays what it is");
    Particle leaf = stone(-20, 20, 12);
    leaf.shape = Particle::kLeaf;
    leaf.bounce = 0;
    check(falls(leaf).shape == Particle::kLeaf, "a leaf floats");
}

void test_waiting() {
    Particles all;
    Particle one = stone(20, 20, 30), other = one;
    other.waits = false;
    all.add(one);
    all.add(other);
    for (int i = 0; i < 5; i++) all.step(kGround, {}, true);
    check(all.all()[0].age == 0 && all.all()[0].z == 30, "while the game waits, so does everything in the air");
    check(all.all()[1].age == 5 && all.all()[1].z < 30, "but not what appeared since then");
}

void test_embers() {
    Lamps lamps;
    Lamp cold;
    cold.reach = 90;
    cold.colour = {1, 1, 1};
    lamps.begin(true);
    lamps.add(1, cold, 1);
    lamps.choose();
    Dice dice;
    Particles all;
    for (int i = 0; i < 400; i++) rise_embers(lamps, 1, dice, all);
    check(all.all().empty(), "a lamp without a flame has no embers");
    Lamp flame = cold;
    flame.flame = true;
    flame.x = 50;
    lamps.begin(true);
    lamps.add(2, flame, 1);
    lamps.choose();
    for (int i = 0; i < 400; i++) rise_embers(lamps, 1, dice, all);
    const auto is_near = [](const Particle& ember) { return std::fabs(ember.x - 50) < 5 && ember.light == Particle::kShines; };
    check(all.all().size() > 10 && all.all().size() < 40 && std::all_of(all.all().begin(), all.all().end(), is_near), "from a flame they rise now and then");
}

void test_bands() {
    Bands bands;
    std::vector<ParticleDrawing::Piece> pieces;
    const Particle one = stone(0, 0, 0), other = stone(0, 0, 10);
    Band& band = bands.find(7, {});
    band.life = 6;
    band.begin(one, other);
    for (int i = 0; i < 5; i++) band.go_on(one, other, 3);
    bands.step(1);
    bands.cut(0, pieces);
    check(!pieces.empty(), "a band is made of pieces");
    check(std::all_of(pieces.begin(), pieces.end(), [](const ParticleDrawing::Piece& piece) { return piece.points[0].strength >= 0 && piece.points[0].strength <= 1; }),
          "none is brighter than it may be");
    check(&bands.find(7, {}) == &band, "it belongs to its instance");
    pieces.clear();
    bands.step(9);
    bands.step(1);
    bands.cut(0, pieces);
    check(pieces.empty(), "it is gone after its life");
}

}  // namespace

}  // namespace beyond

int main() {
    beyond::test_falling();
    beyond::test_walls();
    beyond::test_sky();
    beyond::test_life();
    beyond::test_water();
    beyond::test_waiting();
    beyond::test_embers();
    beyond::test_bands();
    return beyond::result();
}
