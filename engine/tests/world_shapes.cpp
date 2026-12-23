// Asks our boxes and shapes what GameMaker's player was asked, two million times, and compares the answers.
// test_world_shapes REFERENCE, with the folder that docs/TESTS.md describes. Without it there is little to do.
//
// The questions come from ProbeCollide, ProbeMasks, ProbeEdge and ProbeVarsTwo in scripts/tests/probe.gml.
#include "world/shapes.h"
#include "core/random.h"
#include "tests/recordings.h"

#include <cmath>
#include <iterator>
#include <sstream>

using namespace beyond;

namespace {

// The shapes of the game's sprites by number and by name.
struct Sprites {
    Game game;
    std::vector<CollisionShape> shapes;

    int number(const std::string& name) const {
        for (size_t i = 0; i < game.sprites.size(); i++) {
            if (game.sprites[i].name == name) return static_cast<int>(i);
        }
        std::printf("the game has no sprite %s\n", name.c_str());
        std::exit(2);
    }
    const CollisionShape* shape(int number) const { return &shapes.at(static_cast<size_t>(number)); }
    const CollisionShape* shape(const std::string& name) const { return shape(number(name)); }
};

void place(Body& body, double x, double y) {
    body.x = single_of(x);
    body.y = single_of(y);
    if (body.shape) body.box = box_of(*body.shape, body.x, body.y, body.xscale, body.yscale, body.angle);
    else body.box = {body.x, body.y, body.x, body.y};
}

Body placed(Body body, double x, double y) {
    place(body, x, y);
    return body;
}

bool same(const Box& a, const Box& b) {
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

std::string shown(const Box& box) {
    char text[100];
    std::snprintf(text, sizeof text, "%.9g %.9g %.9g %.9g", double(box.left), double(box.top), double(box.right),
                  double(box.bottom));
    return text;
}

std::string shown(const Body& body) {
    char text[200];
    std::snprintf(text, sizeof text, "picture %d, scale %g %g, angle %g, at %.9g %.9g, box ", body.picture,
                  double(body.xscale), double(body.yscale), double(body.angle), double(body.x), double(body.y));
    return text + shown(body.box);
}

double next_number(std::istream& words) {
    std::string hex;
    words >> hex;
    return from_hex(hex);
}

// `SPRITE PICTURE SCALE_X SCALE_Y ANGLE X Y`
Body read_body(std::istream& words, const Sprites& sprites, int& sprite) {
    Body body;
    words >> sprite >> body.picture;
    body.shape = sprites.shape(sprite);
    body.xscale = single_of(next_number(words));
    body.yscale = single_of(next_number(words));
    body.angle = single_of(next_number(words));
    const double x = next_number(words), y = next_number(words);
    place(body, x, y);
    return body;
}

// Two bodies near each other, then shapes around the first one.
void test_collide(const std::string& cases, const Sprites& sprites, Score& score) {
    for (const char* name : {"collide", "collidemask", "collidenear", "collidemasknear", "collidemix", "collidemaskmix"}) {
        int number = 0;
        for (const std::string& line : read_text(cases + "probe/" + name + "/expected/out.txt", score)) {
            number++;
            std::istringstream words(line);
            Body bodies[2];
            int kinds[2];
            for (int i = 0; i < 2; i++) {
                bodies[i] = read_body(words, sprites, kinds[i]);
                Box box;
                for (float* side : {&box.left, &box.top, &box.right, &box.bottom}) *side = single_of(next_number(words));
                score.check("box", same(box, bodies[i].box), [&] {
                    return std::string(name) + " " + std::to_string(number) + ", sprite " + std::to_string(kinds[i]) + ", " +
                           shown(bodies[i]) + ", GameMaker " + shown(box);
                });
            }
            const Body &a = bodies[0], &b = bodies[1];
            double shape[5];
            for (double& value : shape) value = next_number(words);
            const float x1 = single_of(shape[0]), y1 = single_of(shape[1]), x2 = single_of(shape[2]), y2 = single_of(shape[3]);
            const float r = single_of(shape[4]);
            std::string bits;
            words >> bits;

            const auto where = [&] {
                char text[200];
                std::snprintf(text, sizeof text, "%s %d, shape %.17g %.17g %.17g %.17g, radius %.17g, sprite %d, ", name, number,
                              shape[0], shape[1], shape[2], shape[3], shape[4], kinds[0]);
                return text + shown(a) + ", other sprite " + std::to_string(kinds[1]) + ", " + shown(b);
            };
            size_t at = 0;
            const auto check = [&](const char* question, bool ours) {
                const bool theirs = bits.at(at++) == '1';
                score.check(question, ours == theirs, [&] { return where() + ", GameMaker " + (theirs ? "yes" : "no"); });
            };
            check("body with body", meet(a, b));
            check("body with body", meet(placed(a, double(a.x) + 0.4, double(a.y) - 0.3), b));
            check("body with body", meet(b, a));
            check("body with body", meet(placed(b, double(b.x) - 1, double(b.y) + 1), a));
            check("point", holds_point(a, x1, y1, false));
            check("point, precise", holds_point(a, x1, y1, true));
            check("point, precise", holds_point(a, x1, y1, true));  // position_meeting
            check("point, precise", holds_point(a, x1, y1, true));  // instance_position
            check("rectangle", holds_rectangle(a, x1, y1, x2, y2, false));
            check("rectangle, precise", holds_rectangle(a, x1, y1, x2, y2, true));
            check("circle", holds_ellipse(a, x1 - r, y1 - r, x1 + r, y1 + r, false));
            check("circle, precise", holds_ellipse(a, x1 - r, y1 - r, x1 + r, y1 + r, true));
            check("line", holds_line(a, x1, y1, x2, y2, false));
            check("line, precise", holds_line(a, x1, y1, x2, y2, true));
            check("ellipse", holds_ellipse(a, x1, y1, x2, y2, false));
            check("ellipse, precise", holds_ellipse(a, x1, y1, x2, y2, true));

            const auto check_distance = [&](const char* question, double ours) {
                const double theirs = next_number(words);
                score.check(question, ours == theirs, [&] {
                    return where() + ", GameMaker " + Item(theirs).shown() + ", ours " + Item(ours).shown();
                });
            };
            check_distance("distance to a body", double(distance(a.box, b.box)));
            check_distance("distance to a body", double(distance(b.box, a.box)));
            check_distance("distance to a point", distance(a.box, shape[0], shape[1]));
        }
    }
}

// Every pixel around a body, asked with small shapes.
void test_masks(const std::string& cases, const Sprites& sprites, Score& score) {
    Body block;
    block.shape = sprites.shape("sSwitchBlock");
    block.xscale = block.yscale = 0.0625f;

    for (const std::string& line : read_text(cases + "probe/masks/expected/out.txt", score)) {
        std::istringstream words(line);
        int sprite, first_x, first_y, columns, rows;
        const Body body = read_body(words, sprites, sprite);
        std::string question, bits;
        words >> first_x >> first_y >> columns >> rows >> question >> bits;
        const auto ask = [&](int left, int top) {
            const double x = left, y = top;
            const auto point = [&](double shift) { return holds_point(body, single_of(x + shift), single_of(y + shift), true); };
            const auto rectangle = [&](double from, double to) {
                return holds_rectangle(body, single_of(x + from), single_of(y + from), single_of(x + to), single_of(y + to),
                                       true);
            };
            const auto circle = [&](double r) {
                return holds_ellipse(body, single_of(x - r), single_of(y - r), single_of(x + r), single_of(y + r), true);
            };
            if (question == "point0") return point(0);
            if (question == "point1") return point(0.3);
            if (question == "point2") return point(0.5);
            if (question == "point3") return point(0.8);
            if (question == "rect0") return rectangle(0, 1);
            if (question == "rect1") return rectangle(0.2, 0.7);
            if (question == "circle") return circle(1);
            if (question == "body0") return meet(placed(block, x, y), body);
            return meet(placed(block, x + 0.4, y + 0.6), body);  // body1
        };
        for (int i = 0; i < columns * rows; i++) {
            const int x = first_x + i % columns, y = first_y + i / columns;
            const bool ours = ask(x, y), theirs = bits.at(static_cast<size_t>(i)) == '1';
            score.check("pixels", ours == theirs, [&] {
                return question + " at " + std::to_string(x) + " " + std::to_string(y) + ", sprite " + std::to_string(sprite) +
                       ", " + shown(body) + ", GameMaker " + (theirs ? "yes" : "no");
            });
        }
    }
}

// Bodies that come closer to a wall in steps of a sixteenth.
void test_edge(const std::string& cases, const Sprites& sprites, Score& score) {
    Recording edge(cases + "probe/edge/expected/out.txt", score, "edge of a wall");
    Body wall;
    wall.shape = sprites.shape("sWallMask");
    wall.xscale = 3;
    wall.yscale = 7;
    place(wall, 9128, 9064);
    const std::string names[] = {"sEnemy_Soldier_Advanced_Left", "sEnemy_Soldier_Advanced_Right", "sEnemy_Soldier_Advanced_Up",
                                 "sEnemy_Soldier_Advanced_Down", "sEnemy_SnapDragon_Down", "sBomb", "sWallMask"};
    for (const std::string& name : names) {
        Body who;
        who.shape = sprites.shape(name);
        const CollisionShape& shape = *who.shape;
        for (int picture = 0; picture < 4; picture++) {
            who.picture = picture;
            for (int half = 0; half < 2; half++) {
                std::string left, top;  // As recorded: the answers of place_meeting and instance_place_list for each step
                for (int j = -16; j <= 16; j++) {
                    const double step = j / 16.0, aside = half * 0.5;
                    const double x = 9152 + (shape.origin_x - shape.left) + step, y = 9120 + (shape.origin_y - shape.top) + step;
                    left += meet(placed(who, x, 9116 + aside), wall) ? "11 " : "00 ";
                    top += meet(placed(who, 9140 + aside, y), wall) ? "11 " : "00 ";
                }
                const std::string which = " " + std::to_string(picture) + " " + std::to_string(half);
                edge.check(name + " left" + which, {left});
                edge.check(name + " top" + which, {top});
            }
        }
    }
}

// Bodies without a sprite or with a tiny mask.
void test_small(const std::string& cases, const Sprites& sprites, Score& score) {
    Recording none(cases + "probe/v5/expected/out.txt", score, "no sprite");
    Body bomb, nothing;
    bomb.shape = sprites.shape("sBomb");
    place(bomb, 100, 50);
    place(nothing, 10, 20);
    none.check("no sprite meets",
               {meet(placed(nothing, 100, 50), bomb), distance(nothing.box, bomb.box), distance(nothing.box, 90, 40)});
    none.check("meets no sprite", {meet(placed(bomb, 10, 20), nothing), distance(bomb.box, nothing.box),
                                   holds_point(bomb, 100, 50, false), holds_point(bomb, 100, 50, false)});
    score.check("no sprite", !holds_point(nothing, 10, 20, false) && !holds_rectangle(nothing, 0, 0, 90, 90, false) &&
                                 !holds_ellipse(nothing, 0, 0, 90, 90, false) && !holds_line(nothing, 10, 0, 10, 90, false),
                [] { return std::string("something touches it"); });

    Recording small(cases + "probe/v6/expected/out.txt", score, "no sprite");
    Body speck;
    speck.shape = sprites.shape("sEmptyMask");
    place(speck, 10, 20);
    small.check("small mask", {speck.box.left, speck.box.top, speck.box.right, speck.box.bottom});
    place(nothing, 83.6, 47);
    for (int i = 0; i < 12; i++) {
        place(bomb, 100 + i * 0.7, 50.3);
        const double x = double(bomb.x) + i * 9.1, y = double(bomb.y) - i * 4.7;
        small.check("distance " + std::to_string(i), {distance(nothing.box, bomb.box), distance(nothing.box, x, y),
                                                      distance(nothing.box, double(nothing.x), double(nothing.y)), 0});
    }
}

// Numbers that only a broken script gives must not crash or hang us, whatever the answer is.
void test_nonsense() {
    const float inf = HUGE_VALF, nan = NAN;
    const float positions[] = {0, -3.25f, 0.5f, 7, 0x1p24f, -1e9f, 1e30f, inf, -inf, nan};
    const float scales[] = {1, -1, 0.3f, 0, 1e-30f, inf, -inf, nan};
    const float angles[] = {0, 45, 0.00001f, -1e10f, inf, nan};
    const uint8_t masks[] = {0x18, 0x3C, 0xFF, 0x00, 0x81, 0x7E};
    CollisionShape shape;
    shape.left = -2;
    shape.right = 5;
    shape.bottom = 2;
    shape.masks = masks;
    shape.mask_count = 2;
    Random random(1);
    const auto pick = [&](const auto& list) { return list[random.draw() % std::size(list)]; };
    const auto random_body = [&] {
        Body body;
        body.shape = &shape;
        body.picture = static_cast<int>(random.draw());
        body.xscale = pick(scales);
        body.yscale = pick(scales);
        body.angle = pick(angles);
        place(body, double(pick(positions)), double(pick(positions)));
        return body;
    };
    for (int i = 0; i < 300000; i++) {
        const Body a = random_body(), b = random_body();
        const float x1 = pick(positions), y1 = pick(positions), x2 = pick(positions), y2 = pick(positions);
        const bool precise = i % 2 == 0;
        meet_closely(a, b);
        holds_point(a, x1, y1, precise);
        holds_rectangle(a, x1, y1, x2, y2, precise);
        holds_ellipse(a, x1, y1, x2, y2, precise);
        holds_line(a, x1, y1, x2, y2, precise);
    }
}

}  // namespace

int main(int count, char** arguments) {
    test_nonsense();
    const std::string cases = cases_of(count, arguments);
    if (cases.empty()) return 0;
    Sprites sprites;
    std::string error;
    if (!load_game(cases + "../game/oracle.droid", sprites.game, error)) {
        std::printf("%s\n", error.c_str());
        return 2;
    }
    for (const Game::Sprite& sprite : sprites.game.sprites) sprites.shapes.push_back(shape_of(sprite));
    Score score;
    test_collide(cases, sprites, score);
    test_masks(cases, sprites, score);
    test_edge(cases, sprites, score);
    test_small(cases, sprites, score);
    return score.report() ? 1 : 0;
}
