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
    cracks_.clear();
    veins_.clear();
    clusters_.clear();
}

void Glimmers::grow(const RoomModel& room, int place) {
    constexpr float kApart = 34;                             // pixels between two of them
    constexpr int kWays[3][2] = {{0, -1}, {-1, 0}, {1, 0}};  // to the walls that the camera sees, the first one in full
    clear();
    const float wide = static_cast<float>(room.right - room.left), high = static_cast<float>(room.bottom - room.top);
    const float large = wide * high / (256 * 256);
    const size_t cracks = static_cast<size_t>(std::lround(2 * large)), veins = static_cast<size_t>(std::lround(7 * large)), clusters = static_cast<size_t>(std::lround(2 * large));
    size_t split = 0;  // walls with a crack. Its branches are cracks, too
    std::vector<Particle> taken;
    for (int i = 0; i < static_cast<int>(120 * large); i++) {
        const int seed = place * 977 + i * 31;
        const bool is_crack = split < cracks && i < static_cast<int>(40 * large);
        const int* const way = kWays[is_crack ? 0 : static_cast<size_t>(own(seed, 1) * 2.99f)];
        Particle from;
        from.x = static_cast<float>(room.left) + wide * own(seed, 2);
        from.y = static_cast<float>(room.top) + high * own(seed, 3);
        WallFace face;
        if (!WallFace::find(rooms_, from, way[0], way[1], face)) continue;
        if (std::any_of(taken.begin(), taken.end(), [&](const Particle& one) { return std::hypot(one.x - face.foot.x, one.y - face.foot.y) < kApart; })) continue;
        if (is_crack) {
            if (!add_crack(face, seed)) continue;
            split++;
        } else if (clusters_.size() < clusters) {
            clusters_.push_back({face.foot, own(seed, 4)});
        } else if (veins_.size() >= veins || !add_vein(face, seed)) {
            continue;
        }
        taken.push_back(face.foot);
    }
}

// One that is long and crooked, and a few short ones that leave it.
bool Glimmers::add_crack(const WallFace& face, int seed) {
    const float length = between(seed, 6, 20, 34), lean = between(seed, 7, -0.011f, 0.011f), part = between(seed, 8, 0.16f, 0.5f);
    if (!run_crack(face, {-0.5f * length, length, part, lean, 0.40f}, seed)) return false;
    for (int i = 0; i < 3; i++) {
        const float from = (between(seed, 10 + i, 0.15f, 0.8f) - 0.5f) * length, up = i % 2 ? -1.0f : 1.0f;
        run_crack(face, {from, between(seed, 13 + i, 4, 9), part + lean * (from + 0.5f * length), up * between(seed, 16 + i, 0.02f, 0.05f), 0.24f}, seed + 7 * (i + 1));
    }
    return true;
}

// False where the wall ends or turns.
bool Glimmers::run_crack(const WallFace& face, const Course& course, int seed) {
    const bool is_steep = std::fabs(course.lean) > 0.015f;
    const float step = is_steep ? 0.7f : 1.4f, crooked = is_steep ? 0.05f : 0.03f;
    Crack crack;
    crack.own = own(seed, 5);
    const int count = std::max(static_cast<int>(course.length / step), 3);
    float aside = 0;
    for (int i = 0; i <= count; i++) {
        const float along = course.begin + static_cast<float>(i) * step;
        Particle from = face.foot;
        from.x += static_cast<float>(-face.down) * along - 3 * static_cast<float>(face.across);
        from.y += static_cast<float>(face.across) * along - 3 * static_cast<float>(face.down);
        WallFace there;
        if (!WallFace::find(rooms_, from, face.across, face.down, there)) return false;
        if (std::fabs(face.across != 0 ? there.foot.x - face.foot.x : there.foot.y - face.foot.y) > 1.5f) return false;
        aside = aside * 0.7f + between(seed, 100 + i, -crooked, crooked);
        const float middle = 1 - std::fabs(static_cast<float>(i) / static_cast<float>(count) * 2 - 1), rough = own(seed, 200 + i);
        // Here and there it is closed.
        const float half = rough < 0.14f ? 0.05f : course.wide * std::sqrt(middle) * (0.4f + 0.8f * rough);
        Crack::Node node;
        node.at = there.at(std::clamp(course.part + course.lean * (along - course.begin) + aside, 0.04f, 0.8f));
        node.half = half;
        node.heat = between(seed, 300 + i / 3, 0.25f, 1) * (0.4f + 0.6f * middle);
        crack.nodes.push_back(node);
    }
    find_sides(crack, face);
    cracks_.push_back(std::move(crack));
    return true;
}

void Glimmers::find_sides(Crack& crack, const WallFace& face) {
    const float lean = face.deep / face.high;  // of the face, for every pixel up
    for (size_t i = 0; i < crack.nodes.size(); i++) {
        const Particle &before = crack.nodes[i > 0 ? i - 1 : 0].at, &after = crack.nodes[std::min(i + 1, crack.nodes.size() - 1)].at;
        const float along = (after.x - before.x) * static_cast<float>(-face.down) + (after.y - before.y) * static_cast<float>(face.across);
        const float up = (after.z - before.z) / kUpright, length = std::max(std::hypot(along, up), 0.01f);
        const float aside = -up / length, rise = along / length * kUpright;
        Crack::Node& node = crack.nodes[i];
        node.side_x = static_cast<float>(-face.down) * aside + static_cast<float>(face.across) * lean * rise;
        node.side_y = static_cast<float>(face.across) * aside + static_cast<float>(face.down) * lean * rise;
        node.side_z = rise;
    }
}

// Specks of different sizes, thrown along a line.
bool Glimmers::add_vein(const WallFace& face, int seed) {
    Vein vein;
    vein.own = own(seed, 5);
    const int many = 7 + static_cast<int>(6 * own(seed, 6));
    const float half = between(seed, 7, 7, 14), middle = between(seed, 8, 0.25f, 0.6f), rises = between(seed, 9, -0.28f, 0.28f);
    for (int i = 0; i < many; i++) {
        const float along = between(seed, 20 + i, -1, 1), beside = between(seed, 40 + i, -0.06f, 0.06f);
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
    return place.x > camera.x - kAside && place.x < camera.x + camera.width() + kAside && place.y > camera.north() - kAside && place.y < camera.south() + kAside;
}

// The faint fire is only seen before the dark. Beside a lamp it would be a red line.
float Glimmers::glows(const Crack& crack, const Now& now) {
    const Particle& middle = crack.nodes[crack.nodes.size() / 2].at;
    const float hidden = 1 - now.lighting.shown_at(static_cast<double>(middle.x), static_cast<double>(middle.y));
    return now.dark * hidden * hidden;
}

bool Glimmers::find_fire(const Now& now, Dice& dice, Particle& place) const {
    constexpr float kLeast = 0.4f;
    if (cracks_.empty()) return false;
    const Crack& crack = cracks_[static_cast<size_t>(dice.roll() * 0.999f * static_cast<float>(cracks_.size()))];
    place = crack.nodes[static_cast<size_t>(dice.between(0.25f, 0.75f) * static_cast<float>(crack.nodes.size()))].at;
    return is_seen(now.camera, place) && glows(crack, now) > kLeast;
}

void Glimmers::show(const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) const {
    if (now.dark <= 0) return;
    for (const Crack& crack : cracks_) {
        if (is_seen(now.camera, crack.nodes.front().at)) show_crack(crack, now, shown, pieces);
    }
    for (const Vein& vein : veins_) {
        if (is_seen(now.camera, vein.specks.front())) show_vein(vein, now, shown);
    }
    for (const Cluster& cluster : clusters_) {
        if (is_seen(now.camera, cluster.foot)) show_cluster(cluster, now, shown, pieces);
    }
}

// The fire behind it comes and goes slowly, and not everywhere at once. The rock beside it has a little of its light.
void Glimmers::show_crack(const Crack& crack, const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) {
    constexpr Colour kHot{1.15f, 0.50f, 0.14f}, kGlow{0.72f, 0.13f, 0.03f};
    const float much = glows(crack, now);
    if (much < 0.02f) return;
    const auto heat = [&](size_t i) { return crack.nodes[i].heat * (0.72f + 0.28f * std::sin(now.time * 0.013f + crack.own * 60 - static_cast<float>(i) * 0.21f)); };
    for (const float wide : {3.0f, 1.0f}) {
        for (size_t i = 0; i + 1 < crack.nodes.size(); i++) {
            ParticleDrawing::Piece piece;
            piece.depth = crack.nodes[i].at.depth;
            const auto corner = [&](size_t number, float side) {
                constexpr float kThinnest = 0.2f;  // a finer line would break up into dots, so it gets fainter instead
                const Crack::Node& node = crack.nodes[number];
                const float half = std::max(node.half, kThinnest), far = side * half * wide, hot = heat(number);
                const Colour colour = wide > 1 ? kGlow : kGlow * (1 - hot) + kHot * hot;
                const float strength = (wide > 1 ? 0.16f : 0.80f) * (0.35f + 0.65f * hot) * much * node.half / half;
                return ParticleDrawing::Piece::Point{node.at.x + node.side_x * far, node.at.y + node.side_y * far, node.at.z + node.side_z * far, colour, strength};
            };
            piece.points[0] = corner(i, 1);
            piece.points[1] = corner(i + 1, 1);
            piece.points[2] = corner(i + 1, -1);
            piece.points[3] = corner(i, -1);
            pieces.push_back(piece);
        }
    }
    for (size_t i = 3; i + 3 < crack.nodes.size(); i += 5) shown.push_back(shining(crack.nodes[i].at, Particle::kSoftLight, 12, kGlow, 0.10f * heat(i) * much));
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
