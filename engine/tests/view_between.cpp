// Pictures between two steps of the game (view/between.h): whatever moves is on its way from where it was to where it is, never beyond that, and what jumps does
// not glide. That goes for the player, enemies, shots, the camera, lights and effects, and for what is written beside them (view/signs.h). No game, no window.
#include "view/between.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "tests/draw_context.h"
#include "tests/system_checks.h"
#include "view/shown_before.h"
#include "view/signs.h"

using namespace beyond;

namespace {

constexpr int kSheet = 64;  // pixels of the picture with all drawings
constexpr float kEarly[] = {0.75f, 0.5f, 0.25f, 0.95f, 0.05f};

bool is_same(double a, double b) { return std::fabs(a - b) < 1e-4; }

// Which picture of the sheet the game draws, and how far beside the place of its thing
struct Drawn {
    int picture = 0;
    double across = -8, down = -14;
};

// One step of the game after the other
struct Rooms {
    explicit Rooms(Graphics& all) : graphics(all) {
        link.hero = true;
        shot.flies = true;
        chain.strung = true;
        held.held = true;
        pot.weighs = 1;
        plate.kind = ThingType::kPainted;
        sheet = graphics.add_texture({kSheet, kSheet, std::vector<uint8_t>(static_cast<size_t>(kSheet * kSheet) * 4, 255)});
        camera.aim(1);
    }

    // The game has something here.
    void put(const ThingType& type, int instance, double x, double y, const Drawn& drawn = {}, double z = 0) {
        Stand& stand = stands.emplace_back();
        stand.type = &type;
        stand.object = stand.instance = instance;
        stand.x = stand.middle = x;
        stand.y = y;
        stand.level = kLevelUpper;
        stand.spot.y = stand.spot.foot = stand.spot.order = y;
        stand.spot.z = z;
        graphics.begin_recording();
        Vertex* const corner = graphics.quads(1, sheet);
        for (int i = 0; i < 4; i++) {
            const float right = i == 1 || i == 2 ? 16.0f : 0.0f, below = i > 1 ? 16.0f : 0.0f;
            corner[i] = {static_cast<float>(x + drawn.across) + right, static_cast<float>(y + drawn.down) + below, 0xffffffff, (static_cast<float>(drawn.picture) * 16 + right) / kSheet,
                         below / kSheet};
        }
        stand.drawing = graphics.end_recording();
    }

    // All that was put is what this step has. Then the pictures between it and the last one are looked at.
    template <class Look>
    void step(int passed, Look&& look) {
        Between::number(stands);
        travelled = between.learn(stands, camera, stage, passed);
        const std::vector<Stand> newest = stands;
        const TiltedCamera there = camera;
        for (const float early : kEarly) {
            between.look_back(early, stands, camera);
            look(static_cast<double>(early), newest);
        }
        between.look_back(0, stands, camera);
        bool is_back = camera.x == there.x && camera.y == there.y && camera.rim() == there.rim();
        for (size_t i = 0; i < stands.size(); i++) {
            const Spot &a = stands[i].spot, &b = newest[i].spot;
            is_back = is_back && a.y == b.y && a.z == b.z && a.aside == b.aside && a.foot == b.foot;
            const Stand::Touch &is = stands[i].touch, &was = newest[i].touch;
            is_back = is_back && is.y == was.y && is.air == was.air && is.to_come == 0 && is.parted == was.parted && stands[i].in_hands == newest[i].in_hands;
        }
        check(is_back, "after that everything is where the game has it");
        stands.clear();
        graphics.release_recordings();
    }
    void step(int passed = 1) {
        step(passed, [](double, const std::vector<Stand>&) {});
    }
    // So far one of them is from its newest place.
    struct Far {
        double across, down, up;
    };
    Far far(size_t which, const std::vector<Stand>& newest) const {
        const Spot &a = stands[which].spot, &b = newest[which].spot;
        return {a.aside - b.aside, a.y - b.y, a.z - b.z};
    }
    void expect(size_t which, const std::vector<Stand>& newest, const Far& wanted, const std::string& what) const {
        const Far is = far(which, newest);
        const bool good = is_same(is.across, wanted.across) && is_same(is.down, wanted.down) && is_same(is.up, wanted.up);
        check(good, what + ": " + std::to_string(is.across) + ", " + std::to_string(is.down) + ", " + std::to_string(is.up));
    }

    Graphics& graphics;
    int sheet = 0;
    ThingType link, enemy, shot, chain, plate, held, pot;
    std::vector<Stand> stands;
    TiltedCamera camera;
    Stage stage;
    Between between{graphics};
    bool travelled = false;  // Did the camera come from where it was?
};

void glide(Graphics& graphics) {
    Rooms rooms(graphics);
    rooms.camera.x = 100;
    rooms.put(rooms.link, 1, 50, 80);
    rooms.put(rooms.enemy, 2, 90, 60);
    rooms.put(rooms.shot, 3, 120, 70);
    rooms.put(rooms.chain, 4, 30, 30);
    rooms.put(rooms.chain, 4, 34, 30);
    rooms.put(rooms.plate, 5, 10, 10);
    rooms.put(rooms.held, 1, 50, 80, {2, -3, -9});
    rooms.step(1, [&](double, const std::vector<Stand>& newest) {
        for (size_t i = 0; i < newest.size(); i++) rooms.expect(i, newest, {0, 0, 0}, "there was no step before the first one");
        check(rooms.camera.x == 100, "nor for the camera");
    });
    // The next one: Link walks and sees another drawing of himself, the enemy jumps with the same one, and the chain has got one more link. He takes up his shield,
    // and what hangs at his belt hangs a pixel lower.
    rooms.camera.x = 105.4;
    rooms.camera.y = 2;
    rooms.put(rooms.enemy, 2, 90, 61, {0, -8, -20});
    rooms.stands.back().touch.air = 6;
    rooms.stands.back().touch.parted = 0.5;  // his shadows are not so fast (leaps.h)
    rooms.put(rooms.link, 1, 51.25, 79.5, {1, -9, -15});
    rooms.put(rooms.shot, 3, 129.4, 70, {}, 3);
    rooms.put(rooms.chain, 4, 31, 30);
    rooms.put(rooms.chain, 4, 36, 33);
    rooms.put(rooms.chain, 4, 40, 34);
    rooms.put(rooms.plate, 5, 12, 10);
    rooms.put(rooms.held, 1, 51.25, 79.5, {3, -9, -12});
    rooms.put(rooms.held, 1, 51.25, 79.5, {2, -3, -8});
    rooms.step(1, [&](double early, const std::vector<Stand>& newest) {
        rooms.expect(0, newest, {0, -early, -6 * early}, "an enemy who jumps");
        const Stand::Touch& touch = rooms.stands[0].touch;
        check(is_same(touch.air - touch.to_come, 6 - 6 * early) && is_same(touch.parted, 0.5 - 0.5 * early), "and as high above the floor as for his shadows");
        rooms.expect(1, newest, {-1.25 * early, 0.5 * early, 0}, "the player, whatever he looks like");
        rooms.expect(2, newest, {-9.4 * early, 0, -3 * early}, "an arrow");
        rooms.expect(3, newest, {-early, 0, 0}, "the first piece of a chain");
        rooms.expect(4, newest, {-2 * early, -3 * early, 0}, "the second one");
        rooms.expect(5, newest, {0, 0, 0}, "a new one is there at once");
        rooms.expect(6, newest, {0, 0, 0}, "what is painted on the floor does not move");
        rooms.expect(7, newest, {-1.25 * early, 0.5 * early, 0}, "his shield");
        rooms.expect(8, newest, {-1.25 * early, 0.5 * early, 0}, "what hangs at his belt");
        check(is_same(rooms.camera.x, 105.4 - 5.4 * early) && is_same(rooms.camera.y, 2 - 2 * early), "the camera");
        const Between::Way& left = rooms.between.left_for_player();
        check(is_same(left.across, 1.25 * early) && is_same(left.down, -0.5 * early), "so far the player still has to go");
    });
    // A slow device takes two steps for a picture. Then one of them is half of the way.
    rooms.camera.x = 115.4;
    rooms.put(rooms.link, 1, 54.25, 81.5);
    rooms.step(2, [&](double early, const std::vector<Stand>& newest) {
        rooms.expect(0, newest, {-1.5 * early, -early, 0}, "the last of two steps");
        check(is_same(rooms.camera.x, 115.4 - 5 * early), "and that of the camera");
    });
}

void jump(Graphics& graphics) {
    Rooms rooms(graphics);
    const auto all = [&](double x) {
        rooms.put(rooms.link, 1, x, 80);
        rooms.put(rooms.enemy, 2, 90, 60);
        rooms.put(rooms.enemy, 3, 20, 60);
        rooms.put(rooms.enemy, 4, 40, 60);
    };
    const auto stay = [&](const std::string& what) {
        rooms.step(1, [&](double, const std::vector<Stand>& newest) {
            for (size_t i = 0; i < newest.size(); i++) rooms.expect(i, newest, {0, 0, 0}, what);
        });
    };
    all(50);
    rooms.step();
    all(50 + 16);
    stay("somebody who is put somewhere else, even if that is close");
    all(200);
    stay("and further away");
    // Another one with the number of the last one, one who is on the other floor now, one who is gone, and somebody who came
    rooms.put(rooms.link, 1, 201, 80);
    rooms.put(rooms.shot, 2, 91, 60);
    rooms.put(rooms.enemy, 3, 21, 60);
    rooms.stands.back().level = kLevelLower;
    rooms.put(rooms.enemy, 6, 41, 60);
    rooms.step(1, [&](double early, const std::vector<Stand>& newest) {
        rooms.expect(0, newest, {-early, 0, 0}, "whoever only goes on glides again");
        rooms.expect(1, newest, {0, 0, 0}, "something else with the same number");
        rooms.expect(2, newest, {0, 0, 0}, "the way to another floor");
        rooms.expect(3, newest, {0, 0, 0}, "somebody new");
    });
    // A wider drawing begins further on the left, but he stands where he stood.
    rooms.put(rooms.link, 1, 201, 80, {2, -14, -18});
    stay("another drawing with another middle");
    // The camera, and what goes with it (HdView::end)
    const auto look_at = [&](double camera, double x, bool travels, const std::string& what) {
        const double way = camera - rooms.camera.x;
        rooms.camera.x = camera;
        rooms.put(rooms.link, 1, x, 80);
        rooms.step(1, [&](double early, const std::vector<Stand>&) { check(is_same(rooms.camera.x, camera - (travels ? way * early : 0)), what); });
        check(rooms.travelled == travels, what + ", and what is written there");
    };
    look_at(9, 210, true, "the camera goes with him");
    look_at(20, 120, false, "but not where he is put somewhere else, even if that is close for the camera");
    look_at(20, 121, true, "it goes on from there");
    look_at(50, 122, false, "nor does it go half of a room in a step");
    rooms.camera.x = 59;
    rooms.step(1, [&](double, const std::vector<Stand>&) { check(rooms.camera.x == 59 && !rooms.travelled, "nor where he is gone"); });
    rooms.camera.x = 64;
    rooms.step(1, [&](double early, const std::vector<Stand>&) { check(is_same(rooms.camera.x, 64 - 5 * early), "it can travel without him"); });
    // Another room without a camera that travels: the view forgets the last step.
    rooms.between.clear();
    rooms.camera.x += 9;
    rooms.put(rooms.link, 1, 123, 80);
    rooms.step(1, [&](double, const std::vector<Stand>& newest) {
        rooms.expect(0, newest, {0, 0, 0}, "nobody comes from the last room");
        check(rooms.camera.x == 73 && !rooms.travelled, "and the camera stands");
    });
}

// Two heroes in one picture, who change places in the order from one step to the next
void walk_together(Graphics& graphics) {
    Rooms rooms(graphics);
    const auto put_hero = [&](int hero, double x, double y) {
        rooms.put(rooms.link, 10 + hero, x, y);
        rooms.stands.back().hero = static_cast<int8_t>(hero);
    };
    put_hero(0, 50, 80);
    put_hero(1, 120, 82);
    rooms.step();
    rooms.camera.x += 2;
    put_hero(1, 121.5, 82);
    put_hero(0, 50, 83);
    rooms.step(1, [&](double early, const std::vector<Stand>& newest) {
        rooms.expect(0, newest, {-1.5 * early, 0, 0}, "the second one");
        rooms.expect(1, newest, {0, -3 * early, 0}, "and the first one");
        const Between::Way &first = rooms.between.left_for_player(0), &second = rooms.between.left_for_player(1);
        check(is_same(first.down, 3 * early) && is_same(first.across, 0) && is_same(second.across, 1.5 * early) && is_same(second.down, 0), "each of them has his own way before him");
    });
    check(rooms.travelled, "the camera goes with both");
    put_hero(0, 50, 86);
    rooms.step();
    check(!rooms.travelled, "but not where one of them is gone");
}

// What the player heaves up comes higher over its place on the floor, from behind him to over his head, and so fast that anything else would have jumped. Its
// shadow stays below it.
void rise(Graphics& graphics) {
    Rooms rooms(graphics);
    const auto lift = [&](double x, double y, double air, int level) {
        rooms.put(rooms.link, 1, 50, 80);
        rooms.put(rooms.pot, 2, x, 70);
        Stand& pot = rooms.stands.back();
        pot.borne = true;
        pot.level = level;
        pot.spot.y = y;
        pot.spot.foot = pot.touch.y = 70 + air;
        pot.touch.air = air;
        pot.in_hands = air / 18;
    };
    lift(50, 74, 3, kLevelUpper);
    rooms.step();
    lift(52, 80, 18, kLevelAboveUpper);
    rooms.step(1, [&](double early, const std::vector<Stand>& newest) {
        rooms.expect(1, newest, {-2 * early, -6 * early, 0}, "its place on the floor");
        const Stand &now = rooms.stands[1], &there = newest[1];
        check(is_same(now.spot.foot, there.spot.foot - 15 * early) && is_same(now.touch.air, 18 - 15 * early), "and how high it is over that");
        check(is_same(now.touch.y - now.touch.air, there.touch.y - there.touch.air), "its shadow lies there");
        check(is_same(now.in_hands, 1 - 15.0 / 18 * early), "and it comes into his hands on the way");
    });
    lift(82, 80, 18, kLevelAboveUpper);
    rooms.step(1, [&](double, const std::vector<Stand>& newest) { rooms.expect(1, newest, {0, 0, 0}, "but it does not glide through half of the room"); });
}

void shine(Graphics& graphics) {
    Rooms rooms(graphics);
    const auto show = [&](float x, bool other) {
        rooms.stage.clear();
        rooms.stage.spot.at = {x, 40, 8};
        Glow glow;
        glow.at = {x, 40, 0};
        rooms.stage.glows.push_back(glow);
        glow.shape = other ? Glow::kRing : Glow::kPool;
        glow.at.y = x;
        rooms.stage.glows.push_back(glow);
        Particle spark;
        spark.x = x, spark.z = x;
        rooms.stage.sparks.assign(1, spark);
    };
    show(10, false);
    rooms.step();
    show(14, true);
    rooms.step(1, [&](double early, const std::vector<Stand>&) {
        const Stage& stage = rooms.between.stage();
        const double x = 14 - 4 * early;
        check(is_same(static_cast<double>(stage.spot.at.x), x) && is_same(static_cast<double>(stage.glows[0].at.x), x) && is_same(static_cast<double>(stage.sparks[0].z), x),
              "the light of a moment goes with whom it belongs to");
        check(stage.glows[1].at.x == 14 && stage.glows[1].at.y == 14, "but not from another one");
    });
    show(80, true);
    rooms.step(1, [&](double, const std::vector<Stand>&) {
        const Stage& stage = rooms.between.stage();
        check(stage.spot.at.x == 80 && stage.glows[0].at.x == 80 && stage.sparks[0].x == 80, "nor over half a room");
    });
}

void fly() {
    ShownBefore shown;
    std::vector<Particle> particles;
    std::vector<ParticleDrawing::Piece> pieces;
    const auto add = [&](int whose, float x) {
        Particle particle;
        particle.x = x;
        particles.push_back(particle);
        ParticleDrawing::Piece piece;
        for (int i = 0; i < 4; i++) piece.points[i].x = x + static_cast<float>(i);
        pieces.push_back(piece);
        shown.belongs(whose, particles, pieces);
    };
    const auto next = [&](int passed) {
        shown.learn(particles, pieces, passed);
        std::vector<double> at;
        for (size_t i = 0; i < particles.size(); i++) {
            const double one = static_cast<double>(particles[i].before(0.5f).x), other = static_cast<double>(shown.before(pieces[i], i, 0.5f).points[0].x);
            check(is_same(one, other), "a light and a piece of a trail take the same way");
            at.push_back(one);
        }
        particles.clear();
        pieces.clear();
        shown.begin();
        return at;
    };
    add(1, 10), add(1, 20), add(2, 50), add(ShownBefore::kNobody, 70);
    std::vector<double> at = next(1);
    check(is_same(at[0], 10) && is_same(at[3], 70), "what is new does not move");
    add(2, 54), add(1, 11), add(1, 22), add(ShownBefore::kNobody, 71);
    at = next(1);
    check(is_same(at[0], 52) && is_same(at[1], 10.5) && is_same(at[2], 21) && is_same(at[3], 71), "each one comes from where it was, and what is of nobody from nowhere");
    add(2, 62), add(1, 90);
    at = next(2);
    check(is_same(at[0], 60) && is_same(at[1], 90), "after two steps, and one that has jumped");
}

// What is written beside something: always on whole pixels of the window, and never more than half of one beside its way.
void write() {
    constexpr double kPixel = 2160.0 / 224;  // a window with 4K
    Signs signs;
    const auto is = [](const Graphics::Shift& shift, int across, int down) { return shift.across == across && shift.down == down; };
    signs.begin(1, kPixel);
    check(is(signs.add(7, 0, {100, 50, 40, 20}, 0.5f), 0, 0), "a new sign is where it is");
    double left = 100, top = 50;
    for (int i = 0; i < 40; i++) {
        const double across = 11.3 - 0.7 * i, down = -6.2 + 0.4 * i;
        left += across, top += down;
        signs.begin(1, kPixel);
        const Graphics::Shift first = signs.add(7, 0, {left, top, 40, 20}, 0.5f);
        signs.add(7, 1, {left, top, 40, 20}, 0.5f);
        for (const float early : {0.75f, 0.5f, 0.25f, 0.0f}) {
            const Graphics::Shift shift = signs.look_back(early)[0];
            const double x = std::nearbyint(left) + shift.across - (left - across * static_cast<double>(early)), y = std::nearbyint(top) + shift.down - (top - down * static_cast<double>(early));
            check(std::fabs(x) <= 0.5 && std::fabs(y) <= 0.5, "a sign glides with what it belongs to");
            if (early == 0.5f) check(is(shift, first.across, first.down), "in the first picture of a step as in any other");
            if (early == 0) check(is(shift, 0, 0), "and comes to where it is");
        }
        if (i == 0) check(is(signs.look_back(0.5f)[1], 0, 0) && !is(signs.look_back(0.5f)[0], 0, 0), "another one of the same is something else");
    }
    signs.begin(1, kPixel);
    check(is(signs.add(7, 0, {left - 30, top, 100, 20}, 0.5f), 0, 0), "a longer word grows to both sides and does not move");
    signs.begin(1, kPixel);
    check(is(signs.add(7, 0, {left + 170, top, 100, 20}, 0.5f), 0, 0), "what is put somewhere else does not glide");
    signs.begin(1, kPixel / 2);
    check(is(signs.add(7, 0, {left + 171, top, 100, 20}, 0.5f), 0, 0), "nor what is in another window");
    signs.begin(2, kPixel / 2);
    check(is(signs.add(7, 0, {left + 191, top, 100, 20}, 0.5f), -5, 0), "after two steps it is half of the way for each");
    signs.clear();
    signs.begin(1, kPixel / 2);
    check(is(signs.add(7, 0, {left + 192, top, 100, 20}, 0.5f), 0, 0) && signs.look_back(0.5f).size() == 1, "and nothing comes from another room");
}

}  // namespace

int main() {
    if (!test::open_context(16, 16)) return 1;
    Graphics graphics;
    std::string error;
    if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
    graphics.set_window(16, 16);
    glide(graphics);
    jump(graphics);
    walk_together(graphics);
    rise(graphics);
    shine(graphics);
    fly();
    write();
    graphics.stop();
    test::close_context();
    return result();
}
