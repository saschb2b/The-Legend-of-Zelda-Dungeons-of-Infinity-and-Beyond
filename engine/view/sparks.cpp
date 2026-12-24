#include "view/sparks.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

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

    // A round dot of three pieces, brightest in its middle, at a place of the room.
    void add(double x, double y, double z, double size, uint32_t colour, double alpha) {
        if (alpha <= 0.01) return;
        const TiltedCamera::Point at = camera_.project(x, y, z);
        const float wide = static_cast<float>(size * at.size) * 1.1f, thin = wide * 0.4f, even = wide * 0.74f;
        const float across = static_cast<float>(at.x), down = static_cast<float>(at.y);
        const uint32_t tone = colour | static_cast<uint32_t>(std::lround(std::min(alpha, 1.0) * 127)) << 24;
        piece(across - wide, down - thin, across + wide, down + thin, tone);
        piece(across - thin, down - wide, across + thin, down + wide, tone);
        piece(across - even, down - even, across + even, down + even, tone);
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

// Dust is only seen where light falls.
void add_dust(Sparks& sparks, const TiltedCamera& camera, const Lighting& lighting, double time) {
    constexpr double kWide = 320, kHigh = 300;
    const Lighting::Sun& sun = lighting.sun();
    for (int i = 0; i < 60; i++) {
        const double pace = 0.03 + chance(i) * 0.05;
        const double x = around(chance(i + 100) * kWide + time * pace - camera.x, kWide) + camera.x - 32;
        const double y = around(chance(i + 200) * kHigh - time * pace * 0.4 - camera.y, kHigh) + camera.y - 40;
        const double z = 8 + chance(i + 300) * 40 + std::sin(time * 0.02 + i) * 4;
        const Lighting::Room& room = lighting.room_at(x, y);
        // Between walls light falls in through windows, and one sees nothing beside it.
        const float part = room.walls ? light_through(room.openings, static_cast<float>(x + sun.across * z), static_cast<float>(y + sun.down * z)) : 0;
        double light = room.walls ? 0.02 + 3.0 * part * part * room.mood.beam_strength : 0.05 + 1.5 * room.mood.beam_strength;
        for (int k = 0; k < Lamps::kMost; k++) {
            const Lamp& lamp = lighting.lamps().at(k);
            light += lamp.arrive(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)).part * 0.5 * lamp.colour.red;
        }
        sparks.add(x, y, z, 0.25 + 0.3 * chance(i + 400), 0xA8E0FF, std::clamp(light * (0.6 + 0.4 * std::sin(time * 0.03 + i * 2.4)), 0.0, 0.7));
    }
}

}  // namespace

void draw_sparks(Graphics& graphics, const TiltedCamera& camera, const Lighting& lighting, int64_t time) {
    const Area& port = graphics.port();
    graphics.set_view(0, 0, static_cast<float>(camera.width()), static_cast<float>(camera.height()), port);
    graphics.set_blend_factors(5, 2, 1, 2);
    Sparks sparks(graphics, camera);
    const double now = static_cast<double>(time);
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lighting.lamps().at(i);
        if (lamp.flame && lamp.sum() > 0) add_embers(sparks, lamp, i, now);
    }
    if (!lighting.rain()) add_dust(sparks, camera, lighting, now);
    graphics.set_blend_mode(0);
}

}  // namespace beyond
