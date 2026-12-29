// How several pictures share one window (library/window_parts.h): which shape has the largest rooms, that nothing of the window is without a picture on any way from one
// to the next, and that nothing jumps at its beginning or its end.
#include "library/window_parts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace beyond;

namespace {

int checks = 0, mistakes = 0;

void check(bool right, const std::string& what) {
    checks++;
    if (right) return;
    if (++mistakes < 40) printf("WRONG: %s\n", what.c_str());
}

constexpr uint32_t A = 1, B = 2, C = 4, D = 8;
using Groups = std::vector<uint32_t>;

std::string name(const Groups& groups) {
    std::string all;
    for (const uint32_t group : groups) {
        if (!all.empty()) all += "|";
        for (int hero = 0; hero < 4; hero++) {
            if (group >> hero & 1) all += static_cast<char>('A' + hero);
        }
    }
    return all;
}
std::string say(const Pane& one) { return "[" + std::to_string(one.left) + " " + std::to_string(one.top) + " " + std::to_string(one.right) + " " + std::to_string(one.bottom) + "]"; }

// The largest picture of 4:3 in the middle of each cell, as the game places it (NovaLayout.gml)
std::vector<std::vector<Pane>> stages(const Size& window) {
    std::vector<std::vector<Pane>> all;
    for (int pictures = 1; pictures <= 4; pictures++) {
        std::vector<Pane>& mine = all.emplace_back();
        for (const Pane& cell : WindowParts::cells(window, pictures)) {
            const int high = std::min(cell.height(), cell.width() * 3 / 4), wide = std::min(cell.width(), static_cast<int>(std::lround(high * 4 / 3.0)));
            const int left = (cell.width() - wide) / 2, top = (cell.height() - high) / 2;
            mine.push_back({left, top, left + wide, top + high});
        }
    }
    return all;
}

struct Shape {
    const char* name;
    int width, height;
    int columns[4], rows[4];  // for one picture up to four
};
constexpr Shape kShapes[] = {
    {"16:9", 1920, 1080, {1, 2, 2, 2}, {1, 1, 2, 2}},   {"16:10", 1280, 800, {1, 2, 2, 2}, {1, 1, 2, 2}},   {"4:3", 640, 480, {1, 2, 2, 2}, {1, 1, 2, 2}},
    {"9:16", 1080, 1920, {1, 1, 1, 1}, {1, 2, 3, 4}},   {"3:4", 768, 1024, {1, 1, 1, 2}, {1, 2, 3, 2}},     {"1:1", 720, 720, {1, 1, 2, 2}, {1, 2, 2, 2}},
    {"21:9", 2560, 1080, {1, 2, 3, 2}, {1, 1, 1, 2}},   {"32:9", 3840, 1080, {1, 2, 3, 4}, {1, 1, 1, 1}},   {"3:2", 720, 480, {1, 2, 2, 2}, {1, 1, 2, 2}},
};

void check_shapes() {
    for (const Shape& shape : kShapes) {
        for (int pictures = 1; pictures <= 4; pictures++) {
            const std::vector<Pane> all = WindowParts::cells({shape.width, shape.height}, pictures);
            const int columns = static_cast<int>(std::count_if(all.begin(), all.end(), [&](const Pane& cell) { return cell.top == all[0].top; })), rows = static_cast<int>(all.size()) / columns;
            check(columns == shape.columns[pictures - 1] && rows == shape.rows[pictures - 1],
                  std::string(shape.name) + ", " + std::to_string(pictures) + " pictures: " + std::to_string(columns) + " x " + std::to_string(rows));
            long area = 0;
            for (const Pane& cell : all) area += static_cast<long>(cell.width()) * cell.height();
            check(area == static_cast<long>(shape.width) * shape.height, std::string(shape.name) + ": all of the window");
        }
    }
}

// Whose picture is seen at a place, or -1 for what is left over, or -2 if nobody has it. The later one lies over the one before it.
int seen_at(const WindowParts& parts, int x, int y) {
    const auto is_in = [&](const Pane& frame) { return x >= frame.left && x < frame.right && y >= frame.top && y < frame.bottom; };
    int found = -2;
    for (const Pane& frame : parts.left_over()) {
        if (is_in(frame)) found = -1;
    }
    for (size_t n = 0; n < parts.all().size(); n++) {
        if (is_in(parts.now(parts.all()[n]))) found = static_cast<int>(n);
    }
    return found;
}

constexpr int kSteps = 11;  // pixels from one place that is looked at to the next

// Such a part of the window is without any picture.
double count_holes(const WindowParts& parts) {
    int holes = 0, all = 0;
    for (int y = 3; y < parts.window().height; y += kSteps) {
        for (int x = 3; x < parts.window().width; x += kSteps) holes += seen_at(parts, x, y) == -2, all++;
    }
    return holes / static_cast<double>(all);
}

// What one sees at each place: who, and which pixel of his picture. A picture of several is the same whoever draws it.
struct Seen {
    uint32_t heroes = 0;
    int x = 0, y = 0;
};
std::vector<Seen> look(const WindowParts& parts, bool at_begin) {
    std::vector<Seen> all;
    for (int y = 3; y < parts.window().height; y += kSteps) {
        for (int x = 3; x < parts.window().width; x += kSteps) {
            const int number = seen_at(parts, x, y);
            Seen one;
            if (number >= 0) {
                const WindowPart& part = parts.all()[static_cast<size_t>(number)];
                const Placing place = parts.placing(part);
                const Pane frame = parts.now(part);
                one = {at_begin ? part.before : part.then, x - frame.left - place.left, y - frame.top - place.top};
            }
            all.push_back(one);
        }
    }
    return all;
}

int count_other(const std::vector<Seen>& one, const std::vector<Seen>& other) {
    int count = 0;
    for (size_t n = 0; n < one.size(); n++) {
        const Seen &a = one[n], &b = other[n];
        if ((a.heroes == 0) != (b.heroes == 0) || (a.heroes && (std::abs(a.x - b.x) > 1 || std::abs(a.y - b.y) > 1 || !(a.heroes & b.heroes)))) count++;
    }
    return count;
}

const std::vector<int> kInOrder = {0, 1, 2, 3};

// There is a seam wherever two pictures meet, and nowhere else.
void check_seams(const WindowParts& parts, const std::string& what) {
    const std::vector<WindowSeam> seams = parts.seams();
    int mistakes_here = 0;
    for (const WindowSeam& seam : seams) {
        const Pane& line = seam.line;
        const int x = (line.left + line.right) / 2, y = (line.top + line.bottom) / 2;
        const bool is_down = line.left == line.right;
        const int here = seen_at(parts, is_down ? x - 1 : x, is_down ? y : y - 1), there = seen_at(parts, x, y);
        if (std::max(here, -1) == std::max(there, -1) || (is_down ? x <= 0 || x >= parts.window().width : y <= 0 || y >= parts.window().height)) mistakes_here++;
    }
    for (int y = 3; y < parts.window().height; y += kSteps) {
        for (int x = 1; x < parts.window().width; x++) {
            if (std::max(seen_at(parts, x - 1, y), -1) == std::max(seen_at(parts, x, y), -1)) continue;
            if (std::none_of(seams.begin(), seams.end(), [&](const WindowSeam& seam) { return seam.line.left == x && seam.line.right == x && y >= seam.line.top && y < seam.line.bottom; })) mistakes_here++;
        }
    }
    check(mistakes_here == 0, what + ": " + std::to_string(mistakes_here) + " mistakes in the seams");
}

// One way after the other from the first groups on. Nothing may jump, and no place may be empty.
void check_ways(const Shape& shape, const std::vector<Groups>& story, double most_open) {
    const Size window{shape.width, shape.height};
    WindowParts parts;
    parts.fit(window, stages(window));
    parts.divide(story.front(), kInOrder);
    parts.go(1);
    for (size_t n = 1; n < story.size(); n++) {
        const std::string what = std::string(shape.name) + ", " + name(story[n - 1]) + " to " + name(story[n]);
        const std::vector<Seen> before = look(parts, true);
        parts.divide(story[n], kInOrder);
        check(count_other(before, look(parts, true)) == 0, what + ": " + std::to_string(count_other(before, look(parts, true))) + " of " + std::to_string(before.size()) + " places jump at its beginning");
        double open = 0;
        for (const double done : {0.0, 0.1, 0.35, 0.5, 0.65, 0.9, 0.9999}) {
            parts.go(done);
            open = std::max(open, count_holes(parts));
            check_seams(parts, what);
        }
        check(open <= most_open, what + ": " + std::to_string(open) + " of the window is empty on its way");
        const std::vector<Seen> last = look(parts, false);
        parts.go(1);
        check(!parts.moves() && parts.all().size() == story[n].size(), what + ": as many parts as pictures");
        const std::vector<Seen> then = look(parts, false);
        check(count_other(last, then) == 0, what + ": " + std::to_string(count_other(last, then)) + " places jump at its end");
        check(count_holes(parts) == 0, what + ": something is empty at its end");
    }
}

// In a window of a quarter of the size, where the same comes out sooner.
void check_stories() {
    const std::vector<Groups> stories[] = {
        {{A | B}, {A, B}, {A | B}},                                                    // two of them, as always
        {{A | B | C | D}, {A | B | C, D}, {A | B, C, D}, {A, B, C, D}, {A | B, C, D}, {A | B, C | D}, {A | B | C | D}},
        {{A | B | C}, {A | C, B}, {A, B, C}, {A | B, C}, {A | B | C}},
        {{A | B | C}, {A, B | C}, {A, B, C}, {A, B | C}, {A | B | C}},
        {{A | B | C}, {A | B, C}, {A, B, C}, {A, B | C}, {A | B | C}, {A, B, C}, {A | B | C}},
        {{A | B | C | D}, {A | C, B | D}, {A, B | D, C}, {A, B, C, D}, {A, B | D, C}, {A | C, B | D}, {A | B | C | D}},
        {{A | B | C | D}, {A, B, C, D}, {A | D, B, C}, {A, B, C, D}, {A, B | C, D}, {A, B, C, D}, {A | B | C | D}},
        {{A | B | C | D}, {A | C | D, B}, {A, B, C | D}, {A | C | D, B}, {A | B | C | D}},
        {{A | B | C | D}, {A | D, B | C}, {A | D, B, C}, {A, B, C, D}},
    };
    for (const Shape& shape : kShapes) {
        // From two by two to a row, or back, the window has no way without any hole.
        const bool is_plain = (shape.columns[1] == 1 && shape.columns[3] == 1) || (shape.rows[1] == 1 && shape.rows[3] == 1) || (shape.columns[1] == 2 && shape.columns[2] == 2) ||
                              (shape.rows[1] == 2 && shape.rows[2] == 2 && shape.columns[2] == 2);
        Shape small = shape;
        small.width /= 4, small.height /= 4;
        for (const std::vector<Groups>& story : stories) check_ways(small, story, is_plain ? 0 : 0.2);
    }
}

void check_two() {
    WindowParts parts;
    parts.fit({1920, 1080}, stages({1920, 1080}));
    check(parts.all().size() == 1 && parts.all()[0].to == Pane{0, 0, 1920, 1080}, "one picture");
    parts.divide({A | B}, kInOrder);
    check(parts.all().size() == 1 && !parts.moves(), "and one for two who are together");
    WindowPart next;
    check(parts.ahead(1, next) && next.to == Pane{960, 0, 1920, 1080} && next.stage_to == Pane{960, 180, 1920, 900}, "the second one would have the right half: " + say(next.to) + say(next.stage_to));
    check(next.stage_from == Pane{240, 0, 1680, 1080}, "and begin in the picture that he sees: " + say(next.stage_from));
    check(parts.divide({A, B}, kInOrder) && parts.all().size() == 2, "they part");
    for (int side = 0; side < 2; side++) {
        const WindowPart& part = parts.all()[static_cast<size_t>(side)];
        check(part.lead == side && part.from == part.to && part.to.left == 960 * side, "each has his half at once: " + say(part.from));
    }
    parts.go(0.5);
    const Placing half = parts.placing(parts.all()[0]);
    check(half.left == 120 && half.top == 90 && half.shown == Size{1200, 900}, "his picture is on its way");
    check(parts.kept(parts.all()[0]) == Size{960, 720}, "and has the pixels of the smaller one");
    parts.divide({A | B}, kInOrder);
    check(parts.placing(parts.all()[0]) == half, "they turn back where they are");
    parts.go(1);
    check(parts.all().size() == 1 && parts.all()[0].heroes == (A | B) && parts.left_over().empty(), "and have one picture again");
    parts.divide({A | B}, {1, 0});
    check(parts.all()[0].lead == 1 && !parts.moves(), "in the moment of the other one, if he is the one who stands");
}

void check_corners() {
    const Size window{1920, 1080};
    const Pane corners[] = {{0, 0, 960, 540}, {960, 0, 1920, 540}, {0, 540, 960, 1080}, {960, 540, 1920, 1080}};
    WindowParts parts;
    parts.fit(window, stages(window));
    parts.divide({A | B | C | D}, kInOrder);
    parts.go(1);
    parts.divide({A, B, C, D}, kInOrder);
    parts.go(1);
    for (int hero = 0; hero < 4; hero++) check(parts.part_of(hero)->to == corners[hero], "everybody's picture is in his corner");
    parts.divide({A | D, B, C}, kInOrder);
    check(parts.part_of(3)->from == corners[3] && parts.part_of(3)->to == Pane{960, 540, 960, 540}, "whoever has gone to somebody across closes into the corner next to him");
    parts.go(1);
    check(parts.left_over().size() == 1 && parts.left_over()[0] == corners[3], "and there is the map");
    parts.clear();
    parts.divide({A | B, C}, kInOrder);
    parts.go(1);
    check(parts.part_of(2)->to.left == 0 && parts.part_of(0)->to.left == 960, "the third one has his corner on the left");
    parts.divide({A | B | C, D}, kInOrder);
    check(parts.part_of(3) != nullptr, "somebody who has just come has a picture");
}

}  // namespace

// Whoever walks into what another picture shows is in that one from then on, and nothing moves for it.
void check_over() {
    const Size window{1920, 1080};
    const std::vector<int> leads = {0, 1, 2, 3};
    const auto new_parts = [&](const Groups& groups) {
        WindowParts parts;
        parts.fit(window, stages(window));
        parts.divide({A | B | C | D}, leads);
        parts.divide(groups, leads);
        parts.go(1);
        return parts;
    };
    {
        WindowParts parts = new_parts({A, B | C | D});
        const Pane alone = parts.goal(0), others = parts.goal(1);
        const int changes = parts.changes();
        check(!parts.divide({A | B, C | D}, {0, 2, 3, 1}, B), "nobody has to go anywhere");
        check(!parts.moves() && parts.changes() == changes && parts.all().size() == 2, "no way has begun");
        check(parts.part_of(1) && parts.part_of(1)->heroes == (A | B) && parts.part_of(1)->to == alone && parts.part_of(1)->lead == 0, "he is where the first one is");
        check(parts.part_of(2) && parts.part_of(2)->heroes == (C | D) && parts.part_of(2)->to == others && parts.part_of(2)->lead == 2, "the others stay where they are");
        check(parts.divide({A | B | C, D}, leads, 0), "without that word it is a way as always");
    }
    {
        WindowParts parts = new_parts({A | B | C | D});
        parts.divide({A, B | C | D}, leads);
        parts.go(0.4);
        const Pane first = parts.now(*parts.part_of(0)), second = parts.now(*parts.part_of(1));
        check(!parts.divide({A | B, C | D}, leads, B) && parts.moves(), "on its way it goes on");
        check(parts.now(*parts.part_of(1)) == first && parts.now(*parts.part_of(2)) == second, "from where it was");
        check(parts.part_of(0)->then == (A | B) && parts.part_of(2)->then == (C | D) && parts.part_of(0)->before == (A | B | C | D), "and he is where the way ends");
        parts.go(1);
        check(!parts.moves() && parts.groups() == Groups{A | B, C | D} && parts.part_of(1)->heroes == (A | B), "it has come to its end");
    }
    {
        WindowParts parts = new_parts({A | B, C | D});
        const Pane first = parts.goal(0), second = parts.goal(1);
        check(!parts.divide({A | C, B | D}, {1, 2, 0, 3}, A | D), "two of them go over at once");
        check(parts.goal(0) == second && parts.goal(1) == first && parts.part_of(0)->lead == 2 && parts.part_of(3)->lead == 1, "each picture belongs to who stayed in it");
    }
    {
        WindowParts parts = new_parts({A, B | C | D});
        check(parts.divide({A | B, C, D}, leads, B), "somebody else gets his own at the same time");
        check(parts.all().size() == 3 && parts.part_of(1)->heroes == (A | B) && parts.part_of(1)->before == (A | B), "he has no way of his own");
    }
    {
        WindowParts parts = new_parts({A, B});
        check(parts.divide({A | B}, leads, B) && parts.all().size() == 2, "the last one in a picture takes it along");
    }
}

int main() {
    check_shapes();
    check_two();
    check_over();
    check_corners();
    check_stories();
    printf("%d checks, %d mistakes\n", checks, mistakes);
    return mistakes != 0;
}
