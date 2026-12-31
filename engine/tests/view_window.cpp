// What a window of another shape than the game's picture shows around it (view/fitting.h, camera.h, window_picture.h): that picture stays exactly as it
// is, and nothing beside it is left out or drawn twice.
#include "view/window_picture.h"

#include <algorithm>
#include <cmath>

#include "draw_context.h"
#include "system_checks.h"
#include "view/atlas.h"
#include "view/lens.h"
#include "view/room_slide.h"
#include "view/shader_tools.h"

using namespace beyond;

namespace {

struct Shape {
    const char* name;
    int width, height, top = -1;  // where the game's picture begins, if that is not in the middle
};
constexpr Shape kShapes[] = {
    {"4:3", 640, 480},    {"4:3, large", 1920, 1440}, {"3:2", 2256, 1504},   {"16:10", 1280, 800},      {"16:9", 1280, 720},  {"16:9, large", 3840, 2160}, {"21:9", 1720, 720},
    {"32:9", 2560, 720},  {"1:1", 720, 720},          {"8:9", 2560, 2880},   {"5:4", 1280, 1024},       {"9:16", 720, 1280},  {"9:20", 1080, 2400},        {"20:9", 2400, 1080},
    {"6:5", 2160, 1800},  {"nearly 4:3", 1366, 1024}, {"odd", 1001, 777},          {"three screens", 5760, 1080}, {"9:20, over its buttons", 1080, 2400, 141},
    {"a phone that is folded", 904, 2316}, {"an older one", 840, 2260}, {"that one, over its buttons", 840, 2260, 90}, {"1:3", 400, 1200}, {"1:4", 300, 1200}, {"1:8", 200, 1600}, {"8:1", 1600, 200},
};

// The largest picture of 4:3 in its middle, as the game places it, or a smaller one.
Placing placed(const Shape& shape, double part = 1) {
    const int high = static_cast<int>(std::min(shape.height, shape.width * 3 / 4) * part), wide = static_cast<int>(std::lround(high * 4 / 3.0));
    return {{shape.width, shape.height}, (shape.width - wide) / 2, shape.top < 0 ? (shape.height - high) / 2 : shape.top, {wide, high}};
}

// At every tenth of the way, the corners of the floor and the tops of the walls have only moved together.
// A travelling eye changes even the distances between them.
void test_door() {
    for (const Shape& shape : kShapes) {
        const Placing placing = placed(shape);
        TiltedCamera window;
        window.show_beside(sides_of(placing, fit_to(placing.shown, Quality::kFull, steps_in(placing.shown)).scene));
        for (const auto& step : {Area{256, 0}, Area{-256, 0}, Area{0, 240}, Area{0, -240}}) {
            constexpr double x = 768, y = 1296;
            const RoomSlide slide = RoomSlide::through(x, y, x + step.x, y + step.y, false);
            for (double speed : {4.0, 8.0}) {
                const auto dark = [&](double step) { return slide.darkness(0.5 + step * speed / std::fabs(slide.across + slide.down), speed, 0); };
                check(dark(-10) < 1e-6 && dark(-1) > 1 - 1e-6 && dark(0) == 1 && dark(1) > 1 - 1e-6 && dark(13) < 1e-6, "change rooms only in the dark");
            }
            double worst = 0;
            for (int tenth = 0; tenth <= 10; tenth++) {
                const double t = tenth / 10.0, gone = RoomSlide::ease(t);
                const Area a = slide.clip(window, shape.width, shape.height, false, gone), b = slide.clip(window, shape.width, shape.height, true, gone);
                if (tenth == 5) {
                    const double middle = step.x ? (window.sides().left + 128) / window.width() : (window.sides().top + 112) / window.height();
                    check(std::fabs(slide.edge(window, gone) - middle) < 1e-6, "the middle of the stage, even over the buttons");
                }
                check(a.width * a.height + b.width * b.height == shape.width * shape.height &&
                      (a.x + a.width == b.x || b.x + b.width == a.x || a.y + a.height == b.y || b.y + b.height == a.y), "the two rooms meet");
                for (const bool next : {false, true}) {
                    const double left = x + (next ? step.x : 0), top = y + (next ? step.y : 0), rim = next ? 0.3 : 1.0;
                    TiltedCamera still = window;
                    still.look_at(left, top);
                    still.aim(rim);
                    const TiltedCamera moving = slide.eye(window, next, gone, rim);
                    if (gone == (next ? 1 : 0)) check(still.same_projection(moving), "the first and last pictures are the standing ones");
                    const double by = (next ? 1 : 0) - gone;
                    for (double column : {left, left + 256}) {
                        for (double row : {top, top + 224}) {
                            for (double z : {-22.0, 0.0, 34.0, 98.0}) {
                                const auto before = still.project(column, row, z), now = moving.project(column, row, z);
                                worst = std::max({worst, std::fabs(now.x - before.x - by * step.x), std::fabs(now.y - before.y - by * step.y * 224 / 240), std::fabs(now.size - before.size)});
                            }
                        }
                    }
                }
            }
            check(worst < 1e-6, std::string(shape.name) + ": a room keeps its shape, off by " + std::to_string(worst));
        }
    }
}

// Every place that the game's picture shows is where it is without a window around it, wherever the camera is and over whatever rim.
void test_same_picture() {
    for (const Shape& shape : kShapes) {
        for (const double part : {1.0, 0.7}) {
            const Placing placing = placed(shape, part);
            const Fitting fitting = fit_to(placing.shown, Quality::kFull, steps_in(placing.shown));
            const TiltedCamera::Sides sides = sides_of(placing, fitting.scene);
            double worst = 0;
            for (const double rim : {0.0, 0.4, 1.0}) {
                TiltedCamera plain, wide;
                plain.x = 768, plain.y = 1312;
                plain.aim(rim);
                wide.show_beside(sides);
                wide.look_at(768, 1312);
                wide.aim(rim);
                for (double x = 700; x <= 1100; x += 40) {
                    for (double y = 1280; y <= 1560; y += 40) {
                        for (const double z : {-16.0, 0.0, 40.0}) {
                            const TiltedCamera::Point one = plain.project(x, y, z), other = wide.project(x, y, z);
                            worst = std::max({worst, std::fabs(one.x + sides.left - other.x), std::fabs(one.y + sides.top - other.y), std::fabs(one.size - other.size) * 100});
                            const TiltedCamera::Point game = wide.in_game(768, 1312, x, y, z);
                            worst = std::max({worst, std::fabs(one.x - game.x), std::fabs(one.y - game.y)});
                        }
                    }
                }
            }
            check(worst < 1e-6, shape.name);
            // What the camera shows reaches the edges of the window, but for the darkest part of an endless one, and not a whole pixel of the scene further.
            const double pixel = 256.0 / fitting.scene.width, right = std::min((placing.window.width - placing.left - placing.shown.width) * 256.0 / placing.shown.width, 520.0);
            const double low = std::min((placing.window.height - placing.top - placing.shown.height) * 224.0 / placing.shown.height, 520.0), high = std::min(placing.top * 224.0 / placing.shown.height, 280.0);
            check(sides.right >= right - 0.01 * pixel && sides.right < right + pixel && sides.bottom >= low - 0.01 * pixel && sides.bottom < low + pixel, "and it fills the window");
            check(sides.top >= high - 0.01 * pixel && sides.top < high + pixel, "also above it, but never up to the horizon");
        }
    }
    check(sides_of(placed(kShapes[0]), {640, 480}) == TiltedCamera::Sides(), "a window of the same shape shows nothing else");
    check(sides_of({{100, 100}, 0, 0, {0, 0}}, {640, 480}) == TiltedCamera::Sides(), "nor does one without a picture");
}

// Without sides nothing is different to the last bit.
void test_nothing_beside() {
    TiltedCamera plain, other;
    plain.x = other.x = 300.25;
    plain.y = other.y = 1000.5;
    plain.aim(0.3);
    other.show_beside({});
    other.aim(0.3);
    bool same = true;
    for (int i = 0; i < 16; i++) {
        same = same && plain.projection().at[i] == other.projection().at[i] && plain.ground().at[i] == other.ground().at[i] && plain.flat().at[i] == other.flat().at[i];
    }
    check(same && plain.north() == other.north() && plain.south() == other.south() && plain.west() == other.west() && plain.east() == other.east(), "without anything beside it the camera is the same");
    const Rectangle own = other.own_part();
    check(own.left == 0 && own.top == 0 && own.right == 1 && own.bottom == 1, "and all of its picture is the game's");
}

// The rows and columns of the floor that it says it shows are those whose places are in its picture. In a window that shows nothing else, what lies
// beside the game's picture in the distance does not count, as ever.
void test_reach() {
    for (const Shape& shape : kShapes) {
        TiltedCamera camera;
        camera.show_beside(sides_of(placed(shape), {1024, 896}));
        camera.look_at(256, 512);
        camera.aim(0);
        const double middle = camera.middle();
        const bool rows = std::fabs(camera.project(middle, camera.north(), 0).y) < 0.01 && std::fabs(camera.project(middle, camera.floor(), 0).y - camera.height()) < 0.01;
        const bool columns = camera.sides() == TiltedCamera::Sides() ? camera.west() == camera.x && camera.east() == camera.x + camera.width() :
            camera.project(camera.west(), camera.north(), 0).x < 0.01 && camera.project(camera.east(), camera.north(), 0).x > camera.width() - 0.01;
        check(rows && columns, shape.name);
    }
}

// The place that it says is shown somewhere is shown there, and what stands beside the picture is far enough from it.
void test_places() {
    for (const Shape& shape : kShapes) {
        const Placing placing = placed(shape);
        TiltedCamera camera;
        camera.show_beside(sides_of(placing, {1024, 896}));
        camera.look_at(256, 512);
        camera.aim(0.5);
        double worst = 0;
        for (const double height : {-190.0, 0.0, 34.0}) {
            for (double x = 0; x <= camera.width(); x += camera.width() / 4) {
                for (double y = 0; y <= camera.height(); y += camera.height() / 4) {
                    const TiltedCamera::Place place = camera.place_at(x, y, height);
                    const TiltedCamera::Point at = camera.project(place.x, place.y, height);
                    worst = std::max({worst, std::fabs(at.x - x), std::fabs(at.y - y)});
                }
            }
        }
        check(worst < 1e-6, shape.name);
        const TiltedCamera::Sides sides = camera.sides();
        const double all = (1 + (sides.left + sides.right) / TiltedCamera::kWidth) * (1 + (sides.top + sides.bottom) / TiltedCamera::kHeight);
        check(std::fabs(camera.times() / all - 1) < 0.02 && camera.x - camera.aside(0) < camera.west(), "so many times as large, and nothing beside it is seen");
    }
    check(TiltedCamera().aside(20) == 20 && TiltedCamera().times() == 1, "in the game's own picture it is as far as one says");
}

// What stands in the picture and goes up as far as it says ends at an edge of it, and nowhere before that. What stands beside it is never seen.
void test_tops() {
    for (const Shape& shape : kShapes) {
        TiltedCamera camera;
        camera.show_beside(sides_of(placed(shape), {1024, 896}));
        camera.look_at(256, 512);
        camera.aim(1);
        const auto inside = [&](double x, double y, double height) {  // so far from the nearest edge that it can reach
            const TiltedCamera::Point at = camera.project(x, y, height);
            return std::min({at.x, camera.width() - at.x, at.y});
        };
        bool is_right = true;
        int seen = 0;
        for (double x = 206; x <= 562; x += 17) {
            for (double y = 472; y <= 736; y += 24) {
                const double high = camera.top_over(x, y);
                const bool is_seen = inside(x, y, 0) > 0;
                seen += is_seen;
                is_right = is_right && (is_seen ? high > 0 && std::fabs(inside(x, y, high)) < 0.01 && inside(x, y, high * 0.99) > 0 : high == 0);
            }
        }
        check(is_right && seen > 150, shape.name);
    }
}

// The flat pictures of the floors show as much of them as the camera does where it is not dark yet, and on both sides the same. None of them lies over
// another one, or over what is below them on their canvas.
void test_flat_pictures() {
    constexpr double kDark = 384, kDarkAbove = 512;
    for (const Shape& shape : kShapes) {
        const TiltedCamera::Sides sides = sides_of(placed(shape), {1024, 896});
        TiltedCamera camera;
        camera.show_beside(sides);
        camera.look_at(256, 512);
        camera.aim(0);
        Atlas atlas;
        atlas.show_beside(sides);
        atlas.look_at(256, 512);
        const double left = 256 - static_cast<double>(atlas.above.left), right = static_cast<double>(atlas.above.right) - 512;
        check(left >= std::min(256 - camera.west(), kDark) && right >= left && right <= left + 32, shape.name);
        check(static_cast<double>(atlas.above.top) <= std::max(camera.north(), 512 - kDarkAbove) && static_cast<double>(atlas.above.bottom) >= camera.floor(), "and all of its rows");
        std::vector<Area> parts{{0, Atlas::kRoofsTop, Atlas::kCanvasWidth, Atlas::kCanvasHeight - Atlas::kRoofsTop}};
        for (int place = 0; place < Atlas::kPlaces; place++) parts.push_back(atlas.area(static_cast<Atlas::Place>(place)));
        bool is_apart = true;
        for (size_t i = 0; i < parts.size(); i++) {
            const Area& one = parts[i];
            is_apart = is_apart && one.x >= 0 && one.y >= 0 && one.x + one.width <= atlas.canvas_width() && one.y + one.height <= atlas.canvas_height();
            for (size_t j = 0; j < i; j++) {
                const Area& other = parts[j];
                is_apart = is_apart && (one.x >= other.x + other.width || other.x >= one.x + one.width || one.y >= other.y + other.height || other.y >= one.y + one.height);
            }
        }
        check(is_apart, "each of them has a place of its own");
    }
}

// The lines of the cells go from one edge of the window to the other, and the game's picture has the same ones as by itself.
void test_lines() {
    for (const Shape& shape : kShapes) {
        const Placing placing = placed(shape);
        const std::vector<WindowLine> lines = lines_of(placing.window.width, placing.left, placing.shown.width, 16);
        int own = 0;
        bool rises = true;
        for (size_t i = 0; i < lines.size(); i++) {
            own += lines[i].there >= 0 && lines[i].there <= 1;
            rises = rises && (i == 0 || (lines[i].at > lines[i - 1].at && lines[i].there > lines[i - 1].there));
            const double at = placing.left + static_cast<double>(lines[i].there) * placing.shown.width;
            check(std::fabs(at / placing.window.width - static_cast<double>(lines[i].at)) < 1e-5, "a line is at the same place of both pictures");
        }
        check(own == 17 && rises && lines.front().at == 0 && lines.back().at == 1, shape.name);
    }
    // In a window of 1600 x 1 the picture is a pixel wide
    const std::vector<WindowLine> few = lines_of(1600, 799, 1, 16);
    check(few.size() == 7 * 16 + 1 && few.front().at == 0 && few.back().at == 1 && few.front().there == -799 && few.back().there == 801, "as many cells as anybody can see, up to its edges");
    check(lines_of(1600, 800, 0, 16).size() == 7 * 16 + 1, "and no more if nothing of the picture is left");
}

struct Canvas {
    Graphics& graphics;
    std::vector<uint32_t> pixels(int surface) const {
        std::vector<uint32_t> all(static_cast<size_t>(graphics.width(surface) * graphics.height(surface)));
        graphics.read(surface, {0, 0, graphics.width(surface), graphics.height(surface)}, reinterpret_cast<uint8_t*>(all.data()));
        return all;
    }
};

// Everything around the game's picture is drawn once.
void test_pieces(Graphics& graphics) {
    constexpr uint32_t kWhite = 0xffffffff, kHalf = 0x80000000;
    const int copy = graphics.add_surface(100, 90);
    for (const Placing& placing : {Placing{{100, 90}, 0, 8, {100, 75}}, Placing{{100, 90}, 20, 0, {60, 90}}, Placing{{100, 90}, 10, 20, {64, 48}}}) {
        WindowPicture window(graphics);
        window.fit(placing, placing.shown, true, false);
        check(window.is_there(), "it is there");
        window.begin();
        graphics.clear(kWhite);
        window.end();
        window.cover(kHalf);
        const auto shown = [&] {
            graphics.set_target(copy);
            graphics.clear(0);
            graphics.set_blending(false);
            window.show({0, 0, 100, 90}, placing);
            graphics.set_blending(true);
            graphics.reset_target();
            return Canvas{graphics}.pixels(copy);
        };
        const std::vector<uint32_t> pixels = shown();
        int wrong = 0;
        for (int y = 0; y < 90; y++) {
            for (int x = 0; x < 100; x++) {
                const bool is_game = x >= placing.left && x < placing.left + placing.shown.width && y >= placing.top && y < placing.top + placing.shown.height;
                const int red = static_cast<int>(pixels[static_cast<size_t>(y * 100 + x)] & 255);
                wrong += is_game ? red != 255 : std::abs(red - 127) > 1;
            }
        }
        check(wrong == 0, "what covers it lies over every pixel around the game's picture once");
        window.begin();
        darken_beside(graphics, placing, Placing::most(), window.all());
        window.end();
        const std::vector<uint32_t> dark = shown();
        check(std::all_of(dark.begin(), dark.end(), [](uint32_t pixel) { return pixel >> 24 == 255; }), "it stays opaque, so nothing below it comes through");
        const Rectangle game = window.game_part();
        check(std::fabs(game.left * 100 - static_cast<float>(placing.left)) < 0.001f && std::fabs(game.bottom * 90 - static_cast<float>(placing.top + placing.shown.height)) < 0.001f, "and it knows where that is");
        window.fit(placing, placing.shown, false, false);
        check(!window.is_there() && window.game_part().right == 1, "nobody sees it any more");
        window.close();
    }
    graphics.remove_texture(copy);
}

// A phone is turned, and the script lays the game's picture somewhere else than the view has expected. What is around it goes along.
void test_turn(Graphics& graphics) {
    constexpr uint32_t kWhite = 0xffffffff, kBlack = 0xff000000, kRed = 0xff0000ff;
    const Placing expected{{60, 120}, 0, 40, {60, 45}}, told{{60, 120}, 0, 10, {60, 45}}, smaller{{60, 120}, 10, 10, {40, 30}};
    const int copy = graphics.add_surface(60, 120);
    WindowPicture window(graphics);
    window.fit(expected, expected.shown, true, false);
    window.begin();
    graphics.clear(kWhite);
    put_part(graphics, graphics.plain().texture, {0, 85, 60, 95}, {0, 0, 0, 0}, kRed);  // right below the game's picture
    window.end();
    const auto shown = [&](const Placing& now) {
        graphics.set_target(copy);
        graphics.clear(kRed);
        window.show({0, 0, 60, 120}, now);
        graphics.reset_target();
        return Canvas{graphics}.pixels(copy);
    };
    const auto at = [](const std::vector<uint32_t>& pixels, int x, int y) { return pixels[static_cast<size_t>(y * 60 + x)]; };
    const std::vector<uint32_t> before = shown(expected), after = shown(told), less = shown(smaller);
    check(at(before, 30, 87) == kRed && at(before, 30, 93) == kRed && at(before, 30, 100) == kWhite, "what is around the picture lies where it was drawn");
    check(at(after, 30, 5) == kWhite && at(after, 30, 57) == kRed && at(after, 30, 63) == kRed && at(after, 30, 75) == kWhite, "and goes along with the picture");
    check(at(after, 30, 95) == kBlack, "where it has nothing it is black, whatever was there before");
    check(at(less, 5, 60) == kBlack && at(less, 30, 43) == kRed && at(less, 30, 55) == kWhite, "it also becomes smaller with it");
    window.close();
    graphics.remove_texture(copy);
}

// Where the camera shows no more all is black, and it gets there softly.
void test_end(Graphics& graphics) {
    constexpr double kEach = 48 / TiltedCamera::kHeight;
    constexpr int kHighest = 600;
    const int copy = graphics.add_surface(64, kHighest);
    WindowPicture window(graphics);
    const auto lights = [&](const Placing& placing, const TiltedCamera::Sides& sides, bool full = false) {
        window.fit(placing, placing.shown, true, false);
        window.begin();
        graphics.clear(0xffffffff);
        darken_beside(graphics, placing, sides, window.all(), 1, full);
        window.end();
        graphics.set_target(copy);
        graphics.set_blending(false);
        window.show({0, 0, 64, static_cast<float>(placing.window.height)}, placing);
        graphics.set_blending(true);
        graphics.reset_target();
        return [pixels = Canvas{graphics}.pixels(copy), top = placing.top](double beside) {  // so many pixels of the game above its picture, or below it
            const double row = (beside > 0 ? top : top + 48) - beside * kEach;
            return static_cast<int>(pixels[static_cast<size_t>(row) * 64 + 32] & 255);
        };
    };
    const Placing high{{64, kHighest}, 0, 252, {64, 48}};
    const auto light = lights(high, Placing::most());
    check(light(290) == 0 && light(1000) == 0 && light(-530) == 0, "nothing is seen where the camera ends");
    check(light(230) > 40 && light(-470) > 40 && light(262) > 5 && light(262) < 40, "and it does not end at an edge");
    // The camera has not looked as far as the window has become, or it was turned and shows nothing there.
    const auto pulled = lights(high, {0, 100, 0, 0});
    check(pulled(110) == 0 && pulled(290) == 0 && pulled(80) > 5 && pulled(80) < light(80) - 20 && pulled(50) == light(50), "nor where it has not looked yet");
    check(pulled(-1) > 150 && pulled(-16) == 0 && pulled(-400) == 0, "all is black where it shows nothing at all, but for a soft edge");
    const Placing lower{{64, 248}, 0, 100, {64, 48}};
    const double all = 100 / kEach;  // on both sides
    const auto whole = lights(lower, {0, all, 0, all}), nearly = lights(lower, {0, all - 0.5, 0, all - 3});
    check(whole(all - 5) > 40 && whole(5 - all) > 40 && nearly(all - 5) == whole(all - 5), "and a picture that reaches the edge of the window stays as it is there");
    check(nearly(5 - all) < whole(5 - all) && nearly(20 - all) == whole(20 - all), "the light only goes out over a few pixels where a few are missing");
    const auto full_high = lights(high, Placing::most(), true), full_whole = lights(lower, {0, all, 0, all}, true);
    check(full_whole(all - 5) == 255 && full_whole(5 - all) == 255, "in full extended view the live surroundings keep all of their light");
    check(full_high(230) == 255 && full_high(-470) == 255 && full_high(262) > 40 && full_high(262) < 200 && full_high(290) == 0 && full_high(-530) == 0, "and still fade softly to black where the camera ends");
    window.close();
    graphics.remove_texture(copy);
}

// In full extended view, tall displays (like 8:9 DualUp) keep the upper and lower extensions sharp instead of blurring them out.
void test_full_focus() {
    const Lens::Rows plain;
    const Lens::Rows same_wide = Lens::within({213, 0, 213, 0}, plain, true);
    check(same_wide.first == plain.first && same_wide.last == plain.last && same_wide.way == plain.way, "wide screens keep the exact same focus rows");
    const auto one_more = Lens::within({0, 1, 0, 0}, plain, true);
    check(std::abs(one_more.first - plain.first) < 0.01 && std::abs(one_more.last - plain.last) < 0.01, "one more row at the top makes no jump in focus");
    const TiltedCamera::Sides dualup{0, 56, 0, 56};
    const Lens::Rows framed = Lens::within(dualup, plain, false), full = Lens::within(dualup, plain, true);
    check(framed.first > 0.30 && framed.last < 0.72, "framed mode focuses on the 4:3 stage");
    check(full.first <= 0.08 && full.last >= 0.92 && full.way > 0.15, "full mode keeps the tall screen sharp almost to its edges");
}

// What a script lays over the whole picture is found again, and nothing else is.
void test_covers(Graphics& graphics) {
    const Rectangle picture{300, 200, 556, 424};
    const auto fill = [&](const Rectangle& to, uint32_t colour) {
        const Graphics::Plain plain = graphics.plain();
        Vertex* const corner = graphics.quads(1, plain.texture);
        corner[0] = {to.left, to.top, colour, plain.u, plain.v};
        corner[1] = {to.right, to.top, colour, plain.u, plain.v};
        corner[2] = {to.right, to.bottom, colour, plain.u, plain.v};
        corner[3] = {to.left, to.bottom, colour, plain.u, plain.v};
    };
    graphics.begin_recording();
    fill(picture, 0x40000000);
    fill({300, 200, 555.5f, 423.5f}, 0xff0000ff);
    fill({298, 190, 600, 500}, 0x80ffffff);
    fill({300, 200, 556, 300}, 0xff000000);  // half of it
    fill(picture, 0x00ffffff);               // nothing
    graphics.set_blend_mode(1);
    fill(picture, 0xffffffff);
    graphics.set_blend_mode(0);
    const Graphics::Recording recording = graphics.end_recording();
    std::vector<uint32_t> colours;
    graphics.add_covers(recording, picture, colours);
    check(colours == std::vector<uint32_t>{0x40000000, 0xff0000ff, 0x80ffffff}, "the colours that cover all of it, in their order");
    graphics.release_recordings();
}

}  // namespace

void test_was_turned() {
    check(was_turned({540, 1200}, {1200, 540}) && was_turned({1160, 480}, {540, 1010}), "a phone is turned, also in a browser, where its window is another one then");
    check(!was_turned({800, 600}, {1067, 600}) && !was_turned({540, 1010}, {540, 1100}), "a window that somebody pulls is not, nor one that a bar gives more room");
}

int main() {
    test_was_turned();
    test_door();
    test_same_picture();
    test_nothing_beside();
    test_reach();
    test_places();
    test_tops();
    test_flat_pictures();
    test_full_focus();
    test_lines();
    if (!test::open_context(16, 16)) return 1;
    Graphics graphics;
    std::string error;
    if (!graphics.start(test::find, error)) return printf("%s\n", error.c_str()), 1;
    graphics.set_window(16, 16);
    const int white = graphics.add_texture({1, 1, std::vector<uint8_t>(4, 255)});
    graphics.set_white(white, 0, 0);
    test_pieces(graphics);
    test_turn(graphics);
    test_end(graphics);
    test_covers(graphics);
    graphics.stop();
    test::close_context();
    return result();
}
