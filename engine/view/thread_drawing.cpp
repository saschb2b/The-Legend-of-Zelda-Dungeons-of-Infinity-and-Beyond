#include "view/thread_drawing.h"

#include <algorithm>
#include <cmath>

#include "view/camera.h"
#include "view/figure_light.h"
#include "view/lighting.h"
#include "view/sand_cone.h"

namespace beyond {

namespace {

constexpr double kRound = 6.283185307179586;

double soft(double from, double to, double at) {
    const double part = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

Vector between(const Vector& from, const Vector& to, double part) { return from + (to - from) * part; }

float brightness(const Colour& light) { return 0.30f * light.red + 0.59f * light.green + 0.11f * light.blue; }

// How much of its light something there shows, and more where the sun falls through a window
float shown_at(const ThreadsNow& now, const Vector& at) {
    constexpr float kInSun = 1.2f;
    const float x = static_cast<float>(at.x), y = static_cast<float>(at.y);
    return now.lighting.shown_at(x, y) * (1 + kInSun * now.lighting.room_at(at.x, at.y).sunlight.through(x, y, static_cast<float>(at.z)));
}

Colour lit(const ThreadsNow& now, const Vector& at, const Colour& colour) {
    constexpr float kShade = 0.25f;
    const Colour light = light_on(now.lighting, now.camera, at.x, at.y, at.z, kShade).on_all_sides();
    const float shown = shown_at(now, at);
    return {colour.red * light.red * shown, colour.green * light.green * shown, colour.blue * light.blue * shown};
}

// What is left of its heap so many steps after the first of it has landed. In the last `gone` of them it goes.
double left_of(const Thread& thread, double landed, double gone) {
    return thread.lasts > 0 ? 1 - soft(thread.lasts + Thread::kSettles - gone, thread.lasts + Thread::kSettles, landed) : 1;
}

// Dust in the air scatters the light that falls on it. So one sees it well where there is little of that, and close to a flame it does not glow.
Colour scattered(const Colour& lit) { return lit * (2.1f / (1 + 1.3f * brightness(lit))); }

// --- Dust and sand ---------------------------------------------------------------------------------------------------

void add_strand(const Thread& thread, const ThreadStrand& strand, const ThreadsNow& now, std::vector<ParticleDrawing::Piece>& pieces) {
    constexpr int kLast = ThreadStrand::kPlaces - 1;
    constexpr double kAir = 1;  // around it, in pixels (thread_shaders.h)
    const bool is_dust = thread.of == Thread::kDust;
    // A thread is as wide from everywhere, but a fall goes along its edge.
    const TiltedCamera::Way ahead = now.camera.ahead();
    const Vector line = thread.from[1] - thread.from[0], aside = thread.falls && length(line) > 0.1 ? unit(line) : Vector{static_cast<double>(-ahead.y), static_cast<double>(ahead.x), 0};
    const double beats = is_dust ? ParticleDrawing::kDustBeats : ParticleDrawing::kSandBeats;
    Colour light[ThreadStrand::kPlaces];
    for (int i = 0; i <= kLast; i += 2) {
        light[i] = lit(now, strand.places[i].at, thread.colour);
        if (is_dust) light[i] = scattered(light[i]);
    }
    for (int i = 1; i < kLast; i += 2) light[i] = (light[i - 1] + light[i + 1]) * 0.5f;
    ParticleDrawing::Piece::Point sides[ThreadStrand::kPlaces][2];
    for (int i = 0; i <= kLast; i++) {
        const ThreadStrand::Place& place = strand.places[i];
        const double wide = std::clamp(std::round(place.half * 32), 1.0, 1023.0);
        const float number = static_cast<float>(strand.seed % 64 + (is_dust ? 64 : 0) + 128 * std::round(place.part * 255));
        const float v = static_cast<float>(std::min(std::round(place.left * beats * 8), 1023.0) + 1024 * wide);
        for (int side = 0; side < 2; side++) {
            ParticleDrawing::Piece::Point& point = sides[i][side];
            const Vector at = place.at + aside * ((2 * side - 1) * (wide / 32 + kAir));
            point.x = static_cast<float>(at.x);
            point.y = static_cast<float>(at.y);
            point.z = static_cast<float>(at.z);
            point.colour = light[i];
            point.strength = static_cast<float>(place.much);
            point.u = 2 * number + static_cast<float>(side);
            point.v = v;
        }
    }
    for (int i = 0; i < kLast; i++) {
        ParticleDrawing::Piece piece;
        piece.runs = true;
        piece.points[0] = sides[i][0];
        piece.points[1] = sides[i][1];
        piece.points[2] = sides[i + 1][1];
        piece.points[3] = sides[i + 1][0];
        piece.depth = thread.depth;
        piece.depth.row += static_cast<float>(strand.end.y + std::fabs(aside.y) * strand.places[0].half) + 1 - piece.points[0].y;  // all of it is before what stands where it lands
        pieces.push_back(piece);
    }
}

// Something of which there are always so many, one after the other: how old the one with this number is now, and which one after how many others.
struct Turn {
    double age = 0, all = 0;
    int count = 0;
};
Turn turn_of(const Thread& thread, int number, double time, double lasts) {
    const double at = time + 997 * own_of(thread, number, 7), all = lasts * (0.8 + 0.4 * own_of(thread, number, 8));
    const double count = std::floor(at / all);
    return {at - count * all, all, static_cast<int>(std::fmod(count, 4096))};
}

Particle one_of(const Thread& thread, const Turn& turn) {
    Particle one;
    one.depth = thread.depth;
    one.colour = one.last = thread.colour;
    one.age = static_cast<int>(turn.age);
    one.life = std::max(static_cast<int>(turn.all), 1);
    one.goes = true;
    return one;
}

void put_at(Particle& particle, const Vector& at, const Vector& before) {
    particle.x = static_cast<float>(at.x);
    particle.y = static_cast<float>(at.y);
    particle.z = static_cast<float>(at.z);
    particle.came_x = static_cast<float>(at.x - before.x);
    particle.came_y = static_cast<float>(at.y - before.y);
    particle.came_z = static_cast<float>(at.z - before.z);
}

// Away from the wall below which it lands, and along that
struct Ways {
    Vector out{0, 1, 0}, along{1, 0, 0};
};
Ways ways_of(const Thread& thread) {
    const Vector gone = (thread.to[0] + thread.to[1] - thread.from[0] - thread.from[1]) * 0.5, over{gone.x, gone.y, 0};
    if (length(over) < 0.5) return {};
    const Vector out = unit(over);
    return {out, {out.y, -out.x, 0}};
}

constexpr float kLying = 0.57f;  // so bright a heap of sand is: like the floor of a desert. Brighter it would look like something that lies there for him. What falls catches more light.

// Where it lands grains jump, or they roll down the cone, and a little of it stays in the air for a while. All of them know how much came when they set off.
void add_landing(const Thread& thread, const ThreadStrand& strand, int number, const ThreadsNow& now, std::vector<Particle>& shown) {
    constexpr double kWeighs = 0.07;
    const bool is_dust = thread.of == Thread::kDust, is_low = now.quality == Quality::kSmallest;
    const double half = strand.places[0].half, wide = thread.falls ? half : 0;
    const int grains = is_dust ? 0 : (is_low ? 2 : is_full(now.quality) ? 6 : 4) + static_cast<int>(wide), puffs = (is_low ? 1 : 2) + (thread.falls ? 3 : 0);
    const Ways ways = ways_of(thread);
    const double there = there_of(thread, number), landed = strand.since - thread.steps();
    if (there <= 0 || landed <= 0 || (thread.lasts > 0 && landed > thread.lasts + Thread::kSettles)) return;
    const auto came = [&](const Turn& turn) { return there * flow_of(thread, number, landed - turn.age); };
    for (int i = 0; i < grains; i++) {
        const int slot = number * 16 + i;
        const Turn turn = turn_of(thread, slot, now.time, thread.cone > 0 ? 30 : 15);
        const int which = turn.count * 97 + slot;
        if (own_of(thread, which, 9) >= came(turn)) continue;
        const double way = kRound * own_of(thread, which, 10), fast = 0.16 + 0.26 * own_of(thread, which, 11), up = 0.30 + 0.32 * own_of(thread, which, 12);
        const auto place = [&](double age) {
            const double far = fast * age, high = std::max(up * age - kWeighs * age * age / 2, 0.0) * (thread.cone > 0 ? 0.35 : 1.0);
            return strand.end + ways.along * (std::cos(way) * far + (2 * own_of(thread, which, 16) - 1) * wide) + ways.out * (std::fabs(std::sin(way)) * far * 0.8 + 0.3) +
                Vector{0, 0, high - (thread.cone > 0 ? std::min(far * SandCone::kSteep, thread.cone) : 0.0) + 0.3};
        };
        Particle grain = one_of(thread, turn);
        grain.size = static_cast<float>(0.22 + 0.12 * own_of(thread, which, 13));
        grain.fades = 0.35f;
        const float bright = thread.cone > 0 ? 1.2f * kLying : 1.0f;  // lighter than what lies there, or it is a speck of dirt on that
        grain.colour = grain.last = thread.colour * (bright * static_cast<float>(0.96 + 0.24 * own_of(thread, which, 14)));
        put_at(grain, place(turn.age), place(std::max(turn.age - 1, 0.0)));
        shown.push_back(grain);
    }
    for (int i = 0; i < puffs; i++) {
        const int slot = number * 16 + 8 + i;
        const Turn turn = turn_of(thread, slot, now.time, is_dust ? 110 : 64);
        const int which = turn.count * 97 + slot;
        if (own_of(thread, which, 9) * 0.7 >= came(turn)) continue;
        const double aside = (own_of(thread, which, 10) * 2 - 1) * (is_dust ? 0.07 : 0.05), ahead = 0.02 + 0.05 * own_of(thread, which, 11), up = is_dust ? 0.030 : 0.022;
        const auto place = [&](double age) { return strand.end + ways.along * (aside * age + (own_of(thread, which, 16) - 0.5) * wide) + ways.out * (ahead * age + 0.5) + Vector{0, 0, 1.2 + up * age}; };
        Particle puff = one_of(thread, turn);
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(which % 64);
        puff.size = static_cast<float>((is_dust ? 1.8 : 1.3) + (is_dust ? 0.034 : 0.030) * turn.age);
        if (thread.falls) puff.size *= 1.45f;
        puff.opens = 14;
        puff.fades = 0.75f;
        puff.strength = thread.falls ? 0.31f : is_dust ? 0.20f : 0.13f;
        put_at(puff, place(turn.age), place(std::max(turn.age - 1, 0.0)));
        shown.push_back(puff);
    }
}

// What has come down of dust lies there for a while, flat and pale, and then it is a part of the floor again.
void add_film(const Thread& thread, const ThreadsNow& now, std::vector<Particle>& shown) {
    constexpr double kGone = 240;
    const double since = (std::min(thread.since[0], Thread::kAlways) + std::min(thread.since[1], Thread::kAlways)) / 2 - thread.steps();
    const double grown = soft(0, 160, since), left = left_of(thread, since, kGone), wide = length(thread.to[1] - thread.to[0]) / 2;
    if (grown * left <= 0) return;
    const int many = now.quality == Quality::kSmallest ? 1 : 2 + static_cast<int>(wide / 4);
    for (int i = 0; i < many; i++) {
        const double along = many < 2 ? 0.5 : (i + 0.5 + 0.5 * (own_of(thread, i, 50) - 0.5)) / many;
        const Vector at = between(thread.to[0], thread.to[1], along);
        Particle film;
        film.shape = Particle::kSoot;
        film.depth = thread.depth;
        film.goes = true;
        film.x = static_cast<float>(at.x + (own_of(thread, i, 51) - 0.5) * 1.5);
        film.y = static_cast<float>(at.y + 0.6 + own_of(thread, i, 52));
        film.z = static_cast<float>(at.z + 0.2);
        film.seed = static_cast<uint8_t>(64 * own_of(thread, i, 53));
        film.age = 1;
        film.life = 1000;
        film.fades = 0;
        film.size = static_cast<float>(2.6 + 0.6 * wide / many + 1.4 * own_of(thread, i, 54)) * static_cast<float>(0.55 + 0.45 * grown);
        film.strength = static_cast<float>(0.30 * grown * left * thread.much);
        film.colour = film.last = thread.colour;
        shown.push_back(film);
    }
}

// A heap of sand is a body: as a soft patch it would look like light. One that a thread brings lies there from the beginning, as that always runs. The others grow, and
// after a while they are a part of the floor again.
void add_cone(const Thread& thread, const ThreadsNow& now, std::vector<ParticleDrawing::Piece>& pieces) {
    using Point = ParticleDrawing::Piece::Point;
    constexpr double kNorth = 8, kGone = 240, kMostLean = 0.6;  // so many rows before its wall it is drawn, or the grains on it would come in the same turn and be below it
    constexpr float kShade = 0.25f;
    constexpr int kMostSides = 16, kMostRings = 5;
    constexpr double kRings[2][kMostRings] = {{0, 0.35, 0.72, 1, 1.45}, {0, 0.55, 1, 1.45}};  // from its tip to its foot, and the floor around it, on which single grains lie
    const bool is_low = now.quality == Quality::kSmallest;
    const int rings = is_low ? 4 : 5, sides = is_low ? 10 : kMostSides;
    const Vector tip = between(thread.to[0], thread.to[1], 0.5), top = between(thread.from[0], thread.from[1], 0.5);
    const double since = std::min(thread.since[0], thread.since[1]), landed = since - thread.steps();
    const double there = thread.much * (thread.brings_cone ? soft(0, 24, since) : left_of(thread, landed, kGone));
    SandCone cone;
    cone.high = thread.brings_cone ? thread.cone : (thread.falls ? 1.7 : 2.8) * std::cbrt(soft(0, 90, landed));
    if (there <= 0 || cone.high < 0.1) return;
    const double floor = tip.z - (thread.brings_cone ? thread.cone : 0);
    cone.out = thread.brings_cone ? SandCone::kOut : 1;
    cone.half = length(thread.to[1] - thread.to[0]) / 2;
    cone.seed = thread.seed;
    cone.lean = std::clamp((tip.y - cone.out - top.y) / std::max(top.z - floor, 1.0), 0.0, kMostLean);

    const FigureLight light = light_on(now.lighting, now.camera, tip.x, tip.y, tip.z, kShade);
    const FigureLight::Way sun = key_on_card(now.lighting, now.camera);
    const float shown = shown_at(now, tip);
    const auto lit_side = [&](double way, double steep) {
        const Vector faces = unit({steep * std::sin(way), steep * std::cos(way), 1});
        const FigureLight::Way side = way_on_card(now.camera, static_cast<float>(faces.x), static_cast<float>(faces.y), static_cast<float>(faces.z));
        const auto falls = [&](const FigureLight::Way& from) { return std::max(side.across * from.across + side.down * from.down + side.ahead * from.ahead, 0.0f); };
        const Colour all = (light.around + light.key * falls(sun) + light.lamp * falls(light.lamp_way)) * (shown * kLying);
        return Colour{thread.colour.red * all.red, thread.colour.green * all.green, thread.colour.blue * all.blue};
    };
    Point points[kMostRings][kMostSides + 1];
    for (int ring = 0; ring < rings; ring++) {
        const double down = kRings[is_low][ring];
        const bool is_floor = ring == rings - 1;
        for (int i = 0; i <= sides; i++) {
            const double around = static_cast<double>(i) / sides;
            Vector at = cone.at(around, down);
            if (is_floor && at.y < 0) at = cone.at(around, 1);  // there it leans against the wall
            Point& point = points[ring][i];
            point.x = static_cast<float>(tip.x + at.x);
            point.y = static_cast<float>(tip.y - cone.out + at.y);
            point.z = static_cast<float>(floor + at.z + 0.1);
            point.colour = lit_side((2 * around - 1) * kRound / 2, ring == 0 || is_floor ? 0 : ring == rings - 2 ? 0.5 * SandCone::kSteep : SandCone::kSteep);
            point.strength = static_cast<float>(there);
            const double number = thread.seed % 64 + 128 * std::clamp(std::round((at.y - cone.out + 8) * 8), 0.0, 255.0);
            point.u = static_cast<float>(2 * number + (is_floor ? 1 : 0));
            point.v = static_cast<float>(std::clamp(std::round((at.x + 32) * 8), 0.0, 1023.0));
        }
    }
    for (int ring = 0; ring + 1 < rings; ring++) {
        for (int i = 0; i < sides; i++) {
            ParticleDrawing::Piece piece;
            piece.runs = piece.is_side = true;
            piece.points[0] = points[ring][i];
            piece.points[1] = points[ring][i + 1];
            piece.points[2] = points[ring + 1][i + 1];
            piece.points[3] = points[ring + 1][i];
            piece.depth = thread.depth;
            piece.depth.row += static_cast<float>(tip.y - cone.out - kNorth) - piece.points[0].y;
            pieces.push_back(piece);
        }
    }
}

// --- Flakes and leaves -----------------------------------------------------------------------------------------------

void add_flakes(const Thread& thread, const ThreadsNow& now, std::vector<Particle>& shown) {
    constexpr int kMany = 7;
    if (now.quality == Quality::kSmallest) return;
    const double falls = thread.steps();
    for (int i = 0; i < kMany; i++) {
        const Turn turn = turn_of(thread, i, now.time, falls * 1.25);
        const int which = turn.count * 97 + i;
        const double part = turn.age / turn.all, along = own_of(thread, which, 20), since = thread.since[0] + (thread.since[1] - thread.since[0]) * along - turn.age;
        if (own_of(thread, which, 21) > thread.much || since < 0 || (thread.lasts > 0 && since > thread.lasts)) continue;
        const Vector from = between(thread.from[0], thread.from[1], along), to = between(thread.to[0], thread.to[1], along);
        const double turns = kRound * own_of(thread, which, 22);
        const auto place = [&](double age) {
            const double gone = age / turn.all;
            return between(from, to, gone) + Vector{thread.drifts * gone + 2.4 * std::sin(age * 0.037 + turns), 1.1 * std::cos(age * 0.029 + turns), 0};
        };
        Particle flake = one_of(thread, turn);
        flake.light = Particle::kShines;
        flake.dims = true;
        flake.opens = 40;
        flake.fades = 0.2f;
        flake.size = static_cast<float>(0.28 + 0.22 * own_of(thread, which, 23));
        // It turns, and is bright only when one looks at its face.
        flake.strength = static_cast<float>((0.34 + 0.40 * own_of(thread, which, 24)) * (0.62 + 0.38 * std::sin(turn.age * (0.10 + 0.08 * own_of(thread, which, 25)) + turns)) * soft(0, 0.12, part));
        put_at(flake, place(turn.age), place(std::max(turn.age - 1, 0.0)));
        shown.push_back(flake);
    }
}

void add_leaves(const Thread& thread, const ThreadsNow& now, std::vector<Particle>& shown) {
    constexpr int kMost = 6;
    constexpr double kRests = 0.5, kClose = 6;
    constexpr float kGrey = 0.35f, kDark = 0.40f;
    constexpr Colour kBelow{0.60f, 0.75f, 0.85f};
    const double falls = thread.steps();
    const int many = std::min(1 + static_cast<int>(thread.lasts / 200), kMost);
    for (int i = 0; i < many; i++) {
        // One after the other within the time that it lasts, or the same one again and again.
        double age = thread.since[0] + (thread.since[1] - thread.since[0]) * own_of(thread, i, 30) - (i == 0 ? 0 : thread.lasts * own_of(thread, i, 31));
        if (thread.lasts <= 0 && age >= Thread::kAlways / 2) age = std::fmod(now.time + 997 * own_of(thread, i, 7), falls + Thread::kLies + 600);
        if (age < 0 || age >= falls + Thread::kLies) continue;
        Particle leaf = leaf_of(thread, i, age);
        Colour own = thread.colour;
        if (leaf.over() < 0) {
            // The shader draws this side much paler (leaf() in particle_shaders.h), and alone in the sun it would flash there like something to pick up.
            const float grey = brightness(own) * kGrey, left = 1 - kGrey;
            own = {(own.red * left + grey) * kBelow.red, (own.green * left + grey) * kBelow.green, (own.blue * left + grey) * kBelow.blue};
        }
        // Green also where flames and the sun meet: a leaf is no lamp.
        const float sun = now.lighting.room_at(leaf.x, leaf.y).sunlight.through(leaf.x, leaf.y, leaf.z);
        const float bright = brightness(light_on(now.lighting, now.camera, leaf.x, leaf.y, leaf.z, 0.3f).on_all_sides());
        leaf.colour = leaf.last = own * (static_cast<float>(0.88 + 0.24 * own_of(thread, i, 36)) * (1 + 0.35f * sun) / std::max(0.2f + 0.8f * bright, 1.0f));
        // The closer it comes to the floor the more its shade has its own shape. Above a round one it would hover as long as it lies there.
        const float high = leaf.z - leaf.under, close = static_cast<float>(1 - soft(kRests, kClose, high));
        if (close > 0) {
            Particle shade = leaf;
            shade.x += 0.4f + 0.25f * high;
            shade.y += 0.5f;
            shade.z = leaf.under + 0.2f;
            shade.depth.row -= 1;  // so the leaf is drawn after it
            shade.colour = shade.last = {};
            shade.strength = kDark * close;
            shade.shades = 0;
            shown.push_back(shade);
        }
        leaf.shades *= 1 - close;
        shown.push_back(leaf);
    }
}

}  // namespace

void add_thread(const Thread& thread, const ThreadsNow& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) {
    if (thread.much <= 0) return;
    if (thread.of == Thread::kFlakes) return add_flakes(thread, now, shown);
    if (thread.of == Thread::kLeaves) return add_leaves(thread, now, shown);
    if (thread.of == Thread::kDust) add_film(thread, now, shown);
    else if (thread.cone <= 0 || thread.brings_cone) add_cone(thread, now, pieces);
    const int many = strands_of(thread);
    for (int i = 0; i < many; i++) {
        ThreadStrand strand;
        if (find_strand(thread, i, now.time, strand)) add_strand(thread, strand, now, pieces);
        add_landing(thread, strand, i, now, shown);
    }
}

}  // namespace beyond
