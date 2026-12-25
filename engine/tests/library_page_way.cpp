// Where a page is asked to go: library/page_way.h with what the thumbs of players do.
//
// A cross is written as the digits lie on the right of a keyboard, one for each step: 5 nothing, 6 right, 2 down, 3 both at the same time, and
// so on. The answers have one letter for each step: r, u, l or d if the page is asked to go there.
#include "library/page_way.h"

#include <cmath>
#include <random>

#include "tests/system_checks.h"

using namespace beyond;

namespace {

constexpr double kPi = 3.14159265358979;

struct Page {
    explicit Page(bool is_grid) : grid(is_grid) {}

    // Asks as NovaWay() does, once in a step.
    char ask(double x, double y, bool button = false) {
        const PageWay::Thumb thumb{x, y, x != 0 && x_ == 0, y != 0 && y_ == 0, button};
        x_ = x, y_ = y;
        return ".ruld"[static_cast<int>(way.ask(step++, thumb, grid))];
    }
    // The step goes by while another page is open.
    void miss(double x, double y) { x_ = x, y_ = y, step++; }

    PageWay way;
    int64_t step = 100;
    const bool grid;

private:
    double x_ = 0, y_ = 0;
};

double across(char digit) { return (digit - '1') % 3 - 1; }
double along(char digit) { return 1 - (digit - '1') / 3; }

// `button` is the step in which A goes down.
std::string play(const std::string& cross, bool grid, int button = -1) {
    Page page(grid);
    std::string answers;
    for (int i = 0; i < static_cast<int>(cross.size()); i++) {
        const double x = across(cross[i]), y = along(cross[i]), length = x != 0 && y != 0 ? std::sqrt(2) : 1;
        answers += page.ask(x / length, y / length, i == button);
    }
    return answers;
}

void check_list(const std::string& what, const std::string& cross, const std::string& answers, int button = -1) {
    check_same(play(cross, false, button), answers, "list, " + what);
}
void check_grid(const std::string& what, const std::string& cross, const std::string& answers, int button = -1) {
    check_same(play(cross, true, button), answers, "grid, " + what);
}

void check_thumbs_in_list() {
    check_list("down", "5222225", ".d.....");
    check_list("up twice", "5885885", ".u..u..");
    check_list("the side one step before down", "563322225", "..d......");
    check_list("two steps before", "5663322225", "...d......");
    check_list("three steps before", "56663322225", "....d......");
    check_list("four steps before", "566663322225", ".....d......");
    check_list("the side and then down without both", "56622225", "...d....");
    check_list("both at once", "533333335", ".d.......");
    check_list("up from the left corner", "54777888885", "..u........");
    check_list("the side while down is held", "522233333225", ".d..........");
    check_list("a roll from down to the side", "52223336666666665", ".d...............");
    check_list("and back", "5222333666333222225", ".d........d........");
    check_list("a short tap", "5665", "...r");
    check_list("the shortest tap", "565", "..r");
    check_list("a long press", "566666666665", ".....r......");
    check_list("three taps", "5665566556655", "...r...r...r.");
    check_list("to the left", "54445", "....l");
    check_list("down after the side has counted", "566666663225", ".....r..d...");
    check_list("a side after all was let go", "52333555566655", ".d..........r.");
    check_list("a side before A", "56665", "..r..", 2);
    check_list("a tap and A at once", "565", ".r.", 1);
    check_list("A with both", "5633225", "..d....", 2);
}

void check_thumbs_in_grid() {
    check_grid("right", "56666665", "....r...");
    check_grid("a tap down", "5225", "...d");
    check_grid("the side one step before down", "563322225", "..d......");
    check_grid("three steps before", "56663322225", "....d......");
    check_grid("down three steps before the side", "52223366665", "....r......");
    check_grid("a roll through the corner", "5622225", "..d....");
    check_grid("both at once", "533333335", "....d....");
    check_grid("both at once, and the side stays", "5366666665", ".....r....");
    check_grid("down while the side is held", "5666666633333666665", "....r...d..........");
    check_grid("round the cross", "5666663322221144447788889966665", "....r.d.....l.....u.....r......");
    check_grid("a side before A", "56665", "..r..", 2);
}

// Pushed out to one side, at rest there, and back. The answers without the steps between them.
std::string push(double angle, int steps, bool grid, double tremble = 0) {
    Page page(grid);
    std::string answers;
    const auto ask = [&](double length, double degrees) {
        const char answer = page.ask(length * std::cos(degrees * kPi / 180), length * std::sin(degrees * kPi / 180));
        if (answer != '.') answers += answer;
    };
    std::minstd_rand random(1);
    std::uniform_real_distribution<double> shake(-tremble, tremble);
    for (const double length : {0.0, 0.2, 0.6}) ask(length, angle);
    for (int i = 0; i < steps; i++) ask(1, angle + shake(random));
    for (const double length : {0.5, 0.1, 0.0, 0.0}) ask(length, angle);
    return answers;
}

void check_sticks() {
    const struct { double angle; const char *list, *grid; } kPushes[] = {
        {0, "r", "r"},    {25, "r", "r"},   {-25, "r", "r"},  {35, "d", "r"},   {-40, "u", "r"}, {50, "d", "d"},
        {90, "d", "d"},   {130, "d", "d"},  {150, "d", "l"},  {160, "l", "l"},  {180, "l", "l"}, {-90, "u", "u"},
    };
    for (const auto& [angle, list, grid] : kPushes) {
        const std::string where = " to " + std::to_string(static_cast<int>(angle)) + " degrees";
        for (const int steps : {2, 30}) {
            check_same(push(angle, steps, false), list, "list, a stick" + where);
            check_same(push(angle, steps, true), grid, "grid, a stick" + where);
        }
    }
    check_same(push(5, 60, false, 8), "r", "list, a trembling thumb at the side");
    check_same(push(80, 60, false, 8), "d", "list, a trembling thumb below");
    check(push(45, 60, true, 1).size() == 1, "grid, a trembling thumb in the corner");

    // Pushed too weakly to mean anything, and past the middle on its way back.
    Page page(false);
    std::string answers;
    for (const double x : {0.1, 0.2, 0.25, 0.1, 0.0, 0.5, 1.0, 0.4, 0.0, -0.2, -0.1, 0.0, 0.0}) answers += page.ask(x, 0);
    check_same(answers, "........r....", "a stick that swings back");
}

// A stick on its way down comes past the side, and one that goes round comes past everything.
void check_turning_sticks() {
    for (const int steps : {3, 6, 10, 20}) {
        for (const double from : {0.0, 180.0}) {
            Page page(false);
            std::string answers;
            for (int i = 0; i <= steps; i++) {
                const double angle = (from + (90 - from) * i / steps) * kPi / 180, length = std::min(1.0, 0.3 + i * 0.35);
                const char answer = page.ask(length * std::cos(angle), length * std::sin(angle));
                if (answer != '.') answers += answer;
            }
            check_same(answers, "d", "down past the side in " + std::to_string(steps) + " steps");
        }
    }
    for (const int round : {20, 45, 60, 110}) {
        for (int from = 0; from < 360; from += 15) {
            for (const int hand : {-1, 1}) {
                Page list(false), grid(true);
                int sides = 0, rows = 0, fields = 0;
                for (int i = 0; i < round * 3; i++) {
                    const double angle = (from + hand * 360.0 * i / round) * kPi / 180;
                    const char in_list = list.ask(std::cos(angle), std::sin(angle));
                    sides += in_list == 'r' || in_list == 'l';
                    rows += in_list == 'u' || in_list == 'd';
                    fields += grid.ask(std::cos(angle), std::sin(angle)) != '.';
                }
                const std::string circle = "a circle from " + std::to_string(from) + " in " + std::to_string(round * hand) + " steps";
                check(sides == 0, circle + " changes a value");
                check(rows == 6 || rows == 7, circle + " goes up and down " + std::to_string(rows) + " times");
                check(fields >= 11 && fields <= 13, circle + " goes to " + std::to_string(fields) + " fields");
            }
        }
    }
}

// Any thumb at all: if it has touched up or down since all was let go, it never changes a value.
void check_any_thumb() {
    std::mt19937 random(7);
    for (int round = 0; round < 2000; round++) {
        std::string cross = "5";
        while (cross.size() < 60) cross.append(1 + random() % 6, static_cast<char>('1' + random() % 9));
        const std::string answers = play(cross + "5", false);
        bool rows = false;
        for (size_t i = 0; i < answers.size(); i++) {
            const char digit = i < cross.size() ? cross[i] : '5';
            if (digit == '5' && answers[i] == '.') rows = false;
            rows = rows || along(digit) != 0;
            const bool side = answers[i] == 'r' || answers[i] == 'l';
            check(!side || !rows, "a value changes in " + cross + " " + answers);
        }
    }
}

void check_other_pages() {
    Page page(false);
    page.miss(0, 1);
    check(page.ask(0, 1) == '.' && page.ask(0, 1) == '.', "held down before the page came");
    check(page.ask(1, 0) == '.' && page.ask(1, 0) == '.', "and rolled to the side");
    page.ask(0, 0);
    check(page.ask(0, 1) == 'd', "pressed again");
    page.ask(0, 0);
    page.ask(1, 0);
    page.miss(1, 0);
    for (int i = 0; i < 8; i++) check(page.ask(1, 0) == '.', "a side that another page has taken");
    page.miss(0, 0);
    check(page.ask(0, -1) == 'u', "pressed in the first step of a page");

    const PageWay::Thumb down{0, 1, false, true, false};
    PageWay way;
    check(way.ask(7, down, false) == PageWay::To::kDown && way.ask(7, down, false) == PageWay::To::kDown, "two that ask in the same step");
    check(way.ask(8, down, false) == PageWay::To::kNowhere, "each press only once");
}

}  // namespace

int main() {
    check_thumbs_in_list();
    check_thumbs_in_grid();
    check_sticks();
    check_turning_sticks();
    check_any_thumb();
    check_other_pages();
    return result();
}
