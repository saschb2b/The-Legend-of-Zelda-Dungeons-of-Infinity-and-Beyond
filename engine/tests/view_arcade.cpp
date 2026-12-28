// The small games on the screens of the arcade (view/arcade_scenes.h), the light that falls out of them (view/screen_light.h), its carpet
// (view/arcade_carpet.h), and the toys on its shelves (view/arcade_prizes.h).
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/arcade_carpet.h"
#include "view/arcade_prizes.h"
#include "view/arcade_scenes.h"
#include "view/drawn_again.h"
#include "view/forms.h"
#include "view/screen_light.h"
#include "view/solids.h"
#include "view/thing_shapes.h"
#include "view/things.h"

using namespace beyond;

namespace {

using Pieces = std::vector<ArcadeScenes::Piece>;
using Scene = ArcadeScenes::Scene;
constexpr double kMinute = 3600;
constexpr const char* kNames[] = {"the maze", "the run", "the swarm", "the tunnel", "the jungle", "the robots", "the cards", "the moth", "the dance", "the first race", "the second race", "the third race", "the fourth race", "the eggs"};
static_assert(std::size(kNames) == ArcadeScenes::kScenes);

Pieces at(int scene, double time) {
    Pieces pieces;
    ArcadeScenes::play(static_cast<Scene>(scene), time, pieces);
    return pieces;
}

const ArcadeScenes::Piece* find(const Pieces& pieces, ArcadeScenes::Actor who) {
    const auto found = std::find_if(pieces.begin(), pieces.end(), [&](const auto& piece) { return piece.who == who; });
    return found == pieces.end() ? nullptr : &*found;
}

// A number for all that is seen
double looks(const Pieces& pieces) {
    double sum = 0;
    for (const auto& piece : pieces) sum = sum * 0.9 + piece.x + piece.y * 3 + std::floor(piece.picture) + static_cast<int>(piece.who) + piece.colour % 1000;
    return sum;
}

// Calls `see` with the uppermost box at many places, or nullptr
template <typename See>
void look_at_boxes(const Pieces& pieces, double wide, double high, See&& see) {
    for (double y = 1; y < high; y += 3) {
        for (double x = 1; x < wide; x += 5) {
            const auto found = std::find_if(pieces.rbegin(), pieces.rend(), [&](const auto& piece) {
                return piece.who == ArcadeScenes::kBox && std::fabs(piece.x - x) <= piece.wide / 2 && std::fabs(piece.y - y) <= piece.high / 2;
            });
            see(found == pieces.rend() ? nullptr : &*found);
        }
    }
}

// Whether what lay there before shines through between the pieces from one side to the other
bool covers(const Pieces& pieces, double wide, double high) {
    bool is_full = true;
    look_at_boxes(pieces, wide, high, [&](const auto* box) { is_full = is_full && box; });
    return is_full;
}

// Nothing of what lay there before shines through, and nobody sees a screen on which nothing happens.
void test_pictures() {
    for (int scene = 0; scene < ArcadeScenes::kScenes; scene++) {
        const std::string name = kNames[scene];
        const Area place = ArcadeScenes::place(static_cast<Scene>(scene));
        bool is_full = true, is_near = true, moves = true;
        size_t most = 0;
        for (double time = 0; time < kMinute; time += 40) {
            const Pieces pieces = at(scene, time);
            for (const auto& piece : pieces) is_near = is_near && std::fabs(piece.x - place.width / 2.0) < place.width * 1.5 && std::fabs(piece.y - place.height / 2.0) < place.height * 1.2;
            is_full = is_full && covers(pieces, place.width, place.height);
            moves = moves && (looks(pieces) != looks(at(scene, time + 11)) || looks(pieces) != looks(at(scene, time + 23)));
            most = std::max(most, pieces.size());
        }
        check(is_full, name + " covers its whole screen");
        check(is_near, name + " has nothing far beside it");
        check(moves, name + " never stands still for long");
        check(most > 3 && most < 130, name + " has neither few nor too many pieces");
    }
}

// Each plays by its own rules.
void test_rules() {
    constexpr size_t kRows = 4;  // of the ground, which come first
    bool in_ways = true, jumps = true, hits = true;
    size_t many = 0, few = 100;
    for (double time = 0; time < kMinute; time++) {
        if (!ArcadeScenes::shows_name(ArcadeScenes::kMaze, time)) {
            const Pieces maze = at(ArcadeScenes::kMaze, time);
            const auto *aside = find(maze, ArcadeScenes::kLinkAside), *ahead = find(maze, ArcadeScenes::kLinkAhead);
            const auto* const link = aside ? aside : ahead;
            for (size_t i = kRows; link && i < maze.size() && maze[i].who == ArcadeScenes::kBox; i++) {
                in_ways = in_ways && !(std::fabs(link->x - maze[i].x) < maze[i].wide / 2 + 2 && std::fabs(link->y + 1 - maze[i].y) < maze[i].high / 2 + 2);
            }
            in_ways = in_ways && link;
        }
        if (!ArcadeScenes::shows_name(ArcadeScenes::kRun, time)) {
            const Pieces run = at(ArcadeScenes::kRun, time);
            const auto* const cucco = find(run, ArcadeScenes::kCucco);
            for (const auto& piece : run) {
                if (cucco && piece.who == ArcadeScenes::kBush) jumps = jumps && std::hypot(piece.x - cucco->x, piece.y - cucco->y) > 11;
            }
            jumps = jumps && cucco;
        }
        if (!ArcadeScenes::shows_name(ArcadeScenes::kSwarm, time)) {
            const Pieces swarm = at(ArcadeScenes::kSwarm, time);
            const size_t left = static_cast<size_t>(std::count_if(swarm.begin(), swarm.end(), [](const auto& piece) { return piece.who == ArcadeScenes::kOctorok; }));
            many = std::max(many, left);
            few = std::min(few, left);
            hits = hits && find(swarm, ArcadeScenes::kLinkAhead);
        }
    }
    check(in_ways, "Link never walks through a wall of the maze");
    check(jumps, "the cucco jumps over every bush");
    check(hits && many == 10 && few == 0, "no Octorok is left at the end, and then they come again");
}

// The light before a machine fits what one sees on it: its strongest colour is not the weakest there, nor the other way round.
void test_light() {
    const auto parts = [](const Colour& colour) { return std::array<double, 3>{static_cast<double>(colour.red), static_cast<double>(colour.green), static_cast<double>(colour.blue)}; };
    const auto strongest = [](const std::array<double, 3>& all) { return std::max_element(all.begin(), all.end()) - all.begin(); };
    const auto weakest = [](const std::array<double, 3>& all) { return std::min_element(all.begin(), all.end()) - all.begin(); };
    for (int number = 0; number < ArcadeScenes::kLights; number++) {
        const auto light = parts(ArcadeScenes::light(number, 0));
        const double most = light[static_cast<size_t>(strongest(light))];
        check(most > 0.7 && most <= 1, "light " + std::to_string(number) + " is neither dark nor dazzling");
        if (number >= ArcadeScenes::kScenes) continue;
        const Area place = ArcadeScenes::place(static_cast<Scene>(number));
        bool fits = true;
        for (double time = 0; time < kMinute; time += 90) {
            std::array<double, 3> seen = {};
            look_at_boxes(at(number, time), place.width, place.height, [&](const auto* box) {
                for (size_t i = 0; box && i < 3; i++) seen[i] += box->colour >> (16 - 8 * i) & 255;
            });
            const auto falls = parts(ArcadeScenes::light(number, time));
            fits = fits && strongest(falls) != weakest(seen) && strongest(seen) != weakest(falls);
        }
        check(fits, std::string("the light of ") + kNames[number] + " has the colour of what one sees");
    }
}

// It falls on whoever stands before a machine, and not on those beside or behind it.
void test_who_plays() {
    Form cabinet;
    cabinet.shape = ThingShape::kCabinet;
    Stand machine;
    machine.form = &cabinet;
    machine.screen = ArcadeScenes::kJungle;
    machine.left = 100;
    machine.spot.y = 200;
    ScreenLight light;
    light.update({machine}, 0, 0);
    const auto on = [&](double x, double y) {
        const Colour colour = light.on(x, y);
        return std::max({colour.red, colour.green, colour.blue});
    };
    const Colour plays = light.on(112, 206);
    check(on(112, 206) > 0.9f && plays.green > 2 * plays.red, "who plays stands in the light of the screen");
    check(on(106, 206) > 0.5f && on(118, 212) > 0.5f, "and a step beside it as well");
    check(on(112, 190) <= 0 && on(136, 206) <= 0 && on(112, 250) <= 0, "but nobody behind the machine, beside it or far away");
    light.update({machine}, 0, 1);
    check(on(112, 206) > 0.2f && on(112, 206) < 0.7f, "in a light room one sees less of it");
    machine.screen = -1;
    light.update({machine}, 0, 0);
    check(light.empty(), "a thing without a screen gives none");
}

// The game draws each of those in the back of the pub twice. That makes one body, and whatever else is at the same place keeps its own.
void test_twice() {
    Form cabinet, other;
    cabinet.shape = ThingShape::kCabinet;
    other.shape = ThingShape::kPokerCabinet;
    Stand machine;
    machine.instance = 1;
    machine.form = &cabinet;
    std::vector<Stand> stands(6, machine);
    stands[2].instance = 2;
    stands[3].form = &other;
    stands[4].shows = Stand::kLid;
    stands[5].form = nullptr;
    const auto is_again = [&](size_t i) { return is_drawn_again(stands, stands[i]); };
    check(!is_again(0) && is_again(1), "a machine that is drawn twice has one body");
    check(!is_again(2) && !is_again(3), "but another thing there and another part of it are drawn");
    check(!is_again(4) && !is_again(5), "and so are the lid of a chest and what has no body");
    stands[1].left = 24;
    check(!is_again(1), "and so is what stands beside it");
}

// The shaders are told where a screen is, and that is where the body has it.
void test_glass() {
    for (const ThingShape shape : {ThingShape::kCabinet, ThingShape::kPokerCabinet, ThingShape::kRacer, ThingShape::kDanceStage, ThingShape::kTelevision}) {
        const ScreenLight::Glass* const glass = ScreenLight::glass_of(shape);
        const std::string name = "the screen of machine " + std::to_string(static_cast<int>(shape));
        check(glass, name + " is known");
        if (!glass) continue;
        for (const int detail : {kCoarseShapes, kFineShapes}) {
            SolidPlace place;
            place.rows = 48;
            place.scene = ArcadeScenes::kMaze;
            ShapeFaces faces;
            add_shape(shape, place, detail, faces, place.scene);
            Vector least{1e9, 1e9, 1e9}, most{-1e9, -1e9, -1e9};
            for (const Corner& corner : faces.seen) {
                if ((corner.colour >> 24) != (static_cast<uint32_t>(Matter::kFire) | kRuns)) continue;
                least = {std::min<double>(least.x, corner.x), std::min<double>(least.y, corner.y), std::min<double>(least.z, corner.z)};
                most = {std::max<double>(most.x, corner.x), std::max<double>(most.y, corner.y), std::max<double>(most.z, corner.z)};
            }
            const Vector low = glass->middle - glass->half, high = glass->middle + glass->half;
            const double wrong = std::max({std::fabs(low.x - least.x), std::fabs(low.y - least.y), std::fabs(low.z - least.z),  //
                                           std::fabs(high.x - most.x), std::fabs(high.y - most.y), std::fabs(high.z - most.z)});
            check(wrong < 1.5, name + " is " + std::to_string(wrong) + " pixels beside its body");
        }
    }
}

// The dance: a print of a foot is at its place above just when she lands on the plate that it stands for.
void test_dance() {
    constexpr double kBeat = ArcadeScenes::kBeat, kMiddle = ArcadeScenes::kStageWide / 2.0;
    int arrive = 0, wrong = 0;
    for (int beat = 1; beat <= 64; beat++) {
        const Pieces before = at(ArcadeScenes::kDance, beat * kBeat - 0.5), after = at(ArcadeScenes::kDance, (beat + 0.5) * kBeat);
        double above = 1e9;  // where they wait is the uppermost row
        for (const auto& piece : before) {
            if (piece.who == ArcadeScenes::kPrint) above = std::min(above, piece.y);
        }
        double side = 0;
        for (const auto& piece : before) {
            if (piece.who != ArcadeScenes::kPrint || piece.y <= above || piece.y > above + 1) continue;
            arrive++;
            if (piece.picture < 1) side = -1;
            if (piece.picture > 2) side = 1;
        }
        const auto* const cucco = find(after, ArcadeScenes::kCucco);
        const double stands = cucco ? cucco->x - kMiddle : 99;
        if (side == 0 ? std::fabs(stands) > 5 : stands * side < 5) wrong++;
    }
    check(arrive > 60, "a print arrives on almost every beat");
    check(wrong == 0, "she lands where the prints say");
}

// Now and then a game says what it is called. The name fits onto the screen, and one can read it before it goes.
void test_names() {
    for (int scene = 0; scene < ArcadeScenes::kNamed; scene++) {
        bool fits = true;
        int shown = 0;
        for (double time = 0; time < kMinute; time++) {
            if (!ArcadeScenes::shows_name(static_cast<Scene>(scene), time)) continue;
            shown++;
            const Pieces pieces = at(scene, time);
            for (const auto& piece : pieces) fits = fits && (piece.who != ArcadeScenes::kLetter || (piece.x > 4 && piece.x < ArcadeScenes::kWide - 4));
            fits = fits && find(pieces, ArcadeScenes::kLetter);
        }
        check(fits, std::string("the name of ") + kNames[scene] + " fits onto its screen");
        check(shown > 240 && shown < 900, std::string("the name of ") + kNames[scene] + " is there now and then");
    }
}

// Each has a place of its own on the canvas.
void test_places() {
    std::vector<Modeller::Picture> all;
    for (int scene = 0; scene < ArcadeScenes::kScenes; scene++) all.push_back(ArcadeScenes::picture(static_cast<Scene>(scene)));
    for (int look = 0; look < ArcadeScenes::kLooks; look++) all.push_back(ArcadeScenes::sign(look)), all.push_back(ArcadeScenes::strip(look));
    for (const ArcadeScenes::Front front : {ArcadeScenes::kClaw, ArcadeScenes::kCans, ArcadeScenes::kTitle, ArcadeScenes::kWord}) {
        const Area& part = ArcadeScenes::all_of(front);
        const Modeller::Picture whole{static_cast<double>(part.x), static_cast<double>(part.y), static_cast<double>(part.x + part.width), static_cast<double>(part.y + part.height)};
        all.push_back(ArcadeScenes::front(front, whole));
    }
    bool is_apart = true, is_within = true;
    for (size_t i = 0; i < all.size(); i++) {
        const double left = std::fmod(all[i].left, 65536), right = left + all[i].right - all[i].left;
        is_within = is_within && left >= 0 && right <= Atlas::kCanvasWidth && all[i].top >= Atlas::kScreens && all[i].bottom <= Atlas::kCanvasHeight && all[i].right > all[i].left;
        for (size_t k = 0; k < i; k++) is_apart = is_apart && (all[i].right < all[k].left || all[k].right < all[i].left || all[i].bottom < all[k].top || all[k].bottom < all[i].top);
    }
    check(is_apart, "no two pictures lie over each other on the canvas");
    check(is_within, "all of them lie on it");
}

// A row of the carpet, from its left edge on, for wool of one colour
std::vector<GroundTexel> sewn(ArcadeCarpet& carpet, int fine, int row, int texels) {
    constexpr int kEdge = 40;  // where its pattern begins in the room
    std::vector<GroundTexel> all;
    carpet.begin_row(kEdge * fine + row);
    for (int x = 0; x < texels; x++) {
        GroundPlace here;
        here.x = kEdge * fine + x;
        GroundTexel texel;
        texel.paint(0x302858, 1);
        carpet.sew(here, texel);
        all.push_back(texel);
    }
    return all;
}

// The hall has many squares of the same pattern, and nobody may see where one ends.
void test_carpet() {
    constexpr int kSquare = 128;
    for (const int fine : {1, 2, 4}) {
        ArcadeCarpet carpet(fine);
        const int size = kSquare * fine;
        std::vector<GroundTexel> above = sewn(carpet, fine, size - 1, 2 * size);
        const std::vector<GroundTexel> first = sewn(carpet, fine, 0, 2 * size);
        float aside = 0, across_edge = 0, down_edge = 0, glow = 0;  // the largest steps from one texel to the next
        bool fits = true;
        const auto step = [](const GroundTexel& a, const GroundTexel& b) { return std::fabs(a.red - b.red) + std::fabs(a.green - b.green) + std::fabs(a.blue - b.blue); };
        for (int x = 0; x < 2 * size; x++) down_edge = std::max(down_edge, step(above[static_cast<size_t>(x)], first[static_cast<size_t>(x)]));
        for (int row = 0; row < size; row++) {
            const std::vector<GroundTexel> all = sewn(carpet, fine, row, 2 * size), below = sewn(carpet, fine, row + size, 1);
            fits = fits && step(all[0], all[static_cast<size_t>(size)]) == 0 && step(all[0], below[0]) == 0;
            for (int x = 1; x < size; x++) {
                aside = std::max(aside, step(all[static_cast<size_t>(x - 1)], all[static_cast<size_t>(x)]));
                glow += all[static_cast<size_t>(x)].glow / static_cast<float>(size * size);
            }
            across_edge = std::max(across_edge, step(all[static_cast<size_t>(size - 1)], all[static_cast<size_t>(size)]));
        }
        const std::string name = "the carpet with " + std::to_string(fine) + " texels in a pixel";
        check(fits, name + " comes again after " + std::to_string(kSquare) + " pixels");
        check(across_edge <= aside && down_edge <= aside, name + " has no seam");
        check(glow > 0.02f && glow < 0.20f, name + " glows in some places: " + std::to_string(glow));
    }
}

// What an eye far away sees of a toy that stands at 0, 0 when it looks along `way`: how many pieces are there with nothing between them, and how high over the board
// the lowest of them ends.
struct Outlined {
    int pieces = 0;
    double low = 1e9;
};
Outlined look_at(const std::vector<Corner>& corners, const Vector& way) {
    constexpr int kWide = 240, kTall = 260, kFine = 16, kSpeck = 20;  // spots, so many for a pixel, and fewer of them are only the edge of a face
    const Vector across = unit(cross(way, {0, 0, 1})), up = cross(across, way);
    std::vector<uint8_t> is_there(kWide * kTall);
    Outlined seen;
    for (size_t i = 0; i + 3 < corners.size(); i += 4) {
        Dot on[4];
        for (size_t k = 0; k < 4; k++) {
            const Vector at{corners[i + k].x, corners[i + k].y, corners[i + k].z};
            on[k] = {dot(at, across) * kFine + kWide / 2.0, dot(at, up) * kFine + 40};
            seen.low = std::min(seen.low, at.z);
        }
        for (const std::array<int, 3>& three : {std::array<int, 3>{0, 1, 3}, std::array<int, 3>{3, 2, 0}}) {
            const Dot &a = on[three[0]], &b = on[three[1]], &c = on[three[2]];
            const auto turned = [](const Dot& one, const Dot& two, double x, double y) { return (two.x - one.x) * (y - one.y) - (two.y - one.y) * (x - one.x); };
            const auto [left, right] = std::minmax({a.x, b.x, c.x});
            const auto [below, above] = std::minmax({a.y, b.y, c.y});
            for (int y = std::max(static_cast<int>(below), 0); y <= std::min(static_cast<int>(above), kTall - 1); y++) {
                for (int x = std::max(static_cast<int>(left), 0); x <= std::min(static_cast<int>(right), kWide - 1); x++) {
                    const double one = turned(a, b, x, y), two = turned(b, c, x, y), last = turned(c, a, x, y);
                    if ((one >= 0 && two >= 0 && last >= 0) || (one <= 0 && two <= 0 && last <= 0)) is_there[static_cast<size_t>(y * kWide + x)] = 1;
                }
            }
        }
    }
    std::vector<int> next;
    for (int first = 0; first < kWide * kTall; first++) {
        if (!is_there[static_cast<size_t>(first)]) continue;
        int size = 0;
        is_there[static_cast<size_t>(first)] = 0;
        for (next = {first}; !next.empty();) {
            const int at = next.back();
            next.pop_back();
            size++;
            for (const int step : {-1, 1, -kWide, kWide}) {
                const int beside = at + step;
                if (beside < 0 || beside >= kWide * kTall || !is_there[static_cast<size_t>(beside)]) continue;
                is_there[static_cast<size_t>(beside)] = 0;
                next.push_back(beside);
            }
        }
        seen.pieces += size >= kSpeck;
    }
    return seen;
}

// A toy on a shelf hangs together and stands there. An eye behind the player is at the same height and sees the wood through any gap.
void test_prizes() {
    constexpr const char* kToys[] = {"the cucco", "the mask", "the kite", "the heart", "the bomb", "the bear", "the sword"};
    for (int number = 0; number < static_cast<int>(std::size(kToys)); number++) {
        std::vector<Corner> corners;
        ModelSpace space{};
        space.right = {1, 0, 0};
        space.down = {0, 1, 0};
        space.out = {0, 0, 1};
        Modeller model(space, true, corners);
        add_prize(static_cast<Prize>(number), model, {0, 0, 0});
        for (const Vector& way : {Vector{0, -1, 0}, Vector{0, -0.96, -0.28}, Vector{0.6, -0.8, 0}, Vector{-0.6, -0.8, 0}, Vector{0.95, -0.3, 0}, Vector{-0.95, -0.3, 0}}) {
            const Outlined seen = look_at(corners, way);
            check(seen.pieces == 1, std::string(kToys[number]) + " is in " + std::to_string(seen.pieces) + " pieces");
            check(std::fabs(seen.low) < 0.1, std::string(kToys[number]) + " ends " + std::to_string(seen.low) + " over the board");
        }
    }
}

}  // namespace

int main() {
    test_pictures();
    test_rules();
    test_light();
    test_who_plays();
    test_twice();
    test_glass();
    test_dance();
    test_names();
    test_places();
    test_carpet();
    test_prizes();
    return result();
}
