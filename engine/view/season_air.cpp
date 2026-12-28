#include "view/season_air.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/cells.h"
#include "view/cover.h"
#include "view/figure_light.h"
#include "view/leaf_fall.h"
#include "view/raked_leaves.h"
#include "view/stage.h"
#include "view/wall_face.h"
#include "view/water.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2832f;
constexpr float kBelowAll = -380;  // What lies on the ground comes before all that stands there.
constexpr int kWhirls = 210;       // steps
constexpr int kStays = 1 << 20;    // so long
constexpr Colour kOld{0.40f, 0.26f, 0.13f};  // what all of them become

bool is_autumn(const LeafFall& fall) { return fall.season.is(Season::kAutumn); }
bool is_near_picture(const TiltedCamera& camera, float x, float y) {
    constexpr double kBeside = 60;
    const double across = static_cast<double>(x) - camera.x, down = static_cast<double>(y);
    return across > -kBeside && across < camera.width() + kBeside && down > camera.north() - kBeside && down < camera.south() + 2 * kBeside;
}

}  // namespace

void SeasonAir::clear() {
    loose_.clear();
    whirl_ = {};
}

const LeafFall* SeasonAir::fall_at(float x, float y, float& much) const {
    const RoomModel* const room = rooms_.room_at(static_cast<double>(x), static_cast<double>(y));
    const LeafFall* const fall = room ? room->fall[rooms_.is_low(static_cast<double>(x), static_cast<double>(y)) ? 0 : 1].get() : nullptr;
    much = fall ? fall->at(x - static_cast<float>(room->left), y - static_cast<float>(room->top)) : 0;
    return fall;
}

float SeasonAir::light_at(const Now& now, const Particle& place) const {
    constexpr float kFlat = 0.50f;
    const float shade = now.lighting.shade_at(static_cast<double>(place.x), static_cast<double>(place.y), place.depth.low);
    return kFlat * (1 - (1 - Lighting::kShade) * shade);
}

void SeasonAir::colour(const LeafFall& fall, Particle& leaf, float light) {
    const RoomModel* const room = rooms_.room_at(static_cast<double>(leaf.x), static_cast<double>(leaf.y));
    if (!room) return;
    const double first = static_cast<double>(dice_.roll()), second = static_cast<double>(dice_.roll());
    leaf.colour = fallen_tone(fall.colours_at(leaf.x - static_cast<float>(room->left), leaf.y - static_cast<float>(room->top), first, second), fall.season, static_cast<double>(dice_.roll()));
    if (is_autumn(fall)) leaf.colour = mix(leaf.colour, kOld, 0.35f);
    leaf.last = leaf.colour = leaf.colour * light;
    leaf.shape = Particle::kLeaf;
    leaf.size = is_autumn(fall) ? dice_.between(1.35f, 1.95f) : dice_.between(0.75f, 1.05f);
    leaf.seed = static_cast<uint8_t>(dice_.between(0, 63));
    leaf.turn = dice_.between(0, kRound);
    leaf.flips = dice_.between(0.06f, 0.14f);
    leaf.shades = 0.3f;
}

bool SeasonAir::find_leaf(const Now& now, float least, Particle& leaf) {
    leaf.x = static_cast<float>(now.camera.x + now.camera.width() * static_cast<double>(dice_.roll()));
    leaf.y = static_cast<float>(now.camera.north() + (now.camera.south() - now.camera.north()) * static_cast<double>(dice_.roll()));
    float much = 0;
    const LeafFall* const fall = fall_at(leaf.x, leaf.y, much);
    if (!fall || much < least || !stand_on(rooms_, leaf) || rooms_.has_liquid(static_cast<double>(leaf.x), static_cast<double>(leaf.y))) return false;
    colour(*fall, leaf, light_at(now, leaf));
    return true;
}

// --- Heaps -----------------------------------------------------------------------------------------------------------

void SeasonAir::add_heap(const LeafFall& fall, const Particle& middle, int count, float light) {
    for (int i = 0; i < count; i++) {
        const float way = 2.4f * static_cast<float>(i) + dice_.around(0, 0.5f), far = 8.5f * std::sqrt((static_cast<float>(i) + 0.5f) / static_cast<float>(count));
        Particle leaf;
        leaf.x = middle.x + std::cos(way) * far, leaf.y = middle.y + std::sin(way) * far * 0.8f;
        float much = 0;
        if (fall_at(leaf.x, leaf.y, much) != &fall || much < 0.15f || !stand_on(rooms_, leaf)) continue;
        colour(fall, leaf, light);
        leaf.z += 0.3f;
        leaf.rests = true;
        leaf.age = 1 + static_cast<int>(dice_.between(0, 200));  // so that one half of them lies the other way round
        leaf.life = kStays;
        leaf.fades = 0;
        leaf.depth.row = kBelowAll + 0.01f * static_cast<float>(i);
        loose_.push_back(leaf);
    }
}

// Where the wind has carried most of it, not too close to each other
void SeasonAir::enter(const RoomModel& room, const Now& now) {
    constexpr int kTries = 700, kLeaves = 22;
    constexpr size_t kMost = 14;
    constexpr float kApart = 46, kLeast = 0.42f;
    clear();
    last_ = now.heroes;
    std::vector<Particle> middles;
    for (int i = 0; i < kTries && middles.size() < kMost; i++) {
        Particle middle;
        middle.x = static_cast<float>(room.left + (room.right - room.left) * static_cast<double>(dice_.roll()));
        middle.y = static_cast<float>(room.top + (room.bottom - room.top) * static_cast<double>(dice_.roll()));
        float much = 0;
        const LeafFall* const fall = fall_at(middle.x, middle.y, much);
        if (!fall || !is_autumn(*fall) || much < kLeast || !stand_on(rooms_, middle)) continue;
        if (std::any_of(middles.begin(), middles.end(), [&](const Particle& other) { return std::hypot(other.x - middle.x, other.y - middle.y) < kApart; })) continue;
        middles.push_back(middle);
        add_heap(*fall, middle, static_cast<int>(kLeaves * (0.45f + 0.55f * now.much)), light_at(now, middle));
    }
}

// Where he runs they fly up to both sides of him, and some along his way.
void SeasonAir::kick(const Now& now, const Heroes::Place& hero, Particles& particles) {
    constexpr float kNear = 8.5f, kRuns = 0.55f, kJumps = 9;
    const Heroes::Place* const last = last_.find(hero.hero);
    if (!last) return;
    const float his_x = static_cast<float>(hero.x), his_y = static_cast<float>(hero.y);
    const float way_x = his_x - static_cast<float>(last->x), way_y = his_y - static_cast<float>(last->y), fast = std::hypot(way_x, way_y);
    if (fast < kRuns || fast > kJumps) return;
    const auto fly = [&](Particle& leaf, float from_x, float from_y) {
        const float far = std::max(std::hypot(from_x, from_y), 0.5f), speed = dice_.between(0.40f, 1.15f) * std::min(fast, 2.0f);
        leaf.across = from_x / far * speed * 0.8f + way_x * dice_.between(0.15f, 0.6f);
        leaf.down = from_y / far * speed * 0.6f + way_y * dice_.between(0.15f, 0.6f);
        leaf.up = dice_.between(0.65f, 1.55f);
        leaf.spin = dice_.around(0, 0.16f);
        leaf.flips = dice_.between(0.10f, 0.24f);
    };
    for (Particle& leaf : loose_) {
        const float from_x = leaf.x - his_x, from_y = leaf.y - his_y;
        if (!leaf.rests || std::hypot(from_x, from_y * 1.3f) > kNear || dice_.roll() > 0.4f) continue;
        leaf.rests = false;
        leaf.depth.row = 0;
        fly(leaf, from_x, from_y);
    }
    // And some of those that the ground shows
    float much = 0;
    const LeafFall* const fall = fall_at(his_x, his_y, much);
    if (!fall || dice_.roll() > (much - 0.12f) * (is_autumn(*fall) ? 0.34f : 0.12f) * now.much) return;
    Particle leaf;
    leaf.x = his_x + dice_.around(0, 4), leaf.y = his_y + dice_.around(1, 2);
    if (!stand_on(rooms_, leaf)) return;
    colour(*fall, leaf, light_at(now, leaf));
    fly(leaf, leaf.x - his_x, leaf.y - his_y);
    leaf.z += 0.5f;
    leaf.weight = 0.040f, leaf.drag = 0.035f, leaf.sways = 0.2f, leaf.bounce = 0;
    leaf.life = static_cast<int>(dice_.between(120, 260)), leaf.fades = 0.25f;
    particles.add(leaf, 0.8f);
}

// Through the air and down again, where it may lie
void SeasonAir::move(Particle& leaf) const {
    constexpr float kWeight = 0.042f, kDrag = 0.96f;
    leaf.age++;
    leaf.across *= kDrag, leaf.down *= kDrag, leaf.up = leaf.up * kDrag - kWeight;
    leaf.turn += leaf.spin;
    Particle next = leaf;
    const float sway = 0.25f * std::cos(static_cast<float>(leaf.age) * 0.13f + static_cast<float>(leaf.seed));
    next.x += leaf.across + sway, next.y += leaf.down;
    if (stand_on(rooms_, next) && next.depth.low == leaf.depth.low && !rooms_.has_liquid(static_cast<double>(next.x), static_cast<double>(next.y))) leaf.x = next.x, leaf.y = next.y;
    else leaf.across = leaf.down = 0;
    leaf.z += leaf.up;
    if (leaf.z > leaf.under + 0.3f) return;
    leaf.z = leaf.under + 0.3f;
    leaf.rests = true;
    leaf.depth.row = kBelowAll;
}

// --- Out of the crowns -----------------------------------------------------------------------------------------------

void SeasonAir::shed(const Now& now, Particles& particles) {
    const float x = static_cast<float>(now.camera.x + now.camera.width() * static_cast<double>(dice_.roll()));
    const float y = static_cast<float>(now.camera.north() + (now.camera.south() - now.camera.north()) * static_cast<double>(dice_.roll()));
    const Cover crown = cover_at(rooms_, static_cast<double>(x), static_cast<double>(y), now.camera.eye());
    if (crown.on != Cover::kLeaves || crown.z < 14) return;  // a hedge keeps its leaves.
    Particle leaf;
    leaf.x = x, leaf.y = crown.y;
    float much = 0;
    const LeafFall* const fall = fall_at(leaf.x, leaf.y, much);
    if (!fall || much < 0.25f) return;
    colour(*fall, leaf, 0.9f);
    const bool autumn = is_autumn(*fall);
    leaf.y += 4, leaf.z = crown.z;
    leaf.depth.low = rooms_.is_low(static_cast<double>(leaf.x), static_cast<double>(leaf.y));
    leaf.up = 0.05f, leaf.drag = 0.040f, leaf.bounce = 0;
    leaf.weight = autumn ? 0.012f : 0.007f, leaf.wind = autumn ? 0.8f : 1.1f;
    leaf.sways = dice_.between(0.25f, 0.5f), leaf.spin = dice_.around(0, 0.05f);
    leaf.opens = 10, leaf.fades = 0.2f;
    leaf.life = static_cast<int>(dice_.between(380, 620));
    particles.add(leaf);
}

void SeasonAir::step(const Now& now, Particles& particles) {
    constexpr float kShedsInAutumn = 26, kShedsInSpring = 60, kDances = 640;
    const RoomModel* const room = rooms_.current();
    if (!room || !is_there(*room)) return;
    clock_++;
    const bool autumn = room->season.is(Season::kAutumn);
    if (dice_.roll() * (autumn ? kShedsInAutumn : kShedsInSpring) < now.much) shed(now, particles);
    for (const Heroes::Place& hero : now.heroes) kick(now, hero, particles);
    last_ = now.heroes;
    for (Particle& leaf : loose_) {
        if (!leaf.rests) move(leaf);
    }
    // What is wet does not dance.
    if (clock_ - whirl_.began < kWhirls || now.lighting.hour().rain > 0 || dice_.roll() * (autumn ? kDances : 2 * kDances) > 1) return;
    for (int i = 0; i < 24; i++) {
        if (!find_leaf(now, autumn ? 0.40f : 0.25f, whirl_.middle) || now.heroes.is_near(static_cast<double>(whirl_.middle.x), static_cast<double>(whirl_.middle.y), 24)) continue;
        whirl_.began = clock_, whirl_.light = light_at(now, whirl_.middle);
        return;
    }
}

// --- In the picture --------------------------------------------------------------------------------------------------

// They go round each other, up and slowly to the west, and lie down again.
void SeasonAir::draw_whirl(std::vector<Particle>& shown) const {
    constexpr int kMost = 9;
    const int age = clock_ - whirl_.began;
    float much = 0;
    const LeafFall* const fall = age < kWhirls ? fall_at(whirl_.middle.x, whirl_.middle.y, much) : nullptr;
    if (!fall) return;
    const RoomModel* const room = rooms_.room_at(static_cast<double>(whirl_.middle.x), static_cast<double>(whirl_.middle.y));
    const float part = static_cast<float>(age) / kWhirls, risen = std::sin(part * kRound / 2);
    for (int i = 0; i < kMost; i++) {
        const auto own = [&](int which) { return static_cast<float>(chance(whirl_.began, i, which)); };
        const float turn = kRound * static_cast<float>(i) / kMost + static_cast<float>(age) * (0.075f + 0.03f * own(780)), far = (2.5f + 6 * own(781)) * (0.45f + 0.55f * risen);
        Particle leaf = whirl_.middle;
        leaf.colour = leaf.last = fallen_tone(fall->colours_at(leaf.x - static_cast<float>(room->left), leaf.y - static_cast<float>(room->top), static_cast<double>(own(782)), static_cast<double>(own(783))), fall->season, static_cast<double>(own(784))) * whirl_.light;
        leaf.x += std::cos(turn) * far - 9 * part, leaf.y += std::sin(turn) * far * 0.8f + 2 * part;
        leaf.z += 0.4f + (3 + 15 * own(785)) * risen * risen;
        leaf.size *= 0.85f + 0.3f * own(786);
        leaf.seed = static_cast<uint8_t>(own(787) * 63);
        leaf.turn = kRound * own(788) + static_cast<float>(age) * 0.05f;
        leaf.age = std::max(age, 1), leaf.life = kWhirls, leaf.opens = 14, leaf.fades = 0.12f;
        shown.push_back(leaf);
    }
}

// Each lies on the water at a place that goes with the stream, and comes back to where it was after a long way. So nobody has to remember anything of them.
void SeasonAir::draw_drift(const Now& now, std::vector<ParticleDrawing::Piece>& pieces) const {
    using Part = ParticleDrawing::Piece;
    constexpr int kMost = 34;
    constexpr double kWide = 300, kHigh = 280;
    constexpr float kShore = 3.2f, kLit = 0.25f;
    const RoomModel* const room = rooms_.current();
    const LeafFall* const fall = room->fall[0] ? room->fall[0].get() : room->fall[1].get();
    const bool autumn = is_autumn(*fall);
    const LiquidLook& water = look_of(Liquid::kBlue, room->floor, true);
    const auto within = [](double at, double length) { return at - std::floor(at / length) * length; };
    for (int i = 0; i < static_cast<int>(kMost * (0.4f + 0.6f * now.much)); i++) {
        const auto own = [&](int which) { return chance(i, 77, which); };
        const double left = now.camera.x - 20, top = now.camera.north() - 20;
        const float x = static_cast<float>(within(own(790) * kWide + clock_ * static_cast<double>(water.stream[0]) - left, kWide) + left);
        const float y = static_cast<float>(within(own(791) * kHigh + clock_ * static_cast<double>(water.stream[1]) * (0.85 + 0.3 * own(792)) - top, kHigh) + top);
        const auto is_water = [&](float across, float down) { return rooms_.has_liquid(static_cast<double>(x + across), static_cast<double>(y + down)); };
        Particle place;
        place.x = x, place.y = y;
        if (!is_water(0, 0) || !stand_on(rooms_, place)) continue;
        // At the shore it is gone.
        float there = 1;
        for (const float side : {-1.0f, 1.0f}) there *= (is_water(side * kShore, 0) ? 1.0f : 0.0f) * (is_water(0, side * kShore * 1.6f) ? 1.0f : 0.0f) * (is_water(0, side * kShore * 3) ? 1.0f : 0.5f);
        if (there <= 0) continue;
        const Colour tone = fallen_tone(fall->colours_at(x - static_cast<float>(room->left), y - static_cast<float>(room->top), own(793), own(794)), fall->season, own(795));
        const Colour light = light_on(now.lighting, now.camera, static_cast<double>(x), static_cast<double>(y), static_cast<double>(place.z), kLit).on_all_sides();
        const float half = (autumn ? 1.9f : 0.85f) * static_cast<float>(0.8 + 0.4 * own(796)), wide = half * (autumn ? 0.52f : 0.72f), way = static_cast<float>(own(797) * 6.2832 + clock_ * 0.004 * (own(798) - 0.5));
        const float ahead_x = std::cos(way), ahead_y = std::sin(way);
        const auto add = [&](float side, float bright, const Colour& colour, float by, float covers) {
            Part& piece = pieces.emplace_back();
            const auto point = [&](float along, float aside) {
                return Part::Point{x + by + ahead_x * along * half - ahead_y * aside * wide * side, y + by + ahead_y * along * half + ahead_x * aside * wide * side, place.z + 0.6f,
                                    {colour.red * bright, colour.green * bright, colour.blue * bright}, there};
            };
            piece.points[0] = point(-1, 0), piece.points[1] = point(-0.35f, 1), piece.points[2] = point(0.45f, 0.85f), piece.points[3] = point(1, 0);
            piece.covers = covers;
            piece.depth = place.depth;
            piece.depth.row = kBelowAll;
        };
        const Colour shown{tone.red * light.red, tone.green * light.green, tone.blue * light.blue};
        for (const float side : {-1.0f, 1.0f}) add(side, 1, {}, 0.7f, 0.22f);  // its shade in the water
        add(-1, 1.05f, shown, 0, 1), add(1, 0.86f, shown, 0, 1);
    }
}

// Two threads that wind round each other. They stand still on the heap, sway further the higher they get, and become wider and thinner until nobody sees them any more. All of that
// follows from the time alone, so they are there as soon as one comes.
void SeasonAir::draw_smoke(const RoomModel& room, const Now& now, std::vector<ParticleDrawing::Piece>& pieces) const {
    using Part = ParticleDrawing::Piece;
    constexpr int kParts = 14;
    constexpr float kLong = 76, kLit = 0.25f;  // pixels over the heap
    constexpr Colour kSmoke{0.84f, 0.85f, 0.90f};
    const float dry = 1 - now.lighting.hour().rain;
    if (!RakedLeaves::are_in(room.props) || dry <= 0) return;
    const float x = static_cast<float>(room.props.x + RakedLeaves::kX) - 3, y = static_cast<float>(room.props.y + RakedLeaves::kY) + 1, foot = static_cast<float>(RakedLeaves::kHigh) + (now.camera.is_around() ? kWallHeight : 0);
    if (!is_near_picture(now.camera, x, y)) return;
    const Colour light = light_on(now.lighting, now.camera, static_cast<double>(x), static_cast<double>(y), static_cast<double>(foot), kLit).on_all_sides();
    const Colour smoke{kSmoke.red * light.red, kSmoke.green * light.green, kSmoke.blue * light.blue};
    const float time = static_cast<float>(clock_ % 200000);
    for (const float thread : {0.0f, 1.0f}) {
        const auto point = [&](int number, float side) {
            const float part = static_cast<float>(number) / kParts, up = kLong * part, turn = thread * 2.4f;
            const float sway = part * (3.4f * std::sin(up * 0.080f - time * 0.034f + turn) + 1.5f * std::sin(up * 0.190f - time * 0.057f + turn * 2)) - 9 * part * part;
            const float strength = dry * (thread > 0 ? 0.26f : 0.40f) * std::min(0.35f + 9 * part, 1.0f) * (1 - part) * (1 - 0.4f * part);
            return Part::Point{x + sway + side * (0.6f + 4.6f * part), y, foot + up, smoke, side == 0 ? strength : 0.0f};
        };
        for (int i = 0; i < kParts; i++) {
            for (const float side : {-1.0f, 1.0f}) {
                Part& piece = pieces.emplace_back();
                piece.points[0] = point(i, 0), piece.points[1] = point(i, side), piece.points[2] = point(i + 1, side), piece.points[3] = point(i + 1, 0);
                piece.covers = 1;
                piece.depth.level = kLevelHighest;
            }
        }
    }
}

void SeasonAir::draw(const Now& now, std::vector<Particle>& shown, std::vector<ParticleDrawing::Piece>& pieces) const {
    const RoomModel* const room = rooms_.current();
    if (!room || !is_there(*room)) return;
    std::copy_if(loose_.begin(), loose_.end(), std::back_inserter(shown), [&](const Particle& leaf) { return is_near_picture(now.camera, leaf.x, leaf.y); });
    draw_whirl(shown);
    draw_drift(now, pieces);
    draw_smoke(*room, now, pieces);
}

}  // namespace beyond
