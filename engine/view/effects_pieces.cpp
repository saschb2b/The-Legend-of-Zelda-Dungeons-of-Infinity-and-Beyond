// Of what the effects are made (effects.h): sparks, light, dust, splinters, trails.
#include <algorithm>
#include <cmath>

#include "view/effects.h"

namespace beyond {

namespace {
constexpr float kRound = 6.2832f;
constexpr float kUpright = static_cast<float>(kSolidRise);  // height of a point for every pixel that an upright picture has it over its foot
constexpr int kFirstLamp = -1000, kLampNames = 200;         // names of the lamps for a moment (Lamps::add)
}  // namespace

void Effects::add_sparks(const Particle& from, int count, float speed, const Colour& colour) {
    for (int i = many(static_cast<float>(count)); i > 0; i--) {
        Particle spark = from;
        spark.shape = Particle::kStreak;
        spark.light = Particle::kShines;
        const float way = between(0, kRound), fast = speed * between(0.35f, 1);
        spark.across = std::cos(way) * fast;
        spark.down = std::sin(way) * fast * 0.7f;
        spark.up = speed * between(0.3f, 1.35f);
        spark.weight = 0.16f;
        spark.drag = 0.03f;
        spark.bounce = 0.4f;
        spark.size = between(0.35f, 0.6f);
        spark.life = static_cast<int>(between(12, 26));
        spark.colour = colour;
        spark.last = {colour.red, colour.green * 0.55f, colour.blue * 0.4f};
        spark.fades = 0.6f;
        add(spark);
    }
}

void Effects::add_flash(const Particle& from, float size, int life, const Colour& colour, float strength) {
    Particle flash = from;
    flash.shape = Particle::kLight;
    flash.light = Particle::kShines;
    flash.size = size;
    flash.life = life;
    flash.fades = 1;
    flash.colour = flash.last = colour;
    flash.strength = strength;
    flash.depth.row += 6;
    add(flash);
}

// Low over the floor, away from a point.
void Effects::add_dust(const Particle& from, int count, float far, float size, const Colour& colour, float strength) {
    const int most = many(static_cast<float>(count));
    const float begin = between(0, kRound);
    for (int i = 0; i < most; i++) {
        Particle puff = from;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        const float way = begin + kRound * (static_cast<float>(i) + between(-0.3f, 0.3f)) / static_cast<float>(most);
        constexpr float kDrag = 0.10f;  // it comes to rest after ten times its first step
        puff.across = std::cos(way) * far * kDrag * between(0.75f, 1.05f);
        puff.down = std::sin(way) * far * kDrag * 0.9f * between(0.75f, 1.05f);
        puff.up = between(0.05f, 0.25f);
        puff.z += size;
        puff.drag = kDrag;
        puff.wind = 0.4f;
        puff.size = size * between(0.7f, 1.1f);
        puff.grows = size * 0.02f;
        puff.life = static_cast<int>(between(20, 34));
        puff.opens = 2;
        puff.fades = 0.8f;
        puff.strength = strength;
        puff.colour = colour;
        puff.last = colour * 0.9f;
        add(puff);
    }
}

void Effects::add_glint(const Particle& from, float size, int life, const Colour& colour) {
    Particle glint = from;
    glint.shape = Particle::kGlint;
    glint.light = Particle::kShines;
    glint.size = size;
    glint.life = life;
    glint.opens = static_cast<float>(life) * 0.25f;
    glint.fades = 0.6f;
    glint.colour = glint.last = colour;
    add(glint);
}

void Effects::add_ring(const Particle& from, float size, int life, const Colour& colour, float strength) {
    Particle ring = from;
    ring.shape = Particle::kRing;
    ring.light = Particle::kShines;
    ring.z += 0.5f;
    ring.size = size;
    ring.life = life;
    ring.fades = 0.7f;
    ring.colour = ring.last = colour;
    ring.strength = strength;
    add(ring);
}

void Effects::add_chips(const Particle& from, int count, float speed, float rise, float size, const Colour& colour) {
    for (int i = many(static_cast<float>(count)); i > 0; i--) {
        Particle chip = from;
        const float way = between(0, kRound), fast = speed * between(0.3f, 1);
        chip.across = std::cos(way) * fast;
        chip.down = std::sin(way) * fast * 0.8f;
        chip.up = rise * between(0.4f, 1);
        chip.weight = 0.19f;
        chip.bounce = 0.42f;
        chip.size = size * between(0.4f, 1);
        chip.shape = chip.size > 1.2f ? Particle::kStone : Particle::kSquare;
        chip.seed = static_cast<uint8_t>(between(0, 63));
        chip.turn = between(0, kRound);
        chip.spin = around(0, 0.35f);
        chip.life = static_cast<int>(between(55, 105));
        chip.fades = 0.2f;
        chip.shades = chip.size > 0.8f ? 0.42f : 0;
        chip.colour = chip.last = colour * between(0.65f, 1.2f);
        add(chip);
    }
}

// It is torn off, turns over while it falls, and lies there for a while.
void Effects::add_leaf(const Particle& from, float size, const Colour& colour, bool is_twig) {
    constexpr int kTwigs = 6;  // particle_shaders.h
    Particle leaf = from;
    leaf.shape = Particle::kLeaf;
    leaf.seed = static_cast<uint8_t>(is_twig ? between(0, kTwigs) : between(kTwigs, 63));
    leaf.size = size;
    leaf.weight = 0.050f;
    leaf.drag = 0.055f;
    leaf.bounce = 0;
    leaf.wind = 0.8f;
    leaf.sways = 0.15f + 0.10f * size;
    leaf.turn = between(0, kRound);
    leaf.spin = around(0, 0.16f);
    leaf.flips = between(0.07f, 0.19f);
    leaf.life = static_cast<int>(between(80, 150));
    leaf.fades = 0.25f;
    leaf.shades = size > 1.5f ? 0.38f : 0;
    leaf.colour = leaf.last = colour * between(0.85f, 1.15f);
    add(leaf);
}

void Effects::add_lamp(const Particle& from, float reach, const Colour& colour, int life, float up) {
    Glow glow;
    glow.lamp.x = from.x;
    glow.lamp.y = from.y;
    glow.lamp.z = from.z + up;
    glow.lamp.reach = reach;
    glow.lamp.colour = colour;
    glow.lamp.halo = 0.25f;
    glow.name = kFirstLamp - next_lamp_;
    glow.life = life;
    glow.weight = 4;
    next_lamp_ = (next_lamp_ + 1) % kLampNames;
    glows_.push_back(glow);
}

bool Effects::cut(Particle& piece, int sprite, double picture, float left, float top, float wide, float high) const {
    const Drawing::Sprite* const found = drawing_.find_sprite(sprite);
    if (!found || found->pictures.empty()) return false;
    const Drawing::Picture& whole = Drawing::picture_of(*found, picture);
    const float across = (whole.u2 - whole.u1) / std::max(whole.width, 1.0f), down = (whole.v2 - whole.v1) / std::max(whole.height, 1.0f);
    piece.shape = Particle::kPiece;
    piece.cut.texture = whole.texture;
    piece.cut.u = whole.u1 + (left - whole.left) * across;
    piece.cut.v = whole.v1 + (top - whole.top) * down;
    piece.cut.wide = wide * across;
    piece.cut.high = high * down;
    piece.cut.tall = high / wide;
    piece.size = wide / 2;
    piece.colour = piece.last = {1, 1, 1};
    return true;
}

void Effects::break_up(const Sight& sight, int sprite, double picture, double x, double y, const Breaking& how) {
    const Drawing::Sprite* const found = drawing_.find_sprite(sprite);
    if (!found || found->pictures.empty()) return;
    const Drawing::Picture& whole = Drawing::picture_of(*found, picture);
    const float cell = static_cast<float>(how.cell), half_wide = whole.width / 2;
    const int columns = static_cast<int>(whole.width / cell), rows = static_cast<int>(whole.height / cell);
    const float every = static_cast<float>(many(12)) / 12;  // with fewer particles some pieces are missing
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < columns; column++) {
            if (chance() > every) continue;
            const float left = static_cast<float>(column) * cell, top = static_cast<float>(row) * cell;
            const float from_middle = (left + cell / 2 - half_wide) / half_wide, from_top = (top + cell / 2) / whole.height;
            Particle piece = on(sight, x - found->origin_x + whole.left + left + cell / 2, y - found->origin_y + whole.top + top + cell / 2);
            cut(piece, sprite, picture, whole.left + left, whole.top + top, cell, cell);
            piece.across = from_middle * how.speed * between(0.5f, 1.2f) + around(0, 0.25f * how.speed);
            piece.down = around(0.15f, 0.7f) * how.speed;
            piece.up = how.rise * between(0.55f, 1.25f) + (0.5f - from_top);
            piece.weight = how.weight;
            piece.bounce = how.bounce;
            piece.spin = around(0, how.spin);
            piece.life = static_cast<int>(static_cast<float>(how.life) * between(0.75f, 1.25f));
            piece.fades = 0.25f;
            piece.shades = 0.42f;
            add(piece);
        }
    }
}

void Effects::show(Particle particle) {
    constexpr int kLong = 1000;
    particle.age = 1;
    particle.life = kLong;
    shown_.push_back(particle);
}

void Effects::show_light(const Particle& at, float size, const Colour& colour, float strength) {
    Particle light = at;
    light.shape = Particle::kLight;
    light.light = Particle::kShines;
    light.size = size;
    light.colour = light.last = colour;
    light.strength = strength;
    show(light);
}

void Effects::show_pool(const Particle& at, float size, const Colour& colour, float strength) {
    Particle pool = at;
    bool low = pool.depth.low;
    const float floor = ground(this, at.x, at.y, low);
    if (floor < kLowerFloor) return;
    pool.depth.low = low;
    if (low) pool.depth.level = kLevelLower;
    pool.shape = Particle::kPool;
    pool.light = Particle::kShines;
    pool.z = floor + 0.5f;
    pool.size = size;
    pool.colour = pool.last = colour;
    pool.strength = strength;
    show(pool);
}

// --- Bands -----------------------------------------------------------------------------------------------------------

void Effects::draw_trail(const Sight& sight, const Particle& middle, float wide, float life, const Colour& colour, float strength) {
    Band& band = find_band(sight);
    band.colour = colour;
    band.hot = colour * 0.5f + Colour{0.6f, 0.6f, 0.6f};
    band.life = life;
    band.strength = strength;
    const float across = static_cast<float>(sight.x - sight.last_x), down = static_cast<float>(sight.y - sight.last_y);
    const float far = std::hypot(across, down);
    if (far < 0.1f && sight.age > 0) return;
    Particle one = middle, other = middle;
    // Its edges lie on both sides of its way, for the camera.
    const float side = far < 0.1f ? 0 : wide * down / far, high = far < 0.1f ? wide : wide * across / far;
    one.x += side;
    one.z -= high * kUpright;
    other.x -= side;
    other.z += high * kUpright;
    if (sight.age == 0) band.begin(one, other);
    else band.go_on(one, other, far);
}

double Effects::wall_behind(double x, double y, bool low, double most) const {
    constexpr double kEvery = 4, kHigh = 12;
    const double floor = low ? kLowerFloor : 0;
    for (double far = 0; far < most; far += kEvery) {
        if (rooms_.height_at(x, y - far, low) > floor + kHigh) return far;
    }
    return most;
}

}  // namespace beyond
