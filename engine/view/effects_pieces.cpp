// Of what the effects are made (effects.h): sparks, light, dust, splinters, trails.
#include <algorithm>
#include <cmath>

#include "view/effects.h"

namespace beyond {

namespace {
constexpr float kRound = 6.2832f;
constexpr float kUpright = static_cast<float>(kSolidRise);  // height of a point for every pixel that an upright picture has it over its foot
constexpr int kFirstLamp = -1000, kLampNames = 200;         // names of the lamps for a moment (Lamps::add),
constexpr int kOwnLamps = -20000;                           // and of those that something has as long as it is there: this minus its number

// Sparks that all begin in one point are a white fist in their first pictures.
void go_ahead(Particle& spark, float steps) {
    spark.x += spark.across * steps;
    spark.y += spark.down * steps;
    spark.z += spark.up * steps;
}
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
        go_ahead(spark, between(0, 4));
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

// Thin and fast, so each of them is a line. They are cold, also where all light is warm.
void Effects::add_cold_sparks(const Particle& from, int count, float speed) {
    constexpr Colour kCold{0.66f, 0.88f, 1.40f};
    for (int i = many(static_cast<float>(count)); i > 0; i--) {
        const float way = between(0, kRound), fast = speed * between(0.45f, 1);
        Particle spark = from;
        spark.shape = Particle::kStreak;
        spark.light = Particle::kShines;
        spark.across = std::cos(way) * fast;
        spark.down = std::sin(way) * fast * 0.7f;
        spark.up = speed * between(-0.1f, 0.9f);
        go_ahead(spark, between(0, 2));
        spark.weight = 0.08f;
        spark.drag = 0.06f;
        spark.bounce = 0.35f;
        spark.size = between(0.20f, 0.34f);
        spark.life = static_cast<int>(between(9, 21));
        spark.fades = 0.5f;
        spark.colour = kCold;
        spark.last = kCold * 0.65f;
        add(spark);
    }
}

void Effects::add_flash(const Particle& from, float size, int life, const Colour& colour, float strength) {
    constexpr float kFaint = 0.7f;
    Particle flash = behind(from, size);
    flash.shape = Particle::kSoftLight;
    flash.light = Particle::kShines;
    flash.size = size;
    flash.life = life;
    flash.fades = 1;
    flash.colour = flash.last = colour;
    flash.strength = strength * kFaint;
    add(flash);
}

// Light in the air stands behind whoever is beside it. In front of him it would take his black lines and his colours, by which one knows him.
Particle Effects::behind(const Particle& from, float size) {
    Particle light = from;
    light.depth.row = std::min(light.depth.row, 0.0f) - size;
    return light;
}

// One cloud of dust that rolls so far that way.
void Effects::roll_dust(const Particle& from, float way, float far, float size, const Colour& colour, float strength) {
    constexpr float kDrag = 0.10f;  // it comes to rest after ten times its first step
    Particle puff = from;
    puff.shape = Particle::kPuff;
    puff.seed = static_cast<uint8_t>(between(0, 63));
    // Some hardly get away and others fly far, or they would stand around the place like a wreath.
    const float fast = far * kDrag * between(0.35f, 1.15f);
    puff.across = std::cos(way) * fast;
    puff.down = std::sin(way) * fast * 0.9f;
    puff.up = between(0.05f, 0.25f);
    puff.z += size;
    puff.drag = kDrag;
    puff.wind = 0.4f;
    puff.size = size * between(0.7f, 1.5f);
    puff.grows = size * 0.045f;
    puff.life = static_cast<int>(between(20, 38));
    puff.opens = 2;
    puff.fades = 0.8f;
    puff.strength = strength * between(0.7f, 1.1f);
    puff.colour = colour;
    puff.last = colour * 0.9f;
    add(puff, 0.8f);
}

void Effects::add_dust(const Particle& from, int count, float far, float size, const Colour& colour, float strength) {
    const int most = many(static_cast<float>(count));
    const float begin = between(0, kRound);
    for (int i = 0; i < most; i++) {
        const float way = begin + kRound * (static_cast<float>(i) + between(-0.3f, 0.3f)) / static_cast<float>(most);
        roll_dust(from, way, far, size, colour, strength);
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

// No larger than the floor there is.
void Effects::add_stain(const Particle& from, float size, int life, const Colour& colour, float strength, float matters) {
    constexpr float kAround[4][2] = {{-0.7f, 0}, {0.7f, 0}, {0, -0.7f}, {0, 0.7f}}, kSmallest = 3;
    const auto fits = [&](const float (&way)[2]) {
        const double x = from.x + way[0] * size, y = from.y + way[1] * size;
        return rooms_.has_floor(x, y) && !is_water(x, y);
    };
    while (size > kSmallest && !std::all_of(std::begin(kAround), std::end(kAround), fits)) size *= 0.8f;
    if (size <= kSmallest) return;
    Particle stain = from;
    stain.shape = Particle::kSoot;
    stain.depth.level = stain.depth.on_floor();
    stain.seed = static_cast<uint8_t>(between(0, 63));
    stain.z += 0.3f;
    stain.size = size;
    stain.life = life;
    stain.opens = 3;
    stain.fades = 0.6f;
    stain.strength = strength;
    stain.colour = stain.last = colour;
    add(stain, matters);
}

void Effects::add_chips(const Particle& from, int count, float speed, float rise, float size, const Colour& colour, float matters) {
    for (int i = many(static_cast<float>(count)); i > 0; i--) {
        Particle chip = from;
        const float way = between(0, kRound), fast = speed * between(0.3f, 1);
        chip.across = std::cos(way) * fast;
        chip.down = std::sin(way) * fast * 0.8f;
        chip.up = rise * between(0.4f, 1);
        chip.weight = 0.19f;
        chip.bounce = 0.42f;
        chip.size = size * between(0.4f, 1);
        chip.shape = chip.size > 0.6f ? Particle::kStone : Particle::kGrain;
        chip.seed = static_cast<uint8_t>(between(0, 63));
        chip.turn = between(0, kRound);
        chip.spin = around(0, 0.35f);
        chip.life = static_cast<int>(between(55, 105));
        chip.fades = 0.2f;
        chip.shades = chip.size > 0.8f ? 0.42f : 0;
        chip.colour = chip.last = colour * between(0.65f, 1.2f);
        add(chip, matters);
    }
}

// A round cloud that bursts out of a point and dissolves.
void Effects::add_cloud(const Particle& from, float size, int count, const Colour& light, const Colour& dark, float strength) {
    const int most = many(static_cast<float>(count));
    const float begin = between(0, kRound);
    for (int i = 0; i < most; i++) {
        Particle puff = from;
        puff.shape = Particle::kPuff;
        puff.seed = static_cast<uint8_t>(between(0, 63));
        const float way = begin + kRound * (static_cast<float>(i) + between(-0.25f, 0.25f)) / static_cast<float>(most);
        constexpr float kDrag = 0.13f;
        const float far = size * (i % 3 == 0 ? between(0.15f, 0.4f) : between(0.7f, 1.0f)) * kDrag;
        puff.across = std::cos(way) * far;
        puff.down = around(0, 0.2f) * far;
        puff.up = (std::sin(way) * far + 0.10f) * kUpright;
        puff.drag = kDrag;
        puff.wind = 0.4f;
        puff.size = size * between(0.34f, 0.52f);
        puff.grows = size * 0.006f;
        puff.life = static_cast<int>(between(20, 36));
        puff.opens = 2;
        puff.fades = 0.75f;
        puff.strength = strength;
        puff.colour = i % 2 ? light : dark;
        puff.last = dark * 0.9f;
        add(puff, 0.8f);
    }
}

// Small lights that float up and go out.
void Effects::add_motes(const Particle& from, int count, float far, const Colour& colour) {
    for (int i = many(static_cast<float>(count)); i > 0; i--) {
        Particle mote = from;
        mote.light = Particle::kShines;
        mote.seed = static_cast<uint8_t>(between(0, 63));
        const float way = between(0, kRound), out = between(0.2f, 1) * far;
        mote.x += std::cos(way) * out;
        mote.z += std::sin(way) * out * kUpright;
        mote.across = std::cos(way) * 0.12f;
        mote.up = between(0.15f, 0.5f);
        mote.drag = 0.02f;
        mote.sways = 0.10f;
        mote.wind = 0.4f;
        mote.size = between(0.35f, 0.6f);
        mote.life = static_cast<int>(between(26, 58));
        mote.opens = 4;
        mote.fades = 0.7f;
        mote.blinks = 0.35f;
        mote.colour = colour;
        mote.last = colour * 0.6f;
        add(mote, 0.8f);
    }
}

// It is torn off, turns over while it falls, and lies there for a while.
void Effects::add_leaf(const Particle& from, float size, const Colour& colour, Leaf what, float matters) {
    constexpr int kPetals = 4, kLeaves = 6, kEnd = 63;  // of the seeds, from the twigs on (particle_shaders.h)
    Particle leaf = from;
    leaf.shape = Particle::kLeaf;
    leaf.seed = static_cast<uint8_t>(what == Leaf::kTwig ? between(0, kPetals) : what == Leaf::kPetal ? between(kPetals, kLeaves) : between(kLeaves, kEnd));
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
    add(leaf, matters);
}

// Only a few lamps light a picture (Lamps::kMost). Those of the game come first, or else a room would lose its own light while many of these shine.
void Effects::add_lamp(const Particle& from, float reach, const Colour& colour, int life, float up) {
    constexpr float kLast = 0.01f;
    Glow glow;
    glow.lamp.x = from.x;
    glow.lamp.y = from.y;
    glow.lamp.z = from.z + up;
    glow.lamp.reach = reach;
    glow.lamp.colour = colour * shown_part_;
    glow.lamp.halo = 0.25f;
    glow.name = kFirstLamp - next_lamp_;
    glow.life = life;
    glow.weight = kLast;
    next_lamp_ = (next_lamp_ + 1) % kLampNames;
    glows_.push_back(glow);
}

// Magic is a light first. It swells: nothing flashes here that does not do so in the flat view.
void Effects::cast_light(const Particle& from, const Colour& colour) {
    constexpr float kRoom = 230, kSwells = 7, kFirst = 4;
    constexpr int kLasts = 44;
    add_lamp(from, kRoom, colour, kLasts, 20);
    glows_.back().lamp.halo = 0;
    glows_.back().opens = kSwells;
    glows_.back().weight = kFirst;
}

// Whatever glows is a small lamp as well. So it lights what is around it, and that throws a shadow.
void Effects::light_around(const Sight& sight, const Particle& from, float reach, const Colour& colour) {
    Glow glow;
    glow.lamp.x = from.x;
    glow.lamp.y = from.y;
    glow.lamp.z = from.z;
    glow.lamp.reach = reach;
    glow.lamp.colour = colour * shown_part_;
    glow.name = kOwnLamps - sight.id;
    glow.weight = kLeastWeight;
    steady_.push_back(glow);
}

void Effects::light_shot(const Sight& sight, const Particle& from, float reach, const Colour& colour, float dark) {
    light_around(sight, from, reach, colour);
    shots_.carry(steady_.back().name, steady_.back().lamp, dark);
    steady_.pop_back();
}

// Bits of something thin and hard that was round, and so wide to each side. They fly away from its middle.
Particle Effects::piece_of(const Particle& middle, float way, float half) {
    const float fast = between(0.5f, 1.2f);
    Particle piece = middle;
    piece.shape = Particle::kShard;
    piece.x += std::cos(way) * half * 0.6f;
    piece.y += std::sin(way) * half * 0.4f;
    piece.z += around(0, 0.7f) * half * kUpright;
    piece.across = middle.across + std::cos(way) * fast;
    piece.down = middle.down + std::sin(way) * fast * 0.7f;
    piece.up = between(0.7f, 2.3f);
    piece.weight = 0.2f;
    piece.bounce = 0.35f;
    piece.turn = between(0, kRound);
    piece.spin = around(0, 0.25f);
    piece.flips = around(0, 0.22f);
    piece.life = static_cast<int>(between(52, 88));
    piece.fades = 0.25f;
    return piece;
}

void Effects::add_shards(const Particle& middle, int count, float half, const Colour (&colours)[3], float shades) {
    constexpr int kSmall = 3;  // one of so many is large
    const int most = many(static_cast<float>(count));
    const float begin = between(0, kRound);
    for (int i = 0; i < most; i++) {
        Particle shard = piece_of(middle, begin + kRound * (static_cast<float>(i) + between(-0.3f, 0.3f)) / static_cast<float>(most), half);
        shard.seed = static_cast<uint8_t>(between(0, Particle::kGlazed - 1));
        shard.size = half * (i % kSmall ? between(0.16f, 0.30f) : between(0.42f, 0.56f));
        shard.shades = shades;
        shard.colour = shard.last = colours[i % 3] * between(0.85f, 1.15f);
        add(shard);
    }
}

void Effects::add_splinters(const Particle& middle, int count, float half, const Colour& colour, float shades) {
    for (int i = many(static_cast<float>(count)); i > 0; i--) {
        Particle splinter = piece_of(middle, between(0, kRound), half);
        splinter.seed = static_cast<uint8_t>(between(Particle::kSplinter, 63));
        splinter.size = half * between(0.22f, 0.45f);
        splinter.shades = shades;
        splinter.colour = splinter.last = colour * between(0.85f, 1.15f);
        add(splinter);
    }
}

void Effects::show(Particle particle) {
    constexpr int kLong = 1000;
    particle.age = 1;
    particle.life = kLong;
    if (particle.light != Particle::kLit) particle.strength *= shown_part_;
    shown_.push_back(particle);
}

void Effects::show_light(const Particle& at, float size, const Colour& colour, float strength) {
    Particle light = behind(at, size);
    light.shape = Particle::kSoftLight;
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

// Pointed at both ends, and brightest along its middle.
void Effects::show_stroke(const Particle& from, const Particle& to, float wide, const Colour& colour, float strength) {
    using Point = ParticleDrawing::Piece::Point;
    const float across = to.x - from.x, high = (to.z - from.z) / kUpright, far = std::max(std::hypot(across, high), 0.01f);
    const auto point = [&](float along, float aside, const Colour& tone, float much) {
        return Point{from.x + across * along - high / far * aside, from.y + (to.y - from.y) * along,
                     from.z + (to.z - from.z) * along + across / far * aside * kUpright, tone, much * strength};
    };
    const auto add_lens = [&](float half, const Colour& tone, float edge, float covers) {
        for (int i = 0; i < 4; i++) {
            ParticleDrawing::Piece& piece = pieces_.emplace_back();
            piece.points[0] = point(i < 2 ? 0.0f : 1.0f, 0, tone, 0.7f);
            piece.points[1] = point(0.5f, i % 2 ? half : -half, tone, edge);
            piece.points[2] = piece.points[3] = point(0.5f, 0, tone, 1);
            piece.depth = from.depth;
            piece.covers = covers;
        }
    };
    // Light around a blade of it in its colour, and in that a line that is too bright for one.
    add_lens(wide * 1.5f, colour * 0.45f, 0, 0);
    add_lens(wide * 0.75f, colour, 0.7f, 0.9f);
    add_lens(wide * 0.24f, colour * 0.25f + Colour{0.9f, 0.9f, 0.9f}, 0.25f, 0.8f);
}

// --- Bands -----------------------------------------------------------------------------------------------------------

void Effects::draw_trail(const Sight& sight, const Particle& middle, float wide, float life, const Colour& colour, float strength) {
    Band& band = find_band(sight);
    band.colour = colour;
    band.hot = colour * 0.5f + Colour{0.6f, 0.6f, 0.6f};
    band.life = life;
    band.strength = strength * shown_part_;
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

// What rises from the floor there when something comes down on it.
// The middle of its picture.
Effects::Pixel Effects::pixel_of(const Instance& self, double across, double down) const {
    const Drawing::Sprite* const sprite = drawing_.find_sprite(self.sprite);
    const double x = static_cast<double>(self.x), y = static_cast<double>(self.y);
    if (!sprite) return {x, y};
    return {x - sprite->origin_x + sprite->width * (0.5 + 0.5 * across), y - sprite->origin_y + sprite->height * (0.5 + 0.5 * down)};
}

Particle Effects::middle_of(const Sight& sight) const {
    const Pixel pixel = pixel_of(*sight.instance, 0, 0);
    return on(sight, pixel.x, pixel.y);
}

Particle Effects::part_of(const Sight& sight, float across, float down) const {
    const Pixel pixel = pixel_of(*sight.instance, static_cast<double>(across), static_cast<double>(down));
    Particle place = on(sight, pixel.x, pixel.y);
    place.depth.row = 1;
    return place;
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
