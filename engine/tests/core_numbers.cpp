// Compares random numbers, trigonometry, speeds and numbers as text with what GameMaker's player wrote.
// test_core_numbers REFERENCE, with the folder that docs/TESTS.md describes. Without it there is nothing to compare.
#include "core/format.h"
#include "core/fused.h"
#include "core/random.h"
#include "core/single.h"
#include "tests/recordings.h"

#include <cmath>

using namespace beyond;
using single::Motion;

namespace {

int64_t irandom(Random& random, double most) {
    const int64_t n = static_cast<int64_t>(most);
    return n < 0 ? -random.below(1 - n) : random.below(n + 1);
}
int64_t irandom_range(Random& random, double from, double to) {
    const int64_t a = static_cast<int64_t>(from), b = static_cast<int64_t>(to);
    return std::min(a, b) + random.below(std::abs(b - a) + 1);
}
double random_range(Random& random, double from, double to) {
    return std::min(from, to) + random.real() * std::abs(to - from);
}

void shuffle(Random& random, Items& items, int64_t first, int64_t count) {
    random.shuffle(first, count, [&](int64_t a, int64_t b) {
        std::swap(items[static_cast<size_t>(a)], items[static_cast<size_t>(b)]);
    });
}
// ds_grid_shuffle draws both columns, then both rows.
void shuffle_grid(Random& random, Items& items, uint32_t columns, uint32_t rows) {
    for (uint32_t times = 8 * columns * rows; times > 0; times--) {
        const uint32_t column = random.draw() % columns, other_column = random.draw() % columns;
        const uint32_t row = random.draw() % rows, other_row = random.draw() % rows;
        std::swap(items[row * columns + column], items[other_row * columns + other_column]);
    }
}
Items counted(int count) {
    Items items;
    for (int i = 0; i < count; i++) items.push_back(i);
    return items;
}
Items part(const Items& items, int first, int count) { return Items(items.begin() + first, items.begin() + first + count); }

// The script BatteryRandom in scripts/tests/battery.gml, line by line.
void test_random(const std::string& cases, Score& score) {
    const std::vector<Line> lines = read_lines(cases + "language/random/expected/battery.txt", score);
    size_t at = 1;  // After "start seed"
    const auto check = [&](const Items& ours) {
        if (at < lines.size()) score.compare("random", "line " + std::to_string(at + 1), lines[at].items, ours);
        at++;
    };
    const auto check_many = [&](int count, auto&& make) {
        Items items;
        for (int i = 0; i < count; i++) items.push_back(make());
        check(items);
    };
    for (const uint32_t seed : {0u, 1u, 7u, 12345u, 4294967295u, static_cast<uint32_t>(-3), 1u}) {
        Random random(seed);
        check_many(40, [&] { return irandom(random, 99); });
        check_many(20, [&] { return irandom_range(random, -5, 9); });
        check_many(10, [&] { return irandom_range(random, 9, -5); });
        check_many(10, [&] { return irandom_range(random, 1.5, 7.9); });
        check_many(10, [&] { return irandom(random, 6.7); });
        check_many(6, [&] { return irandom(random, -4); });
        check_many(6, [&] { return irandom(random, 0); });
        check_many(10, [&] { return irandom(random, 5000000000); });
        check_many(20, [&] { return random.real(); });
        check_many(20, [&] { return random_range(random, -3.5, 12); });
        check_many(10, [&] { return random_range(random, 12, -3.5); });
        const Item choices[] = {1, 2, 3, "x", 5};
        check_many(30, [&] { return choices[random.draw() % 5]; });
        check_many(5, [&] { random.draw(); return Item(4); });
        Items a = counted(25);
        shuffle(random, a, 0, 25);
        check(a);
        shuffle(random, a, 3, 10);
        check(a);
        shuffle(random, a, 5, 8);  // The offset 12 with the length -8
        check(a);
        Items b = a;
        shuffle(random, b, 0, 25);
        check(b);
        check(a);
        b = part(a, 5, 9);
        shuffle(random, b, 0, 9);
        check(b);
        Items list = counted(25);
        shuffle(random, list, 0, 25);
        check(list);
        Items grid = counted(25);
        shuffle_grid(random, grid, 5, 5);
        check(grid);
        check({static_cast<double>(random.seeded_with())});
        check({random.real() * 1000});
    }
    if (at != lines.size()) score.compare("random", "lines", {static_cast<int64_t>(lines.size())}, {static_cast<int64_t>(at)});
}

// The script BatteryShuffle.
void test_shuffle(const std::string& cases, Score& score) {
    for (const Line& line : read_lines(cases + "language/shuffle/expected/battery.txt", score)) {
        Random random(7);
        int way = 0, count = 0;
        if (std::sscanf(line.label.c_str(), "s%d %d", &way, &count) < 1) continue;
        Items ours = counted(count);
        if (way <= 3) shuffle(random, ours, 0, count);
        if (way == 4) shuffle_grid(random, ours, static_cast<uint32_t>(count), 1);
        if (way == 5) shuffle_grid(random, ours, 1, static_cast<uint32_t>(count));
        if (way == 6) shuffle(random, ours, std::min(2, count), std::max(std::min(5, count - 2), 0));
        if (way == 7 || way == 9 || way == 10) random.draw();
        if (way == 8) random.below(1);
        ours.push_back(irandom(random, 4294967295));
        score.compare("shuffle", line.label, line.items, ours);
    }
}

float direction(double x1, double y1, double x2, double y2) {
    return single::direction(single_of(x1), single_of(y1), single_of(x2), single_of(y2));
}
float distance(double x1, double y1, double x2, double y2) {
    return single::length(single_of(x2) - single_of(x1), single_of(y2) - single_of(y1));
}
float lengthdir_x(double length, double degrees) { return single::lengthdir_x(single_of(length), single_of(degrees)); }
float lengthdir_y(double length, double degrees) { return single::lengthdir_y(single_of(length), single_of(degrees)); }

// The lines of BatteryMath that use floats, or numbers as text.
void test_math(const std::string& cases, Score& score) {
    const double values[] = {0,    0.5,   1.5, 2.5,     -0.5,       -1.5,       -2.5,       3.49999,       -3.7,        7,
                             1e10, -1e10, 0.1, 1.0 / 3, 123456.789, 2147483647, 2147483648, -2147483649.0, 4294967296.5};
    const std::string path = cases + "language/math/expected/battery.txt";
    Recording trigonometry(path, score, "trigonometry"), texts(path, score, "texts");
    for (int i = 0; i < 19; i++) {
        const double n = values[i];
        const std::string label = std::to_string(i);
        texts.check("string " + label, {number_text(n)});
        texts.check("sf " + label, {fixed_text(n, 0, 0), fixed_text(n, 5, 2), fixed_text(n, 0, 3), fixed_text(n, 10, 0),
                                    fixed_text(n, 3, 8), fixed_text(n, -1, 1)});
        bool found = false;
        texts.check_part("text " + label, 2, {whole_text_number(number_text(n), found)});
        for (int j = 0; j < 19; j++) {
            const double m = values[j];
            trigonometry.check("dir " + label + " " + std::to_string(j),
                               {direction(n, m, 3, 4), distance(n, m, 3, 4), lengthdir_x(n, m), lengthdir_y(n, m),
                                single::angle_difference(single_of(n), single_of(m))});
        }
    }
}

// Four enemies on a bar that turns around (1408, 640), and the sum over them that `tour12/4` has in the steps 1100 and 1115. At 150
// degrees they stand close to whole numbers, but not on them.
void test_turning(Score& score) {
    for (const auto& [degrees, recorded] : {std::pair(120, "124499.473"), std::pair(150, "126395.486")}) {
        double sum = 15416;  // what the sum has of their pictures
        for (int length = 16; length <= 58; length += 14) {
            const double x = 1408 + double{lengthdir_x(length, degrees)}, y = 640 + double{lengthdir_y(length, degrees)};
            sum += double{single_of(x)} * 3 + double{single_of(y)} * 7 + y * 31;
        }
        score.compare("trigonometry", "turning by " + std::to_string(degrees), {recorded}, {fixed_text(sum, 0, 3)});
    }
}

// Numbers as text and back in other scripts, with the inputs from there.
void test_texts(const std::string& cases, Score& score) {
    Recording strings(cases + "language/strings/expected/battery.txt", score, "texts");
    Items ours;
    for (const double value : {1.0, 1.0, 1.5, 1.005, 1.255, 100000000.0, 123456789012.0, 1e20, 0.001, -0.004, 1.0 / 3, 2.0 / 3,
                               1e-10, double(NAN), HUGE_VAL, -HUGE_VAL}) {
        ours.push_back(number_text(value));
    }
    strings.check("numbers", ours);
    for (const char* text : {"12", "-3.5", " 7 ", "1e3", "0x1F", ".5", "5.", "+4"}) {
        bool found = false;
        strings.check(std::string("real ") + text, {whole_text_number(text, found)});
        if (!found) score.compare("texts", text, {"found"}, {"not found"});
    }

    Recording rules(cases + "probe/w1/expected/out.txt", score, "texts");
    const double takes[] = {1.9999999999, 1.99999, 2.5, 1.5, 0.9999999, 0.5, 2, 2, 1, 1.0000001, 3.4999999999};
    for (int i = 0; i < 11; i++) {
        const double c = takes[i];
        const int cut = static_cast<int>(c);
        const std::string label = "take " + std::to_string(i);
        bool found = false;
        rules.check_part(label, 11, {fixed_text(1.23456789, cut, cut)});
        rules.check_part(label, 16, {number_text(c), whole_text_number(number_text(c), found)});
    }
    for (int i = 0; i < 4; i++) rules.check_part("below " + std::to_string(i), 8, {fixed_text(1.5, i == 2 ? -1 : 0, 1)});
    rules.check_part("widths", 2, {number_text(1.005), number_text(2.675), number_text(1000000.5), number_text(0.125),
                                   number_text(0.375), number_text(1.115), number_text(123456789.987), fixed_text(2.675, 1, 2),
                                   fixed_text(0.125, 1, 2), fixed_text(-0.001, 1, 2), fixed_text(1234.5, 2, 0),
                                   fixed_text(1235.5, 2, 0)});

    // From the line "json" in language/json, whose texts hold quotes themselves.
    const std::pair<double, const char*> json[] = {
        {1, "1.0"}, {2.5, "2.5"}, {1.0 / 3, "0.33333333333333331"}, {1e20, "1e+20"}, {-0.1, "-0.10000000000000001"},
        {-2000, "-2000.0"}, {double(NAN), "\"@@nan$$\""}, {HUGE_VAL, "\"@@infinity$$\""}, {-HUGE_VAL, "\"@@-infinity$$\""}};
    for (const auto& [value, expected] : json) score.compare("texts", "json", {expected}, {exact_text(value)});

    // Which number a text counts as beside a real, from language/mixed, and beside an int64, from language/mixedtwo.
    const std::pair<const char*, double> reals[] = {
        {"9", 9}, {" 9", 9}, {"9 ", 9}, {"9a", 9}, {"0", 0}, {"9.0", 9}, {"9.0000001", 9.0000001}, {"1e1", 10}, {"0x9", 9},
        {"+9", 9}, {"-4", -4}, {".5", 0.5}, {"inf", HUGE_VAL}, {"9223372036854775807", 9223372036854775807.0}};
    for (const auto& [text, expected] : reals) {
        bool found = false;
        const double value = leading_number(text, found);
        score.compare("texts", std::string("leading ") + text, {expected, "found"}, {value, found ? "found" : "not found"});
    }
    const std::pair<const char*, int64_t> wholes[] = {
        {"9.5", 9}, {"9.0000001", 9}, {"1e1", 1}, {"10", 10}, {"0x9", 9}, {"0xA", 10}, {"-0.5", 0}, {"42", 42},
        {"9007199254740993", 9007199254740993}, {"4611686018427387905", 4611686018427387905}};
    for (const auto& [text, expected] : wholes) {
        bool found = false;
        const int64_t value = leading_whole_number(text, found);
        score.compare("texts", std::string("leading whole ") + text, {std::to_string(expected), "found"},
                      {std::to_string(value), found ? "found" : "not found"});
    }
    for (const char* text : {"", "a", "true", "undefined", " ", "-", ".", "e5"}) {
        bool found = true, found_whole = true;
        leading_number(text, found);
        leading_whole_number(text, found_whole);
        score.compare("texts", std::string("no number in ") + text, {0, 0}, {found, found_whole});
    }
}

// a * b + c, rounded once, against the C library. That of MinGW is not good enough to compare with.
void test_fused([[maybe_unused]] Score& score) {
#if !defined(_WIN32)
    Random random(2);
    const auto number = [&] {
        const double digits = static_cast<double>(random.below(int64_t{1} << (1 + random.below(53))));
        return std::ldexp(random.draw() % 2 ? digits : -digits, static_cast<int>(random.below(80)) - 70);
    };
    int64_t wrong = 0;
    for (int i = 0; i < 1000000; i++) {
        const double a = number(), b = number();
        double c = number();
        if (i % 4 == 1) c = -(a * b);  // only what the product's rounding leaves out
        if (i % 4 == 2) c = -(a * b) * (1 + std::ldexp(1.0, -static_cast<int>(random.below(60))));
        if (i % 4 == 3) c = std::ldexp(a * b, static_cast<int>(random.below(120)) - 60);  // often the middle between two doubles
        wrong += fused(a, b, c) != std::fma(a, b, c);
    }
    score.compare("fused", "random numbers", {int64_t{0}}, {wrong});
    for (const double a : {0.0, -0.0, 1.0, -3.5, 1e300, 1e-300, HUGE_VAL}) {
        for (const double b : {0.0, -2.0, 1e10, 1e-10}) {
            for (const double c : {0.0, -0.0, 7.0, 1e300}) {
                const double ours = fused(a, b, c), right = std::fma(a, b, c);
                const bool same = std::isnan(right) ? std::isnan(ours) : ours == right && std::signbit(ours) == std::signbit(right);
                score.compare("fused", "special numbers", {int64_t{1}}, {int64_t{same}});
            }
        }
    }
#endif
}

// Numbers all over the range against the C library, which rounds right on the systems that run this test.
void test_against_library(Score& score) {
    Random random(1);
    char expected[1100];
    for (int i = 0; i < 30000; i++) {
        uint64_t bits = static_cast<uint64_t>(random.draw()) << 32 | random.draw();
        double value;
        std::memcpy(&value, &bits, sizeof value);
        if (i % 2) {  // Usual numbers with few or many digits
            value = static_cast<double>(random.below(int64_t{1} << (1 + random.below(53))));
            value = std::ldexp(value, -static_cast<int>(random.below(60)));
        }
        if (i % 16 == 1) value = static_cast<double>(random.below(100000000)) / 1000;
        if (!std::isfinite(value)) continue;
        const int decimals = static_cast<int>(random.below(12));
        std::snprintf(expected, sizeof expected, "%.*f", decimals, value);
        score.compare("library", "fixed", {expected}, {fixed_text(value, 0, decimals)});
        if (value != std::trunc(value) || std::fabs(value) >= 1e18) {
            std::snprintf(expected, sizeof expected, "%.2f", value);
            score.compare("library", "text", {expected}, {number_text(value)});
        }
        std::snprintf(expected, sizeof expected, "%.17g", value);
        const std::string exact = exact_text(value), wanted = expected;
        const bool plain = wanted.find_first_of(".e") == std::string::npos;
        score.compare("library", "exact", {plain ? wanted + ".0" : wanted}, {exact});
        bool found = false;
        score.compare("library", "back", {value}, {leading_number(exact, found)});
        std::snprintf(expected, sizeof expected, "%.*g", 1 + static_cast<int>(random.below(25)), value);
        score.compare("library", expected, {std::strtod(expected, nullptr)}, {leading_number(expected, found)});
        // A text in the middle between two doubles.
        std::snprintf(expected, sizeof expected, "%.1080g", value);
        score.compare("library", "long", {value}, {leading_number(expected, found)});
    }
}

Items values_of(const Motion& motion) { return {motion.hspeed, motion.vspeed, motion.speed, motion.direction}; }

// The setters of an instance's speeds, in the order of ProbeVars and ProbeVarsTwo in scripts/tests/probe.gml.
void test_speeds(const std::string& cases, Score& score) {
    Recording vars(cases + "probe/vars/expected/out.txt", score, "speeds");
    Motion a;
    int at = 0;
    for (const double value : {0.1, 1.0 / 3, 123.456, -7.7, 1000000.1, 16777217.0, 400.0, -30.0, 1.0}) {
        const float v = static_cast<float>(value);
        const std::string label = std::to_string(at++);
        a.set_direction(v);
        vars.check_part("set " + label, 17, {a.direction});
        a.set_hspeed(v);
        a.set_vspeed(2.2f);
        vars.check("hv " + label, values_of(a));
        a.set_speed(v);
        vars.check("speed " + label, values_of(a));
        a.set_direction(v);
        vars.check("direction " + label, values_of(a));
        a.set_speed(0);
        a.set_direction(v);
        a.set_speed(3.3f);
        vars.check("both " + label, values_of(a));
    }
    a.set(30, 4);
    vars.check("motion_set", values_of(a));
    a.add(100, 1.5f);
    vars.check("motion_add", values_of(a));
    a.set(single::direction(5, 6, 50, 60), 2.5f);
    vars.check("towards", values_of(a));
    for (int i = 0; i < 40; i++) {
        const double d = i * 9.7 - 33;
        const std::string label = std::to_string(i);
        const Items& recorded = vars["trig " + label];
        if (recorded.size() < 6) continue;
        const double sine = recorded[2].number, cosine = recorded[3].number;
        vars.check("trig " + label, {lengthdir_x(3.7, d), lengthdir_y(3.7, d), sine, cosine,
                                     direction(1.5, 2.5, 1.5 + cosine * 40, 2.5 - sine * 40),
                                     distance(1.5, 2.5, 1.5 + cosine * 40.3, 2.5 - sine * 11)});
        a.set_direction(static_cast<float>(d));
        a.set_speed(1.7f);
        vars.check("polar " + label, {a.hspeed, a.vspeed, a.direction});
        a.set_hspeed(static_cast<float>(cosine * 2.2));
        a.set_vspeed(static_cast<float>(sine * 1.1));
        vars.check("cart " + label, {a.speed, a.direction, a.hspeed, a.vspeed});
    }

    Recording exact(cases + "probe/v0/expected/out.txt", score, "speeds");
    const float speeds[] = {1, 2, 0.5f, 1.7f, -1, 0};
    a = {};
    for (int k = -9; k < 18; k++) {
        for (int s = 0; s < 6; s++) {
            const std::string label = std::to_string(k) + " " + std::to_string(s);
            const float degrees = static_cast<float>(k * 45), speed = speeds[s];
            a.set_speed(0);
            a.set_direction(degrees);
            a.set_speed(speed);
            Items ours = values_of(a);
            for (const float value : {single::lengthdir_x(speed, degrees), single::lengthdir_y(speed, degrees),
                                      single::lengthdir_x(speed * 16, degrees / 2),
                                      single::lengthdir_y(speed * 16, degrees / 2)}) {
                ours.push_back(value);
            }
            exact.check("exact " + label, ours);
            a.set_hspeed(0);
            a.set_vspeed(0);
            a.set(degrees, speed);
            exact.check("motion_set " + label, values_of(a));
            a.add(static_cast<float>(k * 30), speed);
            exact.check("motion_add " + label, values_of(a));
        }
    }

    Recording cart(cases + "probe/v1/expected/out.txt", score, "speeds");
    const float parts[] = {-2, -1, -0.5f, 0, 0.5f, 1, 2};
    a = {};
    for (int k = 0; k < 7; k++) {
        for (int s = 0; s < 7; s++) {
            const std::string label = std::to_string(k) + " " + std::to_string(s);
            a.set_hspeed(parts[k]);
            a.set_vspeed(parts[s]);
            Items ours = values_of(a);
            for (const float value : {direction(0, 0, parts[k], parts[s]), distance(0, 0, parts[k], parts[s]),
                                      direction(100.1, 50.2, 100.1 + parts[k], 50.2 + parts[s])}) {
                ours.push_back(value);
            }
            cart.check("cart " + label, ours);
            a.set_direction(77);
            a.set_hspeed(0);
            a.set_vspeed(0);
            a.set_hspeed(parts[k]);
            cart.check("cart h " + label, values_of(a));
            a.set_speed(3);
            a.set_direction(123);
            a.set_speed(0);
            a.set_vspeed(parts[s]);
            a.set_hspeed(0);
            cart.check("cart v " + label, values_of(a));
        }
    }

    Recording still(cases + "probe/v2/expected/out.txt", score, "speeds");
    a = {};
    a.set_speed(0);
    a.set_direction(33);
    still.check("still", values_of(a));
    a.set_speed(2);
    still.check("again", values_of(a));
    a.set_hspeed(1);
    a.set_vspeed(1);
    a.set_hspeed(0);
    a.set_vspeed(0);
    still.check("stopped", {a.speed, a.direction});
    a.set_speed(2);
    still.check("goes", {a.hspeed, a.vspeed, a.direction});
    const std::pair<const char*, float> wraps[] = {
        {"wrap", 725.5f}, {"wrap back", -725.5f}, {"wrap 360", 360}, {"wrap small", -0.00001f}};
    for (const auto& [label, degrees] : wraps) {
        a.set_direction(degrees);
        still.check(label, {a.direction});
    }
}

// ProbeMotion: thirty instances that move for sixty steps.
void test_motion(const std::string& cases, Score& score) {
    Recording moves(cases + "probe/motion/expected/out.txt", score, "motion");
    for (int i = 0; i < 30; i++) {
        Motion motion;
        float x = static_cast<float>(8000 + i * 20 + 0.3), y = 8000.7f, friction = 0, gravity = 0, gravity_direction = 270;
        switch (i % 5) {
            case 0: motion.set_speed(1.7f); motion.set_direction(static_cast<float>(i * 13)); break;
            case 1: motion.set_hspeed(0.4f); motion.set_vspeed(-1.1f); gravity = 0.13f; break;
            case 2: motion.set_speed(3); motion.set_direction(static_cast<float>(i * 31)); friction = 0.17f; break;
            case 3: motion.set_speed(2); friction = -0.05f; gravity = 0.02f; gravity_direction = static_cast<float>(i * 7); break;
            case 4: motion.set_hspeed(-0.33f); friction = 0.01f; break;
        }
        for (int step = 1; step <= 60; step++) {
            const float x_before = x, y_before = y;
            if (step > 1) {
                motion.slow(friction);
                if (gravity != 0) motion.add(gravity_direction, gravity);
                x += motion.hspeed;
                y += motion.vspeed;
            }
            const std::string label = "move " + std::to_string(step) + " m" + std::to_string(i);
            Items ours = {x, y};
            for (const Item& value : values_of(motion)) ours.push_back(value);
            moves.check_part(label, 0, ours);
            moves.check_part(label, 7, {x_before, y_before});
        }
    }
}

// Texts and numbers that make no sense must not crash or hang us, whatever the answer is.
void test_nonsense() {
    Random random(1);
    const char letters[] = "0123456789999..--++eExX aAfFinfNaN\t\xC3";
    for (int i = 0; i < 100000; i++) {
        std::string text;
        for (int64_t left = random.below(12); left > 0; left--) text += letters[random.draw() % (sizeof letters)];
        bool found;
        leading_number(text, found);
        leading_whole_number(text, found);
        whole_text_number(text, found);

        const uint32_t bits[] = {random.draw(), random.draw()};
        float a, b;
        std::memcpy(&a, &bits[0], sizeof a);
        std::memcpy(&b, &bits[1], sizeof b);
        single::direction(a, b, b, a);
        single::angle_difference(a, b);
        Motion motion;
        motion.set(a, b);
        motion.add(b, a);
        motion.slow(a);
        motion.set_hspeed(b);
        fixed_text(static_cast<double>(a), static_cast<int>(random.below(9)) - 3, static_cast<int>(random.below(9)) - 3);
        exact_text(static_cast<double>(b));
    }
}

}  // namespace

int main(int count, char** arguments) {
    test_nonsense();
    const std::string cases = cases_of(count, arguments);
    if (cases.empty()) return 0;
    Score score;
    test_random(cases, score);
    test_shuffle(cases, score);
    test_math(cases, score);
    test_turning(score);
    test_texts(cases, score);
    test_fused(score);
    test_against_library(score);
    test_speeds(cases, score);
    test_motion(cases, score);
    return score.report() ? 1 : 0;
}
