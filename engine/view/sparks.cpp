#include "view/sparks.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr double kTurn = 6.283185307179586;

// A number from 0 to 1 that only depends on `seed`.
double chance(int seed) {
    const double value = std::sin(seed * 12.9898) * 43758.5453;
    return value - std::floor(value);
}
double around(double at, double length) { return at - std::floor(at / length) * length; }

// One of many that rise, fade and begin anew elsewhere.
struct Life {
    Life(double time, double length, double start) : age(around(time + start, length) / length), turn(static_cast<int>((time + start) / length)) {}
    double age;  // from 0 to 1
    int turn;    // how often it has begun
};

class Sparks {
public:
    Sparks(Graphics& graphics, const TiltedCamera& camera) : graphics_(graphics), camera_(camera), plain_(graphics.plain()) {}

    // A cross of two pieces, at a place of the room.
    void add(double x, double y, double z, double size, uint32_t colour, double alpha) {
        if (alpha <= 0.01) return;
        const TiltedCamera::Point at = camera_.project(x, y, z);
        const float wide = static_cast<float>(size * at.size), thin = wide / 2, across = static_cast<float>(at.x), down = static_cast<float>(at.y);
        const uint32_t tone = colour | static_cast<uint32_t>(std::lround(std::min(alpha, 1.0) * 127)) << 24;
        piece(across - wide, down - thin, across + wide, down + thin, tone);
        piece(across - thin, down - wide, across + thin, down + wide, tone);
    }

private:
    void piece(float left, float top, float right, float bottom, uint32_t colour) {
        Vertex* const corner = graphics_.quads(1, plain_.texture);
        corner[0] = {left, top, colour, plain_.u, plain_.v};
        corner[1] = {right, top, colour, plain_.u, plain_.v};
        corner[2] = {right, bottom, colour, plain_.u, plain_.v};
        corner[3] = {left, bottom, colour, plain_.u, plain_.v};
    }

    Graphics& graphics_;
    const TiltedCamera& camera_;
    const Graphics::Plain plain_;
};

void add_embers(Sparks& sparks, const Lamp& lamp, int number, double time) {
    for (int i = 0; i < 7; i++) {
        const Life life(time, 70 + 50 * chance(i * 7 + number), chance(i * 13 + number * 3) * 900);
        const double x = lamp.x + (chance(life.turn * 31 + i + number * 97) - 0.5) * 10 + std::sin(life.age * 5 + i) * 4 * life.age;
        sparks.add(x, lamp.y, lamp.z + 4 + life.age * 34, 0.42, 0x40A0FF, (1 - life.age) * std::min(life.age * 10, 1.0) * 0.9);
    }
}

void add_find(Sparks& sparks, const Moment& moment, double time) {
    for (int i = 0; i < 26; i++) {
        const Life life(time, 60 + 40 * chance(i * 5 + 1), chance(i * 11) * 400);
        const int seed = life.turn * 53 + i;
        const double way = chance(seed) * kTurn + life.age * 1.4, wide = 9 + 13 * chance(seed + 7);
        const double alpha = life.age < 0.15 ? life.age / 0.15 : 1 - life.age;
        sparks.add(moment.x() + std::cos(way) * wide, moment.y() + std::sin(way) * wide * 0.5, moment.z() + 2 + life.age * (34 + 20 * chance(seed + 3)),
                   0.35 + 0.35 * chance(i + 60), i % 3 ? 0xA8E9FF : 0xFFFFFF, moment.part() * alpha * 0.95);
    }
}

// Dust is only seen where light falls.
void add_dust(Sparks& sparks, const TiltedCamera& camera, const Lighting& lighting, double time) {
    constexpr double kWide = 320, kHigh = 300;
    const double sun = 0.05 + lighting.mood().beam_strength * 1.5;
    for (int i = 0; i < 60; i++) {
        const double pace = 0.03 + chance(i) * 0.05;
        const double x = around(chance(i + 100) * kWide + time * pace - camera.x, kWide) + camera.x - 32;
        const double y = around(chance(i + 200) * kHigh - time * pace * 0.4 - camera.y, kHigh) + camera.y - 40;
        const double z = 8 + chance(i + 300) * 40 + std::sin(time * 0.02 + i) * 4;
        double light = sun;
        for (int k = 0; k < Lamps::kMost; k++) {
            const Lamp& lamp = lighting.lamps().at(k);
            light += lamp.arrive(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)).part * 0.5 * lamp.colour.red;
        }
        sparks.add(x, y, z, 0.25 + 0.3 * chance(i + 400), 0xA8E0FF, std::clamp(light * (0.6 + 0.4 * std::sin(time * 0.03 + i * 2.4)), 0.0, 0.7));
    }
}

}  // namespace

void draw_sparks(Graphics& graphics, const TiltedCamera& camera, const Lighting& lighting, const Moment& moment, int64_t time) {
    const Area& port = graphics.port();
    graphics.set_view(0, 0, static_cast<float>(camera.width()), static_cast<float>(camera.height()), port);
    graphics.set_blend_factors(5, 2, 1, 2);
    Sparks sparks(graphics, camera);
    const double now = static_cast<double>(time);
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lighting.lamps().at(i);
        if (lamp.flame && lamp.sum() > 0) add_embers(sparks, lamp, i, now);
    }
    if (moment.part() > 0) add_find(sparks, moment, now);
    if (!lighting.rain()) add_dust(sparks, camera, lighting, now);
    graphics.set_blend_mode(0);
}

}  // namespace beyond
