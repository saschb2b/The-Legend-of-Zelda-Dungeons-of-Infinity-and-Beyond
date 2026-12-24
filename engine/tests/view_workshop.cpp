// What the workshop (view/workshop.h) reckons with: how much time there is before a picture, what fits into it, in which order the player can come to
// other rooms, and the floors that are painted in small portions.
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "draw_context.h"
#include "system_checks.h"
#include "view/ground_pieces.h"
#include "view/ground_work.h"
#include "view/skin_painter.h"
#include "view/spare_time.h"
#include "view/ways.h"

using namespace beyond;

namespace {

constexpr double kMillisecond = 0.001;

bool is_near(double number, double other) { return std::fabs(number - other) < 1e-6 + 0.02 * std::fabs(other); }

void test_pace() {
    WorkPace pace;
    const float first = pace.work_in(kMillisecond);
    check(first >= 50 && first <= 200, "before anything is measured a device counts as slow");
    for (int i = 0; i < 40; i++) pace.add(100, 100e-6);
    check(is_near(pace.work_in(kMillisecond), 1000), "a PC does what is counted");
    pace.add(100, 2);
    for (int i = 0; i < 60; i++) pace.add(100, 100e-6);
    check(is_near(pace.work_in(kMillisecond), 1000), "one long wait is soon forgotten");
    for (int i = 0; i < 60; i++) pace.add(100, 1500e-6);
    check(is_near(pace.work_in(kMillisecond), 1000 / 15.0), "one that is 15 times slower does so much less");
    pace.add(0, 1);
    check(is_near(pace.work_in(kMillisecond), 1000 / 15.0), "nothing done says nothing");
}

void test_spare_time() {
    constexpr double kPicture = SpareTime::kPicture, kReserve = 0.002;
    const auto after = [](double busy, double longest) {
        SpareTime spare;
        for (int i = 0; i < 8; i++) spare.pass(busy);
        return spare.left(longest);
    };
    check(is_near(after(3 * kMillisecond, kPicture), kPicture - 0.005), "a fast device has the rest of its picture");
    check(after(3 * kMillisecond, 0.05) > 0.04, "and more where a picture may take longer");
    check(is_near(after(20 * kMillisecond, kPicture), 2 * kPicture - 0.022), "one that shows 30 a second has the rest of two");
    check(is_near(after(40 * kMillisecond, kPicture), 3 * kPicture - 0.042), "and one that shows 20 that of three");
    for (double busy = 0; busy < 0.1; busy += 0.0007) {
        const double left = after(busy, kPicture), whole = std::ceil((busy + kReserve + SpareTime::kLeast) / kPicture - 1e-9) * kPicture;
        if (left < SpareTime::kLeast || busy + left > whole) {
            check(false, "a picture that takes " + std::to_string(busy) + " seconds would come later");
            break;
        }
    }
    SpareTime spare;
    for (int i = 0; i < 8; i++) spare.pass(i % 5 == 0 ? 0.03 : 0.004);
    check(is_near(spare.busy(), 0.004), "a single long picture does not count");
    spare.begin(0.005);
    check(is_near(spare.busy(), 0.009), "but the steps before the next one do");
    spare.begin(0.050);
    check(is_near(spare.left(kPicture), 4 * kPicture - 0.056), "and after long ones nothing makes it come even later");
}

// Four rooms in a row, one door between each two, and a hole in the wall that the second one has to the fourth.
void test_ways() {
    std::vector<Way> ways;
    const auto join = [&](int one, int other, double x, double y, double detour = 0) {
        ways.push_back({one, other, x - 8, y, x + 8, y, detour});
        ways.push_back({other, one, x + 8, y, x - 8, y, detour});
    };
    join(1, 2, 256, 128);
    join(2, 3, 512, 128);
    join(3, 4, 768, 128);
    join(2, 4, 384, 16, 2000);
    const auto order = [&](int here, double x, double y, int doors) {
        std::string text;
        for (const Reached& room : rooms_by_way(ways, here, x, y, doors)) text += (text.empty() ? "" : " ") + std::to_string(room.room);
        return text;
    };
    check_same(order(1, 100, 128, 6), std::string("2 3 4"), "from the first room, one after the other");
    check_same(order(1, 100, 128, 1), std::string("2"), "through one door");
    check_same(order(2, 500, 128, 6), std::string("3 1 4"), "the nearest door first");
    check_same(order(2, 270, 128, 6), std::string("1 3 4"), "wherever he stands");
    check_same(order(2, 500, 128, 1), std::string("3 1 4"), "a hole counts as one door, but as a long way");
    check_same(order(7, 0, 0, 6), std::string(), "a room without doors leads nowhere");
    const std::vector<Reached> rooms = rooms_by_way(ways, 2, 500, 128, 6);
    check(is_near(rooms[0].far, 4) && rooms[0].doors == 1, "he is told how far the door is");
    check(rooms[2].doors == 2 && is_near(rooms[2].far, 4 + 16 + 240), "and that the last one of a way is so much farther");
}

// Everything that a texture holds. It has to be drawn on a surface first.
std::vector<uint8_t> read_texture(Graphics& graphics, int texture) {
    const int width = graphics.width(texture), height = graphics.height(texture), surface = graphics.add_surface(width, height);
    std::vector<uint8_t> pixels(static_cast<size_t>(width * height) * 4);
    graphics.copy(surface, 0, 0, texture, {0, 0, width, height});
    graphics.read(surface, {0, 0, width, height}, pixels.data());
    graphics.remove_texture(surface);
    return pixels;
}

void test_floors(Graphics& graphics, bool leaves) {
    static const Grit grit;
    constexpr int kPortion = 500;  // texels
    GroundPlan plan = GroundPieces::plan();
    GroundPainter alone(plan, grit, leaves ? SkinPainter::kBestFine : SkinPainter::kLightFine, !leaves);
    while (alone.step()) {}
    const std::vector<uint8_t>& whole = alone.picture().rgba;

    GroundModel models[2];
    int portions = 0;
    {
        GroundWork work(graphics, grit, leaves);
        work.add(true, plan);
        int parts = 0;
        while (work.find_form(true, models[1])) parts++;
        const GroundForm form = find_form(plan, GroundUse(plan));
        check(parts > 0 && work.plan(true) && !work.plan(false) && models[1].form.columns == plan.columns && models[1].form.heights == form.heights && models[1].form.cloth == form.cloth,
              "how a floor is formed is known before it is painted");
        bool at_once = true;
        for (; work.step(models, kPortion); portions++) at_once = at_once && !models[0].paint && !models[1].paint == !models[1].sum;
        check(at_once, "a floor comes as a whole");
    }
    GroundModel& model = models[1];
    check(portions > 20, "in many portions: " + std::to_string(portions));
    check(model.shown == 1 && model.sum && model.paint && model.texture, "it is to be seen when it is done");
    check(model.picture.rgba == whole, "and looks as if it were painted at once");
    std::vector<uint8_t> pixels = read_texture(graphics, model.paint);
    for (size_t at = 3; at < pixels.size(); at += 4) pixels[at] = static_cast<uint8_t>(255 - pixels[at]);
    check(pixels == whole, "all of it is in its texture");

    // Now it has a hole.
    const uint64_t sum = model.sum;
    const int width = plan.width();
    const auto alpha = [&](int x, int y) { return pixels[static_cast<size_t>(y * width + x) * 4 + 3]; };
    for (int at = 0; at < 8 * 8; at++) plan.grounds[static_cast<size_t>((at / 8 + 8) * width + at % 8 + 8)] = GroundStyle::kNothing;
    model.leave_out(graphics, plan);
    pixels = read_texture(graphics, model.paint);
    check(alpha(12, 12) == 0 && alpha(24, 12) > 200, "the old floor is gone at once where none is now");
    {
        GroundWork work(graphics, grit, leaves);
        work.add(true, plan);
        while (!work.paints()) work.step(models, kPortion);
        for (int i = 0; i < 3; i++) work.step(models, kPortion);
        check(model.sum == sum, "and stays where one is until the new one is done");

        GroundPainter other(plan, grit, leaves ? SkinPainter::kBestFine : SkinPainter::kLightFine, !leaves);
        while (other.step()) {}
        GroundWork next(graphics, grit, leaves);
        next.take(true, work);
        check(!work.plan(true) && next.plan(true) && work.step(models) == 0, "another room can go on with that one");
        while (next.step(models, kPortion)) {}
        check(model.sum != sum && model.picture.rgba == other.picture().rgba, "and gets all of it");
    }
    const auto paint_softly = [&](GroundModel& at) {
        GroundWork work(graphics, grit, leaves);
        work.add(&at == &model, plan);
        while (work.step(models, 0, true)) {}
    };
    paint_softly(model);
    check(model.sum != sum && model.shown == 1, "one that takes the place of another does not come softly");
    paint_softly(models[0]);
    check(models[0].paint && models[0].shown == 0, "but the first one does");
    for (const GroundModel& one : models) one.remove(graphics);
}

// Somebody comes into a room before its floors are painted.
void test_seen_floors(Graphics& graphics, bool leaves) {
    static const Grit grit;
    constexpr int kPortion = 1000, kTop = 40, kBottom = 70, kTimes = 8;  // texels, rows of pixels, and pieces one below the other
    GroundPlan plan = GroundPieces::plan();
    const int width = plan.width();
    plan.rows *= kTimes;
    plan.drawn.assign(static_cast<size_t>(width * plan.height()), 0xff000000);
    for (size_t at = plan.grounds.size(); at < plan.drawn.size(); at++) plan.grounds.push_back(plan.grounds[at - static_cast<size_t>(width)]);
    plan.bare.assign(static_cast<size_t>(plan.columns * plan.rows), 1);
    plan.most = plan.bare;
    plan.walls.assign(static_cast<size_t>((plan.columns + 2) * (plan.rows + 2)), 0);
    plan.ways = plan.walls;

    GroundModel first[2], second[2];
    auto work = std::make_unique<GroundWork>(graphics, grit, leaves);
    for (const bool upper : {false, true}) work->add(upper, plan);
    work->begin_with(kTop, kBottom);
    while (!first[1].paint && work->step(first, kPortion, true)) {}
    check(first[0].paint && first[1].paint && !first[0].sum && !first[1].sum, "what he sees of both floors comes before the rest of one");
    const auto shows = [&](const GroundModel& model, int top, int bottom) { return model.rows.top == top && model.rows.bottom >= bottom && model.rows.bottom < plan.height(); };
    check(shows(first[0], kTop, kBottom) && shows(first[1], kTop, kBottom) && work->shows_part(false) && work->shows_part(true), "that is shown, and nothing else");
    check(first[0].shown == 0 && first[1].shown == 0 && !first[0].has_skin() && !first[0].texture, "it appears softly, and has no skin yet");
    const std::vector<uint8_t> begun = read_texture(graphics, first[1].paint);

    // Some of the tiles change, so there is another room in its place. It goes on.
    const int paint = first[1].paint;
    first[1].shown = 0.5f;
    {
        auto next = std::make_unique<GroundWork>(graphics, grit, leaves);
        for (const bool upper : {false, true}) {
            next->take(upper, *work);
            second[upper].take(first[upper]);
        }
        work = std::move(next);
    }
    const GroundPainter::Lines& rows = second[1].rows;
    int steps = 0;
    bool grows = true;
    for (GroundPainter::Lines before = rows; work->step(second, kPortion, true); before = rows) {
        grows = grows && rows.top <= before.top && rows.bottom >= before.bottom;
        steps += rows.bottom > before.bottom;
    }
    check(grows && steps > 2 && second[0].sum && second[1].sum && rows.top == 0 && rows.bottom == plan.height(), "and more and more is shown, until all of it is there");
    check(second[1].paint == paint && second[1].texture && second[1].shown == 0.5f && !first[1].paint, "in the same texture, and what has appeared does not appear again");
    const std::vector<uint8_t> whole = read_texture(graphics, second[1].paint);
    const auto line = [&](const std::vector<uint8_t>& pixels, int at) { return pixels.begin() + static_cast<ptrdiff_t>(at * width * 4); };
    check(std::equal(line(begun, kTop), line(begun, kBottom), line(whole, kTop)), "what was there first stays as it is");

    // One that has a floor keeps it until the new one is done.
    const uint64_t sum = second[1].sum;
    for (size_t at = 0; at < plan.grounds.size() / 2; at++) plan.grounds[at] = GroundStyle::kNothing;
    work->add(true, plan);
    work->begin_with(kTop, kBottom);
    bool stays = true;
    while (work->step(second, kPortion, true)) stays = stays && (!work->shows_part(true)) && (second[1].sum != sum || second[1].paint == paint);
    check(stays && second[1].sum != sum && second[1].paint != paint && second[1].shown == 1, "an old floor stays until all of the new one is there");
    // And one that goes away in the middle of it leaves nothing.
    work->add(false, plan);
    work->begin_with(kTop, kBottom);
    GroundModel third[2];
    while (!third[0].paint && work->step(third, kPortion)) {}
    check(third[0].paint && third[0].shown == 1, "where he waits for it, it is there at once");
    for (const GroundModel* const models : {first, second, third}) models[0].remove(graphics), models[1].remove(graphics);
}

}  // namespace

int main() {
    test_pace();
    test_spare_time();
    test_ways();
    if (!test::open_context(320, 240)) return 1;
    {
        Graphics graphics;
        std::string error;
        check(graphics.start(test::find, error), "OpenGL works" + error);
        // The first time others are made that stay.
        const auto count = [] { return test::calls["GenTextures"] - test::calls["DeleteTextures"]; };
        const auto test_all = [&] {
            for (const bool leaves : {false, true}) test_floors(graphics, leaves), test_seen_floors(graphics, leaves);
        };
        test_all();
        const int before = count();
        test_all();
        check_same(count(), before, "no texture is left over");
        graphics.stop();
    }
    test::close_context();
    return result();
}
