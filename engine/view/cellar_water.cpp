#include "view/cellar_water.h"

#include <algorithm>
#include <cmath>

#include "view/all_around.h"
#include "view/chance.h"
#include "view/solids.h"
#include "view/wall_styles.h"

namespace beyond {

namespace {

using Step = CellarWater::Step;

constexpr double kCanvas = 131072;  // is added to a column that is none of the game's pictures (Props::kOnCanvas), and the shader takes it away again
constexpr int kFilm = static_cast<int>(Matter::kWet) | kFlames | kLies;

// The outline of its stones, as in WallCourses::outline
std::vector<Step> outline_of(const StoreySite& site) {
    const Walls& walls = site.walls;
    const double lean = walls.lean() * kTile, high = walls.high();
    const bool is_tall = walls.depth() > Walls::kDeep;
    const double half = is_tall ? walls.part_of(Walls::kDeep) : 0;
    std::vector<Step> steps;
    const auto add = [&](double back, double part) { steps.push_back({lean + UpperStorey::kBehind - back, high * (part - 1)}); };
    add(0, 0);
    for (const WallPart part : {WallPart::kLower, WallPart::kUpper}) {
        const bool lower = part == WallPart::kLower;
        if (lower && !is_tall) continue;
        const double from = lower ? 0 : half, to = lower ? half : 1;
        const WallStyle style = wall_style(site.kind, part);
        for (int i = 0; i < style.count; i++) {
            const WallCourse& course = style.courses[i];
            const double low = from + (to - from) * course.low, top = from + (to - from) * course.high;
            if (hangs(course.cut.shape) || top <= low) continue;
            add(lean * low - course.out, low);
            add(lean * (top - course.ledge * (top - low)) - course.out, top);
            add(lean * top, top);
        }
    }
    add(lean, 1);
    return steps;
}

}  // namespace

std::vector<Step> CellarWater::way_down(const StoreySite& site) {
    std::vector<Step> outline = outline_of(site), way;
    std::reverse(outline.begin(), outline.end());
    double out = 0;
    for (const Step& step : outline) {
        out = std::max(out, step.out);
        const Step next{out, step.high};
        if (!way.empty() && std::hypot(next.out - way.back().out, next.high - way.back().high) < 0.05) continue;
        // One place is enough for a straight piece.
        if (way.size() > 1) {
            const Step &before = way[way.size() - 2], &last = way.back();
            const double turn = (last.out - before.out) * (next.high - last.high) - (last.high - before.high) * (next.out - last.out);
            if (std::fabs(turn) < 0.05) way.pop_back();
        }
        way.push_back(next);
    }
    return way;
}

void CellarWater::add(const StoreySite& site, const UpperStorey::Run& run, double middle, const std::vector<Step>& sill, bool open, std::vector<Corner>& to) {
    constexpr double kLongest = 9;             // of a piece: the lighter qualities have the light only at its corners
    constexpr double kOver = 0.2, kLeft = 0.45;  // over the floor, and so much of the light from the arch is left there
    // Of the film in a dark room one sees no more than the thread in its middle (film_there).
    const double share = open ? 1 : 0.5, crown = site.walls.base() + site.walls.high(), high = site.walls.high();
    std::vector<Step> way = sill;
    const std::vector<Step> down = way_down(site);
    way.insert(way.end(), down.begin(), down.end());
    way.back().high += kOver;

    // Its stones are not quite even, and an eye that goes around the player sees what is before them.
    const double before_them = AllAround::is_on() ? 1.5 : 0;
    const auto light_at = [&](double up) { return open ? 255 * (kLeft + (1 - kLeft) * std::clamp(1 + up / high, 0.0, 1.0)) : 0; };
    const auto put = [&](double x, double y, double z, double across, double ran, double down_there, double light) {
        to.push_back({static_cast<float>(x), static_cast<float>(y), static_cast<float>(z), body_colour(0, down_there, light, kFilm), static_cast<float>(kCanvas + across), static_cast<float>(ran)});
    };
    // What falls from a step is another film: it has its own place, and other drops are in it. What lies on the step goes from one to the next, and is a little wider.
    constexpr double kOnStep = 512, kStepWide = 1.18, kOtherDrops = 23.7;  // the first is where the numbers of those begin (film_there)
    int films = 0;
    bool lay = false;
    const auto aside_of = [&](int film) { return share * kAside * (2 * chance(static_cast<int>(middle), film, 53) - 1); };
    double ran = 0, on_step = 0, aside = aside_of(0);
    for (size_t i = 0; i + 1 < way.size(); i++) {
        const Step &from = way[i], &till = way[i + 1];
        const double far = std::hypot(till.out - from.out, till.high - from.high);
        if (far < 0.05) continue;
        const double faces = std::max((from.high - till.high) / far, 0.0);  // out of the wall. What is level looks up
        const bool lies = faces < 0.5;
        const double before = aside, wide = share * kHalf * (lies ? kStepWide : 1);
        if (lies && !lay) on_step = kOnStep + 8 * films, aside = aside_of(++films), ran += kOtherDrops;
        double& begins = lies ? on_step : ran;
        const int pieces = static_cast<int>(std::ceil(far / kLongest));
        for (int piece = 0; piece < pieces; piece++) {
            for (const int end : {piece, piece + 1}) {
                const double part = static_cast<double>(end) / pieces, up = from.high + (till.high - from.high) * part;
                for (const int side : {-1, 1}) put(middle + before + (aside - before) * part + side * wide, run.at + before_them + from.out + (till.out - from.out) * part, crown + up, side * share, begins + far * part, faces, light_at(up));
            }
        }
        begins += far;
        lay = lies;
    }
    if (!open) return;
    // The pool: its middle is where the shader has -2, and the wall where that has -3.
    const double foot = run.at + way.back().out;
    for (const int below : {-1, 1}) {
        for (const int side : {-1, 1}) put(middle + aside + side * kPoolWide, foot + kPoolDeep * (1 + below), site.walls.base() + kOver, side, -2 + below, 0, light_at(-high));
    }
}

void CellarWater::rain(const StoreySite& site, const UpperStorey::Run& run, double middle, double half, double low, double high, double out, std::vector<Corner>& to) {
    constexpr double kRain = 1024;  // From there on a place on its way is one in the rain (film_there).
    const double crown = site.walls.base() + site.walls.high();
    for (const double up : {high, low}) {
        for (const int side : {-1, 1}) {
            to.push_back({static_cast<float>(middle + side * half), static_cast<float>(run.at + out), static_cast<float>(crown + up), body_colour(0, 1, 255, kFilm), static_cast<float>(kCanvas + middle + side * half), static_cast<float>(kRain + up - low)});
        }
    }
}

}  // namespace beyond
