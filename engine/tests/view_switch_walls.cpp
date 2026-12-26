// The low walls that a switch of crystal lowers and raises (view/switch_walls.h): whatever size the game wants, their pieces lie side by side without a gap and
// are one body. They rise and sink without a jump, and are up or down in the step in which the game has them there. No game, no window.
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

// The rows that its top reaches over
void check_top(const std::vector<Piece>& pieces, double high, double first, double last, const std::string& who) {
    double reached = first;
    for (const Piece& piece : pieces) {
        double from = 1e9, until = -1e9;
        for (size_t i = 0; i + 3 < piece.faces.seen.size(); i += 4) {
            bool is_top = true;
            for (size_t k = i; k < i + 4; k++) is_top = is_top && std::fabs(piece.faces.seen[k].z - high) < 0.01;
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
                const double high = SwitchWall::kHigh * raised / SwitchWall::kSteps, inside = SwitchWall::kMargin + std::min(high, 0.95);
                bool on_place = true, on_picture = true;
                double highest = 0;
                for (const Piece& piece : pieces) {
                    check(!piece.faces.seen.empty() && piece.faces.feet.size() == 1, who + "a piece has faces and stands on the floor");
                    check(high < 2 || &piece != &pieces.back() || !piece.faces.mirrored.empty(), who + "and its front is seen in a wet floor");
                    for (const Corner& corner : piece.faces.seen) {
                        on_place = on_place && corner.x > -0.01 && corner.x < size[0] + 0.01 && corner.y > piece.top - 0.01 && corner.y < piece.top + piece.height + 0.01 && corner.z > -0.01;
                        highest = std::max<double>(highest, corner.z);
                        const double row = corner.v - Modeller::kPlain;
                        on_picture = on_picture && (corner.u >= Props::kOnCanvas || (corner.u > 0 && corner.u < size[0] && row > 0 && row < piece.height));
                    }
                }
                check(on_place && on_picture, who + "it stays on its place and has the colours of its picture");
                check(std::fabs(highest - high) < 0.01, who + "it is as high as it should be");
                check_top(pieces, high, inside, size[1] - inside, who);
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
    test_way(true);
    test_way(false);
    test_turns();
    return result();
}
