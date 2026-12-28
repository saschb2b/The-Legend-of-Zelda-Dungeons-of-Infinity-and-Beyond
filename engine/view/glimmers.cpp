#include "view/glimmers.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

float own(int seed, int which) { return static_cast<float>(chance(seed, which, 971)); }
float between(int seed, int which, float least, float most) { return least + (most - least) * own(seed, which); }

// One that is only in this picture.
Particle shining(const Particle& at, Particle::Shape shape, float size, const Colour& colour, float strength) {
    Particle one = at;
    one.shape = shape;
    one.light = Particle::kShines;
    one.size = size;
    one.colour = one.last = colour;
    one.strength = strength;
    one.age = 1;
    one.life = 1000;
    return one;
}

}  // namespace

void Glimmers::clear() { veins_.clear(); }

void Glimmers::grow(const RoomModel& room, int place) {
    constexpr float kApart = 34;                             // pixels between two of them
    constexpr int kWays[3][2] = {{0, -1}, {-1, 0}, {1, 0}};  // to the walls that the camera sees, the first one in full
    clear();
    const float wide = static_cast<float>(room.right - room.left), high = static_cast<float>(room.bottom - room.top);
    const float large = wide * high / (256 * 256);
    const size_t veins = static_cast<size_t>(std::lround(7 * large));
    std::vector<Particle> taken;
    for (int i = 0; i < static_cast<int>(120 * large); i++) {
        const int seed = place * 977 + i * 31;
        const int* const way = kWays[static_cast<size_t>(own(seed, 1) * 2.99f)];
        Particle from;
        from.x = static_cast<float>(room.left) + wide * own(seed, 2);
        from.y = static_cast<float>(room.top) + high * own(seed, 3);
        WallFace face;
        if (!WallFace::find(rooms_, from, way[0], way[1], face)) continue;
        if (std::any_of(taken.begin(), taken.end(), [&](const Particle& one) { return std::hypot(one.x - face.foot.x, one.y - face.foot.y) < kApart; })) continue;
        if (veins_.size() < veins && add_vein(face, seed)) taken.push_back(face.foot);
    }
}

// Specks of different sizes, thrown over a place of it. Along a line they would look like a crack.
bool Glimmers::add_vein(const WallFace& face, int seed) {
    Vein vein;
    const int many = 7 + static_cast<int>(6 * own(seed, 6));
    const float half = between(seed, 7, 5, 9), middle = between(seed, 8, 0.25f, 0.6f), rises = between(seed, 9, -0.12f, 0.12f);
    for (int i = 0; i < many; i++) {
        const float along = between(seed, 20 + i, -1, 1), beside = between(seed, 40 + i, -0.20f, 0.20f);
        WallFace there = face;
        there.foot.x += static_cast<float>(-face.down) * along * half;
        there.foot.y += static_cast<float>(face.across) * along * half;
        if (!stand_on(rooms_, there.foot)) continue;
        Particle speck = there.at(std::clamp(middle + rises * along + beside, 0.06f, 0.92f));
        speck.size = between(seed, 60 + i, 0.24f, 0.52f);
        speck.turn = 40 * own(seed, 80 + i);
        vein.specks.push_back(speck);
    }
    if (vein.specks.size() < 4) return false;
    veins_.push_back(std::move(vein));
    return true;
}

bool Glimmers::is_seen(const TiltedCamera& camera, const Particle& place) {
    constexpr double kAside = 40;
    return place.x > camera.first_column(kAside) && place.x < camera.last_column(kAside) && place.y > camera.north() - kAside && place.y < camera.south() + kAside;
}

void Glimmers::show(const Now& now, std::vector<Particle>& shown) const {
    if (now.dark <= 0) return;
    for (const Vein& vein : veins_) {
        if (is_seen(now.camera, vein.specks.front())) show_vein(vein, now, shown);
    }
}

// Each flake looks another way, so with every step that he takes others flash and go out again. That they do only while his lamp or a flame falls on them, or they
// would look like something to pick up.
void Glimmers::show_vein(const Vein& vein, const Now& now, std::vector<Particle>& shown) {
    constexpr Colour kGold{0.98f, 0.62f, 0.26f}, kPale{1.10f, 0.94f, 0.66f};
    constexpr float kLeast = 0.10f;  // of its light, below which nothing shines back
    const Heroes::Place* const hero = now.heroes.nearest(static_cast<double>(vein.specks.front().x), static_cast<double>(vein.specks.front().y));
    if (!hero) return;
    const float hero_x = static_cast<float>(hero->x), hero_y = static_cast<float>(hero->y);
    for (const Particle& speck : vein.specks) {
        const float falls = std::clamp((now.lighting.shown_at(speck.x, speck.y) - kLeast) / (1 - kLeast), 0.0f, 1.0f);
        if (falls <= 0) continue;
        const float turned = 0.5f + 0.5f * std::sin(hero_x * 0.13f + hero_y * 0.10f + speck.turn), flash = turned * turned * turned * turned;
        const float much = falls * (0.22f + 0.78f * flash) * now.dark;
        if (much < 0.02f) continue;
        shown.push_back(shining(speck, Particle::kGrain, speck.size * (0.72f + 0.42f * flash), kGold * (1 - flash) + kPale * flash, much));
    }
}

}  // namespace beyond
