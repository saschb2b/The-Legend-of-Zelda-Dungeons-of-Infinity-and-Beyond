// The low walls that a switch of crystal lowers and raises (view/switch_walls.h): whatever size the game wants, their pieces lie side by side without a gap and
// are one body. They show light where their drawing is white, rise and sink without a jump, and are up or down in the step in which the game has them there. No
// game, no window.
#include "view/switch_walls.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "tests/system_checks.h"
#include "view/forms.h"
#include "view/modeller.h"
#include "view/props.h"

using namespace beyond;

namespace {

constexpr int kEach = 4;  // steps for which the game shows each of its pictures

SwitchWall wall_of(const Form& form) { return {form.width, form.height, (form.turned & 1) != 0, (form.turned & 2) != 0, form.frame}; }

struct Piece {
    ShapeFaces faces;
    double top = 0, height = 0;  // its first row in the picture of the whole wall, and how many it has
};

// The same cut as the game's walls get (things.cpp): sixteen rows each, and no short rest
std::vector<Piece> pieces_of(int wide, int tall, int raised, bool fine) {
    std::vector<Piece> pieces;
    const int rows = tall - SwitchWall::kFoot;
    for (int from = 0; from < rows;) {
        const int deep = rows - from < 24 ? rows - from : 16;
        const Form form = form_of_ring(wide, deep, from == 0, from + deep == rows, raised);
        Piece piece;
        SolidPlace place;
        place.rows = form.rows();
        place.y = from + form.rows();
        add_switch_wall(wall_of(form), place, fine, piece.faces);
        piece.top = from, piece.height = form.rows();
        pieces.push_back(piece);
        from += deep;
    }
    return pieces;
}

// The rows that its top reaches over. Its frame may be as high.
void check_top(const std::vector<Piece>& pieces, double high, double wide, double first, double last, const std::string& who) {
    double reached = first;
    for (const Piece& piece : pieces) {
        double from = 1e9, until = -1e9;
        for (size_t i = 0; i + 3 < piece.faces.seen.size(); i += 4) {
            bool is_top = true;
            for (size_t k = i; k < i + 4; k++) {
                const Corner& at = piece.faces.seen[k];
                is_top = is_top && std::fabs(at.z - high) < 0.002 && std::min({at.x + 0.0, wide - at.x, at.y + 0.0, first + last - at.y}) > SwitchWall::kMargin;
            }
            if (!is_top) continue;
            for (size_t k = i; k < i + 4; k++) from = std::min<double>(from, piece.faces.seen[k].y), until = std::max<double>(until, piece.faces.seen[k].y);
        }
        check(from <= reached + 0.01, who + "no gap opens between two pieces of it");
        reached = std::max(reached, until);
    }
    check(std::fabs(reached - last) < 0.01, who + "it is as long as the game wants it, up to " + std::to_string(reached) + " and not " + std::to_string(last));
}

void test_sizes() {
    constexpr int kSizes[][2] = {{16, 16}, {80, 16}, {240, 16}, {16, 33}, {16, 48}, {16, 71}, {16, 176}};
    for (const auto& size : kSizes) {
        for (const int raised : {1, 5, SwitchWall::kSteps}) {
            for (const bool fine : {false, true}) {
                const std::string who = std::to_string(size[0]) + " by " + std::to_string(size[1]) + ", raised by " + std::to_string(raised) + (fine ? ": " : ", with fewer faces: ");
                const std::vector<Piece> pieces = pieces_of(size[0], size[1], raised, fine);
                const double high = SwitchWall{size[0], size[1], true, true, raised}.high(), inside = SwitchWall::kMargin + SwitchWall::kWorn;
                bool on_place = true, on_picture = true;
                double highest = 0, longest = 0;
                for (const Piece& piece : pieces) {
                    check(!piece.faces.seen.empty() && piece.faces.feet.size() == 1, who + "a piece has faces and stands on the floor");
                    check(high < 2 || &piece != &pieces.back() || !piece.faces.mirrored.empty(), who + "and its front is seen in a wet floor");
                    for (const Corner& corner : piece.faces.seen) {
                        on_place = on_place && corner.x > -0.01 && corner.x < size[0] + 0.01 && corner.y > piece.top - 0.01 && corner.y < piece.top + piece.height + 0.01 && corner.z > -0.01;
                        highest = std::max<double>(highest, corner.z);
                        const double row = corner.v - Modeller::kPlain;
                        on_picture = on_picture && (corner.u >= Props::kOnCanvas || (corner.u > 0 && corner.u < size[0] && row > 0 && row < piece.height));
                    }
                    for (size_t i = 1; i < piece.faces.seen.size(); i++) {
                        const Corner &one = piece.faces.seen[i], &before = piece.faces.seen[i - 1];
                        if (i % 4) longest = std::max<double>(longest, std::hypot(one.x - before.x, one.y - before.y) / (i % 4 == 2 ? std::sqrt(2.0) : 1));
                    }
                }
                check(on_place && on_picture, who + "it stays on its place and has the colours of its picture");
                check(fine || longest < 20, who + "where light is reckoned at its corners, none of its faces is " + std::to_string(longest) + " long");
                check(std::fabs(highest - high) < 0.01, who + "it is as high as it should be");
                check_top(pieces, high, size[0], inside, size[1] - inside, who);
            }
        }
    }
}

// How much of the small light of the main light one sees at the brightest place of its worn edge, as the shaders have it (kLight), in every piece of its four sides:
// left, front, right and back
struct Shown {
    double least[4] = {1, 1, 1, 1}, most[4] = {0, 0, 0, 0};
};
Shown light_on(const SwitchWall& wall, bool fine, double aside) {
    constexpr double kSize = 0.56 - 0.38 * 0.80;
    const Vector eye = unit({aside, 0.559, 0.829}), way = unit({-0.40 * 0.3, -0.45 * 0.5, 0.798});
    ShapeFaces faces;
    SolidPlace place;
    place.rows = wall.rows;
    place.y = wall.rows;
    add_switch_wall(wall, place, fine, faces);
    constexpr int kSteps = 40, kPieces = 8;
    std::vector<double> found[4];
    for (std::vector<double>& side : found) side.assign(kPieces, 0);
    for (size_t i = 0; i + 3 < faces.seen.size(); i += 4) {
        const Corner* const face = &faces.seen[i];
        if (!(face->colour >> 16 & 1)) continue;
        const auto facing = [&](int corner) {
            const double x = (static_cast<int>(face[corner].colour & 255) - 128) / 127.0, y = (static_cast<int>(face[corner].colour >> 8 & 255) - 128) / 127.0;
            return Vector{x, y, std::sqrt(std::max(1 - x * x - y * y, 0.0))};
        };
        for (int step = 0; step < kSteps * kSteps; step++) {
            const double a = (step % kSteps + 0.5) / kSteps, b = (step / kSteps + 0.5) / kSteps, parts[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
            Vector normal, at;
            for (int k = 0; k < 4; k++) normal = normal + facing(k) * parts[k], at = at + Vector{face[k].x, face[k].y, face[k].z} * parts[k];
            normal = unit(normal);
            Vector beside = normal * (2 * dot(normal, eye)) - eye - way;
            beside.x *= 0.45;
            const double far = std::clamp((dot(beside, beside) / (kSize * kSize) - 0.5) / 0.5, 0.0, 1.0), much = 1 - far * far * (3 - 2 * far);
            // The side that it is closest to
            const double from[4] = {at.x, wall.rows - at.y, wall.wide - at.x, at.y};
            const int side = static_cast<int>(std::min_element(from, from + 4) - from);
            const double along = side % 2 ? at.x / wall.wide : at.y / wall.rows, inner = SwitchWall::kMargin + SwitchWall::kWorn, size = side % 2 ? wall.wide : wall.rows;
            const int piece = static_cast<int>(std::floor((along * size - inner) / (size - 2 * inner) * kPieces));
            if (piece >= 0 && piece < kPieces) found[side][static_cast<size_t>(piece)] = std::max(found[side][static_cast<size_t>(piece)], much);
        }
    }
    Shown shown;
    for (int side = 0; side < 4; side++) shown.least[side] = *std::min_element(found[side].begin(), found[side].end()), shown.most[side] = *std::max_element(found[side].begin(), found[side].end());
    return shown;
}

// Its drawing has a white line along its left and its front edge, up and down. That is light on enamel and no paint, so it has to come from the way that these edges face.
void test_light() {
    for (const int raised : {1, SwitchWall::kSteps}) {
        for (const auto& [wide, rows] : {std::pair{16, 16}, {240, 16}, {16, 40}}) {
            for (const bool fine : {false, true}) {
                // In the middle of the picture, and at its left and its right end, where one sees it from the side
                for (const double aside : {-0.28, 0.0, 0.28}) {
                    const Shown shown = light_on({wide, rows, true, true, raised}, fine, aside);
                    const std::string who = std::to_string(wide) + " by " + std::to_string(rows) + (raised > 1 ? ", up" : ", down") + (fine ? ", seen from " : ", with fewer faces, seen from ") + std::to_string(aside) + ": ";
                    check(shown.least[0] > 0.9 && shown.least[1] > 0.9, who + "all along its left and its front edge lies light: " + std::to_string(shown.least[0]) + ", " + std::to_string(shown.least[1]));
                    check(shown.most[2] < 0.1 && shown.most[3] < 0.1, who + "and none on the other two: " + std::to_string(shown.most[2]) + ", " + std::to_string(shown.most[3]));
                }
            }
        }
    }
}

// As the game changes its pictures from step to step
void test_way(bool up) {
    const std::string who = up ? "a wall that rises: " : "a wall that sinks: ";
    SwitchWall::Rising wall;
    int last = up ? 0 : SwitchWall::kSteps;
    if (!up) wall.begin(4);
    for (int step = 0; step < 4 * kEach; step++) {
        const int picture = up ? 1 + step / kEach : 4 - step / kEach;
        if (up && step == 0) wall.begin(picture);
        wall.go_on(picture, 1);
        const int raised = wall.raised();
        check(up ? raised >= last && raised <= last + 1 : raised <= last && raised >= last - 1, who + "it does not jump, from " + std::to_string(last) + " to " + std::to_string(raised));
        if (up && picture == 4) check_same(raised, SwitchWall::kSteps, who + "it is up in the step in which the game has it there");
        if (!up && step > 0 && step < kEach) check_same(raised, SwitchWall::kSteps, who + "it stands still until the game moves it");
        if (!up && step == kEach) check(raised < last, who + "and then goes at once");
        last = raised;
    }
    if (!up) check(last <= 2, who + "there is no more to go when the game has it in the floor, but " + std::to_string(last));
}

void test_turns() {
    SwitchWall::Rising wall;
    wall.begin(4);
    for (int step = 0; step < 6; step++) wall.go_on(3, 1);
    const int half = wall.raised();
    check(half < SwitchWall::kSteps && half > 1, "a wall on its way is between up and down");
    for (int step = 0; step < 10; step++) wall.go_on(3, 0);
    check_same(wall.raised(), half, "in a pause it stays there");
    for (int step = 0; step < 3; step++) wall.go_on(4, 1);
    check(wall.raised() > half, "whoever hits the switch once more turns it");
    SwitchWall::Rising seldom;
    seldom.begin(4);
    for (const int picture : {4, 3, 3, 2, 1}) seldom.go_on(picture, 3);
    check(seldom.raised() <= 2, "a device that draws every third step only sees the same");
}

}  // namespace

int main() {
    test_sizes();
    test_light();
    test_way(true);
    test_way(false);
    test_turns();
    return result();
}
