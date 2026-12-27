#include "view/glimmers.h"

#include <algorithm>
#include <cmath>

#include "view/look.h"

namespace beyond {

namespace {

constexpr float kUpright = static_cast<float>(kSolidRise);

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

void Glimmers::clear() {
    veins_.clear();
    clusters_.clear();
}

void Glimmers::grow(const RoomModel& room, int place) {
    constexpr float kApart = 34;                             // pixels between two of them
    constexpr int kWays[3][2] = {{0, -1}, {-1, 0}, {1, 0}};  // to the walls that the camera sees, the first one in full
    clear();
    const float wide = static_cast<float>(room.right - room.left), high = static_cast<float>(room.bottom - room.top);
    const float large = wide * high / (256 * 256);
    const size_t veins = static_cast<size_t>(std::lround(7 * large)), clusters = static_cast<size_t>(std::lround(2 * large));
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
        if (clusters_.size() < clusters) {
            clusters_.push_back({face.foot, own(seed, 4)});
        } else if (veins_.size() >= veins || !add_vein(face, seed)) {
            continue;
        }
        taken.push_back(face.foot);
    }
}

// Specks of different sizes, thrown over a place of it. Along a line they would look like a crack.
bool Glimmers::add_vein(const WallFace& face, int seed) {
    Vein vein;
    vein.own = own(seed, 5);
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
    return place.x > camera.x - camera.aside(kAside) && place.x < camera.x + camera.width() + camera.aside(kAside) && place.y > camera.north() - kAside && place.y < camera.south() + kAside;
}

void Glimmers::show(const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) const {
    if (now.dark <= 0) return;
    for (const Vein& vein : veins_) {
        if (is_seen(now.camera, vein.specks.front())) show_vein(vein, now, shown);
    }
    for (const Cluster& cluster : clusters_) {
        if (is_seen(now.camera, cluster.foot)) show_cluster(cluster, now, shown, pieces);
    }
}

// Every face of the ore looks another way, so other specks shine with every step that he takes. While he stands they do, too.
void Glimmers::show_vein(const Vein& vein, const Now& now, std::vector<Particle>& shown) {
    constexpr float kReach = 135;
    constexpr Colour kGold{1.18f, 0.74f, 0.30f}, kPale{1.16f, 0.98f, 0.66f};
    if (!now.has_link) return;
    for (const Particle& speck : vein.specks) {
        const float near = std::max(1 - std::hypot(speck.x - now.link_x, speck.y - now.link_y) / kReach, 0.0f);
        const float shine = 0.5f + 0.5f * std::sin(now.link_x * 0.11f + now.link_y * 0.08f + speck.turn);
        const float much = near * (0.16f + 0.84f * shine * shine * shine * shine) * now.dark;
        if (much < 0.02f) continue;
        const Colour colour = kGold * (1 - 0.6f * shine) + kPale * (0.6f * shine);
        shown.push_back(shining(speck, Particle::kGrain, speck.size * (0.8f + 0.5f * shine), colour, 0.95f * much));
        if (much > 0.3f) shown.push_back(shining(speck, Particle::kSoftLight, 3.2f, kGold, 0.22f * much));
    }
}

// Needles that grow out of the floor in all directions, each with a light side and a dark one.
void Glimmers::show_cluster(const Cluster& cluster, const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) {
    constexpr int kNeedles = 5;
    constexpr Colour kLight{0.20f, 0.52f, 0.58f}, kDark{0.03f, 0.13f, 0.18f}, kTip{0.42f, 0.78f, 0.80f};
    const int seed = static_cast<int>(cluster.own * 9973);
    const float breath = 0.85f + 0.15f * std::sin(now.time * 0.011f + cluster.own * 40);
    for (int i = 0; i < kNeedles; i++) {
        const float place = (static_cast<float>(i) + between(seed, 10 + i, -0.3f, 0.3f)) / (kNeedles - 1) * 2 - 1, middle = 1 - place * place;
        const float high = (2.0f + 5.0f * middle) * between(seed, 20 + i, 0.6f, 1.1f), half = (0.50f + 0.65f * middle) * between(seed, 30 + i, 0.7f, 1.1f);
        const float x = cluster.foot.x + place * 3.1f, y = cluster.foot.y + between(seed, 60 + i, -1.2f, 1.2f), lean = place * high * 0.5f + between(seed, 40 + i, -0.5f, 0.5f);
        const auto point = [&](float side, float up, const Colour& colour) {
            return ParticleDrawing::Piece::Point{x + side + lean * up, y, cluster.foot.z + up * high * kUpright, colour * breath, now.dark};
        };
        for (const bool lit : {true, false}) {
            const Colour& face = lit ? kLight : kDark;
            const float side = lit ? -half : half;
            ParticleDrawing::Piece piece;
            piece.depth = cluster.foot.depth;
            piece.covers = 1;
            piece.points[0] = point(side * 0.8f, 0, face * 0.15f);
            piece.points[1] = point(0, 0, face * 0.15f);
            piece.points[2] = point(0, 1, lit ? kTip : kLight);
            piece.points[3] = point(side, 0.68f, face);
            pieces.push_back(piece);
        }
    }
    Particle middle = cluster.foot;
    middle.z += 3 * kUpright;
    shown.push_back(shining(middle, Particle::kSoftLight, 13, kLight, 0.13f * breath * now.dark));
    Particle floor = cluster.foot;
    floor.z += 0.3f;
    shown.push_back(shining(floor, Particle::kPool, 15, kLight, 0.13f * breath * now.dark));
}

}  // namespace beyond
