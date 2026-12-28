#include "catalogue/portraits.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "catalogue/mesh.h"
#include "view/atlas.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/plants.h"
#include "view/props.h"
#include "view/rampart_stones.h"

namespace beyond {

namespace {

using Tone = Paints::Tone;

constexpr int kFine = 2;           // so many samples for a pixel, across and down
constexpr double kNearer = 0.07;   // What is added later lies over what is not nearer than this: the game draws in that order.
constexpr Tone kGround{0.47f, 0.50f, 0.53f, 1}, kBehind{0.40f, 0.43f, 0.46f, 1}, kInside{0.42f, 0.09f, 0.12f, 1};

double sine(double degrees) { return std::sin(degrees * 3.14159265358979 / 180); }
double cosine(double degrees) { return std::cos(degrees * 3.14159265358979 / 180); }

// One corner on its way to the picture
struct Point {
    double x = 0, y = 0, near = 0;
    float u = 0, v = 0;
    Vector normal;
    double light = 1;
};

// What all pixels of a face have in common
struct Face {
    Matter::Kind matter = Matter::kStone;
    bool plain = false, flames = false, inside = false;
    int flags = 0;
    // Of a plant
    PlantShape shape = PlantShape::kLeaf;
    LeafForm form = LeafForm::kPointed;
    float own = 0;
    const float (*shades)[3] = nullptr;  // the four colours of such a plant
};

// The picture before it gets smaller
class Canvas {
public:
    Canvas(const Portrait& how, const Sight& sight)
        : how_(how), side_(how.side * kFine), size_(static_cast<size_t>(side_) * static_cast<size_t>(side_)), scale_(how.scale * kFine), right_{cosine(sight.around), sine(sight.around), 0},
          before_{-sine(sight.around), cosine(sight.around), 0}, sine_(sine(sight.above)), cosine_(cosine(sight.above)),
          to_light_(unit(right_ * -0.45 + before_ * 0.62 + Vector{0, 0, 1})), colours_(size_, kBehind), nears_(size_, -1e9f), insides_(size_) {}

    Point see(const Vector& at) const {
        const Vector from = at - how_.middle;
        const double back = dot(from, before_);
        return {side_ / 2.0 + dot(from, right_) * scale_, side_ / 2.0 + (back * sine_ - from.z * cosine_) * scale_, back * cosine_ + from.z * sine_, 0, 0, {}, 1};
    }
    Vector to_eye() const { return before_ * cosine_ + Vector{0, 0, sine_}; }
    const Vector& to_light() const { return to_light_; }

    void lay_ground(const Built& body);
    // `paint` gives the colour of a place on it. What has less than half of it left is not there.
    template <typename Paint>
    void fill(const Point& a, const Point& b, const Point& c, bool is_solid, bool inside, Paint&& paint);
    void cover(const Point& a, const Point& b, const Point& c, bool inside);  // without any colour
    void line(const Point& from, const Point& to, const Tone& tone);          // over everything, as strong as its alpha
    Seen seen() const;
    double differs_from(const Canvas& nearest) const;
    Seen put_into(Pixels& to, int left, int top) const;

private:
    size_t at(int x, int y) const { return static_cast<size_t>(y) * static_cast<size_t>(side_) + static_cast<size_t>(x); }

    const Portrait& how_;
    const int side_;
    const size_t size_;
    const double scale_;
    const Vector right_, before_;  // of whoever looks: to the right, and level towards the eye
    const double sine_, cosine_;
    const Vector to_light_;
    std::vector<Tone> colours_;
    std::vector<float> nears_;
    std::vector<uint8_t> insides_;  // 1: something, 2: its inner side
};

template <typename Paint>
void Canvas::fill(const Point& a, const Point& b, const Point& c, bool is_solid, bool inside, Paint&& paint) {
    const double area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::fabs(area) < 1e-9) return;
    const int left = std::max(static_cast<int>(std::ceil(std::min({a.x, b.x, c.x}) - 0.5)), 0), right = std::min(static_cast<int>(std::floor(std::max({a.x, b.x, c.x}) - 0.5)), side_ - 1);
    const int top = std::max(static_cast<int>(std::ceil(std::min({a.y, b.y, c.y}) - 0.5)), 0), bottom = std::min(static_cast<int>(std::floor(std::max({a.y, b.y, c.y}) - 0.5)), side_ - 1);
    for (int y = top; y <= bottom; y++) {
        for (int x = left; x <= right; x++) {
            const double px = x + 0.5, py = y + 0.5;
            const double second = ((px - a.x) * (c.y - a.y) - (py - a.y) * (c.x - a.x)) / area, third = ((b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x)) / area, first = 1 - second - third;
            if (first < -1e-6 || second < -1e-6 || third < -1e-6) continue;
            const double near = a.near * first + b.near * second + c.near * third;
            const size_t there = at(x, y);
            if (near < static_cast<double>(nears_[there]) - kNearer && !how_.in_order) continue;
            Point here{px, py, near, 0, 0, {}, 1};
            here.u = static_cast<float>(a.u * first + b.u * second + c.u * third);
            here.v = static_cast<float>(a.v * first + b.v * second + c.v * third);
            here.normal = a.normal * first + b.normal * second + c.normal * third;
            here.light = a.light * first + b.light * second + c.light * third;
            const Tone tone = paint(here);
            Tone& colour = colours_[there];
            if (is_solid) {
                if (tone.alpha < 0.5f) continue;
                colour = {tone.red, tone.green, tone.blue, 1};
                nears_[there] = static_cast<float>(how_.in_order ? near : std::max(near, static_cast<double>(nears_[there])));
                insides_[there] = inside ? 2 : 1;
            } else {
                const float left_over = 1 - tone.alpha;
                colour = {colour.red * left_over + tone.red, colour.green * left_over + tone.green, colour.blue * left_over + tone.blue, 1};
            }
        }
    }
}

void Canvas::cover(const Point& a, const Point& b, const Point& c, bool inside) {
    const double area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::fabs(area) < 1e-9) return;
    const int top = std::max(static_cast<int>(std::ceil(std::min({a.y, b.y, c.y}) - 0.5)), 0), bottom = std::min(static_cast<int>(std::floor(std::max({a.y, b.y, c.y}) - 0.5)), side_ - 1);
    const int left = std::max(static_cast<int>(std::ceil(std::min({a.x, b.x, c.x}) - 0.5)), 0), right = std::min(static_cast<int>(std::floor(std::max({a.x, b.x, c.x}) - 0.5)), side_ - 1);
    for (int y = top; y <= bottom; y++) {
        for (int x = left; x <= right; x++) {
            const double px = x + 0.5 - a.x, py = y + 0.5 - a.y, second = (px * (c.y - a.y) - py * (c.x - a.x)) / area, third = ((b.x - a.x) * py - (b.y - a.y) * px) / area;
            if (second < -1e-6 || third < -1e-6 || second + third > 1 + 1e-6) continue;
            const double near = a.near + (b.near - a.near) * second + (c.near - a.near) * third;
            float& nearest = nears_[at(x, y)];
            if (near < static_cast<double>(nearest) - kNearer) continue;
            nearest = static_cast<float>(std::max(near, static_cast<double>(nearest)));
            insides_[at(x, y)] = inside ? 2 : 1;
        }
    }
}

void Canvas::line(const Point& from, const Point& to, const Tone& tone) {
    const int steps = static_cast<int>(std::max(std::fabs(to.x - from.x), std::fabs(to.y - from.y))) + 1;
    for (int i = 0; i < steps; i++) {
        const int x = static_cast<int>(from.x + (to.x - from.x) * i / steps), y = static_cast<int>(from.y + (to.y - from.y) * i / steps);
        if (x < 0 || y < 0 || x >= side_ || y >= side_) continue;
        Tone& colour = colours_[at(x, y)];
        const auto mixed = [&](float here, float there) { return here + (there - here) * tone.alpha; };
        colour = {mixed(colour.red, tone.red), mixed(colour.green, tone.green), mixed(colour.blue, tone.blue), 1};
    }
}

Vector place_of(const Corner& corner) { return {static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)}; }
Vector facing_of(uint32_t colour) {
    const double across = (static_cast<int>(colour & 255) - 128) / 127.0, down = (static_cast<int>(colour >> 8 & 255) - 128) / 127.0;
    return {across, down, std::sqrt(std::max(1 - across * across - down * down, 0.0))};
}

bool is_card(const Corner& corner) { return corner.colour >> 24 & kIsCard; }
Matter::Kind matter_of(const Corner& corner) { return static_cast<Matter::Kind>(corner.colour >> 24 & 31); }

// Its lines are those of the game's tiles. The shadow that the body throws says how far it is from there, and where it touches it.
void Canvas::lay_ground(const Built& body) {
    const Built::Ground& ground = body.ground;
    const Vector way = unit(cross(ground.across, ground.along)), eye = to_eye(), up = Vector{0, 0, cosine_} - before_ * sine_;
    const double open = dot(eye, way), lit = dot(to_light_, way);
    if (open < 0.03) return;  // It is seen from its edge or from behind.
    std::vector<uint8_t> dark(size_);
    const auto shade = [&](const std::vector<Corner>& corners, bool grows) {
        for (size_t first = 0; first + 4 <= corners.size() && lit > 0.05; first += 4) {
            if (!grows && matter_of(corners[first]) == Matter::kShade) continue;
            Point spots[4];
            for (size_t i = 0; i < 4; i++) {
                const Vector at = spot_of(corners[first + i], grows);
                spots[i] = see(at - to_light_ * (std::max(dot(at - ground.at, way), 0.0) / lit));
            }
            for (const auto& [a, b, c] : {std::array<size_t, 3>{0, 1, 2}, {grows ? 0u : 1u, 3, 2}}) {
                const Point &one = spots[a], &two = spots[b], &three = spots[c];
                const double area = (two.x - one.x) * (three.y - one.y) - (two.y - one.y) * (three.x - one.x);
                if (std::fabs(area) < 1e-9) continue;
                const int top = std::max(static_cast<int>(std::min({one.y, two.y, three.y})), 0), bottom = std::min(static_cast<int>(std::max({one.y, two.y, three.y})) + 1, side_ - 1);
                const int left = std::max(static_cast<int>(std::min({one.x, two.x, three.x})), 0), right = std::min(static_cast<int>(std::max({one.x, two.x, three.x})) + 1, side_ - 1);
                for (int y = top; y <= bottom; y++) {
                    for (int x = left; x <= right; x++) {
                        const double px = x + 0.5, py = y + 0.5;
                        const double across = ((px - one.x) * (three.y - one.y) - (py - one.y) * (three.x - one.x)) / area, along = ((two.x - one.x) * (py - one.y) - (two.y - one.y) * (px - one.x)) / area;
                        if (across >= 0 && along >= 0 && across + along <= 1) dark[at(x, y)] = 1;
                    }
                }
            }
        }
    };
    shade(body.seen, false);
    shade(body.behind, false);
    shade(body.plants, true);
    // Its edge is soft.
    std::vector<int> sums(static_cast<size_t>(side_ + 1) * static_cast<size_t>(side_ + 1));
    const auto sum = [&](int x, int y) -> int& { return sums[static_cast<size_t>(y) * static_cast<size_t>(side_ + 1) + static_cast<size_t>(x)]; };
    for (int y = 0; y < side_; y++) {
        for (int x = 0; x < side_; x++) sum(x + 1, y + 1) = sum(x, y + 1) + sum(x + 1, y) - sum(x, y) + dark[at(x, y)];
    }
    const int soft = std::max(static_cast<int>(scale_ * 0.7), 1);
    for (int y = 0; y < side_; y++) {
        for (int x = 0; x < side_; x++) {
            // The place that this pixel shows, in pixels of the drawing
            const Vector from = right_ * ((x + 0.5 - side_ / 2.0) / scale_) - up * ((y + 0.5 - side_ / 2.0) / scale_);
            const Vector on = how_.middle + from + eye * (dot(ground.at - how_.middle - from, way) / open) - ground.at;
            const double across = dot(on, ground.across) / dot(ground.across, ground.across), along = dot(on, ground.along) / dot(ground.along, ground.along);
            const auto line = [&](double value) { return std::fabs(value - std::round(value / kTile) * kTile); };
            float tone = std::min(line(across), line(along)) < 0.09 ? 0.95f : 1.0f;
            const double beside = std::max(how_.left - across, across - how_.right), beyond = std::max(how_.top - along, along - how_.bottom);
            if (how_.right > how_.left && std::fabs(std::max(beside, beyond)) < 0.14) tone = 1.13f;
            const int left = std::max(x - soft, 0), right = std::min(x + soft + 1, side_), top = std::max(y - soft, 0), bottom = std::min(y + soft + 1, side_);
            const float much = static_cast<float>(sum(right, bottom) - sum(left, bottom) - sum(right, top) + sum(left, top)) / static_cast<float>((right - left) * (bottom - top));
            tone *= 1 - 0.45f * much;
            colours_[at(x, y)] = {kGround.red * tone, kGround.green * tone, kGround.blue * tone, 1};
        }
    }
}

Seen Canvas::seen() const {
    size_t any = 0, inner = 0;
    for (const uint8_t inside : insides_) any += inside > 0, inner += inside == 2;
    return {any ? static_cast<double>(inner) / static_cast<double>(any) : 0, static_cast<double>(any) / static_cast<double>(insides_.size())};
}

double Canvas::differs_from(const Canvas& nearest) const {
    constexpr float kBehindIt = 0.4f, kEyeSees = 0.05f;  // pixels of the game, and a part of the brightest colour
    size_t any = 0, wrong = 0;
    for (size_t i = 0; i < size_; i++) {
        if (!nearest.insides_[i]) continue;
        const Tone &is = colours_[i], &should = nearest.colours_[i];
        any++, wrong += nearest.nears_[i] - nears_[i] > kBehindIt && std::max({std::fabs(is.red - should.red), std::fabs(is.green - should.green), std::fabs(is.blue - should.blue)}) > kEyeSees;
    }
    return any ? static_cast<double>(wrong) * 100 / static_cast<double>(any) : 0;
}

Seen Canvas::put_into(Pixels& to, int left, int top) const {
    for (int y = 0; y < how_.side; y++) {
        for (int x = 0; x < how_.side; x++) {
            Tone all;
            for (int i = 0; i < kFine * kFine; i++) {
                const size_t there = at(x * kFine + i % kFine, y * kFine + i / kFine);
                const Tone& one = colours_[there];
                all.red += one.red, all.green += one.green, all.blue += one.blue, all.alpha += insides_[there] ? 1.0f : 0.0f;
            }
            uint8_t* const pixel = &to.rgba[(static_cast<size_t>(top + y) * static_cast<size_t>(to.width) + static_cast<size_t>(left + x)) * 4];
            const auto byte = [](float value) { return static_cast<uint8_t>(std::lround(std::clamp(value / (kFine * kFine), 0.0f, 1.0f) * 255)); };
            pixel[0] = byte(all.red), pixel[1] = byte(all.green), pixel[2] = byte(all.blue), pixel[3] = byte(all.alpha);
        }
    }
    return seen();
}

// White in full light would have no form any more, so what is bright only comes nearer and nearer to it.
float below_white(float value) {
    constexpr float kFrom = 0.75f, kLeft = 1 - kFrom;
    return value < kFrom ? value : 1 - kLeft * kLeft / (value - kFrom + kLeft);
}

// Light from one side, and the gloss of what it is made of. Something that burns has its own. The page has the same (tools/bodies.html).
Tone lit(const Tone& colour, const Face& face, const Point& here, const Canvas& canvas) {
    const Surface& surface = kSurfaces[face.matter];
    const Vector normal = unit(here.normal);
    const bool burns = face.matter == Matter::kFire || (face.flames && face.matter == Matter::kLamp && colour.red > 0.8f && colour.red - colour.blue > 0.3f);
    if (burns) return {std::min(colour.red * 1.1f, 1.0f), std::min(colour.green * 1.1f, 1.0f), std::min(colour.blue * 1.1f, 1.0f), colour.alpha};
    const double open = 0.40 + 0.60 * here.light;
    const auto much = static_cast<float>((0.44 + 0.68 * std::max(dot(normal, canvas.to_light()), 0.0)) * open);
    const double sharp = 6 + 90 * static_cast<double>(surface.sharp * surface.sharp), glint = std::pow(std::max(dot(normal, unit(canvas.to_light() + canvas.to_eye())), 0.0), sharp);
    const auto shine = static_cast<float>(0.42 * static_cast<double>(surface.gloss) * glint * open);
    const float own = std::max(surface.metal, 0.0f);
    const auto part = [&](float value) { return below_white(value * much + shine * (1 - own + own * std::min(value * 1.8f, 1.0f))); };
    return {part(colour.red), part(colour.green), part(colour.blue), colour.alpha};
}

// The picture of one leaf, one blossom or a piece of bark, as plant_shaders.h cuts it out of its quad
Tone grown(const Face& face, float across, float along, double light) {
    const auto colour = [&](int which) -> const float (&)[3] { return face.shades[which]; };
    const auto mixed = [](const float (&a)[3], const float (&b)[3], float much) { return Tone{a[0] + (b[0] - a[0]) * much, a[1] + (b[1] - a[1]) * much, a[2] + (b[2] - a[2]) * much, 1}; };
    const auto between = [](float low, float high, float value) {
        const float part = std::clamp((value - low) / (high - low), 0.0f, 1.0f);
        return part * part * (3 - 2 * part);
    };
    const auto times = [](Tone tone, float much, float alpha) { return Tone{tone.red * much, tone.green * much, tone.blue * much, alpha}; };
    const float bright = std::clamp(face.own * 0.92f + 0.20f * static_cast<float>(light), 0.0f, 1.0f);
    const float aside = std::fabs(across), down = along * 2 - 1, far = std::hypot(across, down);
    switch (face.shape) {
        case PlantShape::kLeaf: {
            const float x = across * 1.25f, y = along * 1.06f, after = std::clamp((y - 0.40f) / 0.60f, 0.0f, 1.0f);
            const float left = std::min((1 - after) * (1 + 0.8f * after), y * 2.75f) - std::fabs(x);
            Tone tone = mixed(colour(0), colour(1), bright);
            const float tip = along * (0.16f + 0.36f * face.own);
            tone = {tone.red + (colour(2)[0] - tone.red) * tip, tone.green + (colour(2)[1] - tone.green) * tip, tone.blue + (colour(2)[2] - tone.blue) * tip, 1};
            return times(tone, 0.52f + 0.50f * between(0.20f, 0.80f, y), left > 0 ? 1.0f : 0.0f);
        }
        case PlantShape::kBark: {
            const float furrow = std::sin(across * 9 + std::sin(along * 9 + face.own * 30) * 0.9f + face.own * 19);
            return times(mixed(colour(1), colour(2), static_cast<float>(light)), 0.70f + 0.38f * between(-0.8f, 0.5f, furrow), 1);
        }
        case PlantShape::kHollow: return times(mixed(colour(0), colour(0), 0), 0.45f, far < 1 ? 1.0f : 0.0f);
        case PlantShape::kBlossom:
        case PlantShape::kDaisy: {
            const bool five = face.shape == PlantShape::kBlossom;
            const float petal = std::fabs(std::cos(std::atan2(down, across + 0.0001f) * (five ? 2.5f : 4.0f) + face.own * 9)), heart = 1 - between(0.20f, 0.32f, far);
            const float left = (five ? 0.66f : 0.42f) + (five ? 0.34f : 0.58f) * std::sqrt(petal) - far;
            const Tone leaf = bright < 0.5f ? mixed(colour(0), colour(1), bright * 2) : mixed(colour(1), colour(2), bright * 2 - 1);
            const float dark = (0.60f + 0.46f * between(0.20f, 0.85f, far)) * (0.66f + 0.34f * between(0, 0.55f, petal));
            const auto part = [&](float value, float middle) { return value * dark * (1 - heart) + middle * heart; };
            return {part(leaf.red, colour(3)[0]), part(leaf.green, colour(3)[1]), part(leaf.blue, colour(3)[2]), left > 0 ? 1.0f : 0.0f};
        }
        case PlantShape::kRib: {
            const Tone rib = bright < 0.5f ? mixed(colour(0), colour(1), bright * 2) : mixed(colour(1), colour(2), bright * 2 - 1);
            return times(rib, 1 - 0.62f * across * across, 1);
        }
        case PlantShape::kStave: return times(mixed(colour(0), colour(1), face.own), 1.06f - 0.34f * across * across, aside < 1.001f ? 1.0f : 0.0f);
        default: return times(mixed(colour(0), colour(1), 0.6f), 1, far < 0.9f ? 1.0f : 0.0f);  // pictures of plants are painted by the graphics processor
    }
}

void draw_plant(Canvas& canvas, const Corner* corners, const Flora* flora) {
    Point points[4];
    Face face;
    for (int i = 0; i < 4; i++) {
        const Corner& corner = corners[i];
        points[i] = canvas.see(spot_of(corner, true));
        const auto numbers = static_cast<uint32_t>(corner.u);
        points[i].u = static_cast<float>(numbers & 7) / 3 - 1;
        points[i].v = static_cast<float>(numbers >> 3 & 15) / 15;
        points[i].normal = facing_of(corner.colour);
        points[i].light = (corner.colour >> 16 & 255) / 255.0;
        face.own = static_cast<float>(numbers >> 7 & 63) / 64;
    }
    face.matter = Matter::kLeaves;
    face.shape = static_cast<PlantShape>(corners[0].colour >> 24 & 7);
    face.shades = shades_of(static_cast<int>(corners[0].colour >> 27), flora);
    const auto paint = [&](const Point& here) { return lit(grown(face, here.u, here.v, here.light), face, here, canvas); };
    canvas.fill(points[0], points[1], points[2], true, false, paint);
    canvas.fill(points[0], points[2], points[3], true, false, paint);
}

// The way that a face really looks, with the sign of the way that its corners say. Nothing if it has no surface.
Vector way_of(const Vector (&places)[4], const Vector& says) {
    const Vector normal = cross(places[1] - places[0], places[2] - places[0]) + cross(places[3] - places[2], places[1] - places[3]) * -1;
    if (dot(normal, normal) < 1e-12) return {};
    const Vector way = unit(normal);
    const double agrees = way.x * says.x + way.y * says.y;
    return (std::fabs(agrees) > 0.05 ? agrees < 0 : way.z < 0) ? way * -1 : way;
}
bool is_inner(const Vector& way, const Canvas& canvas) { return dot(way, canvas.to_eye()) < -0.05; }

void draw_body(Canvas& canvas, const Corner* corners, const Paints& paints, bool soft) {
    Face face;
    face.matter = matter_of(corners[0]);
    face.flags = static_cast<int>(corners[0].colour >> 24);
    if ((face.matter == Matter::kShade) != soft) return;
    const bool card = is_card(corners[0]);
    face.flames = face.flags & kFlames;
    Point points[4];
    Vector places[4];
    for (int i = 0; i < 4; i++) {
        const Corner& corner = corners[i];
        places[i] = spot_of(corner, false);
        points[i] = canvas.see(places[i]);
        points[i].u = corner.u, points[i].v = corner.v;
        points[i].normal = facing_of(corner.colour);
        points[i].light = card ? 1 : (corner.colour >> 16 & 255) / 255.0;
        if (card) points[i].normal = {points[i].normal.x, points[i].normal.z, points[i].normal.y * -1};
        if (soft) points[i].normal = {(static_cast<int>(corner.colour & 255) - 128) / 127.0, (static_cast<int>(corner.colour >> 8 & 255) - 128) / 127.0, 0};
    }
    if (soft) {
        const bool gleams = face.flags & kGleams;
        const auto paint = [&](const Point& here) -> Tone {
            const double x = here.normal.x, y = here.normal.y;
            if (gleams) {
                const double near = std::max(1 - x * x - y * y, 0.0), much = near * near * here.light;
                const Tone colour = paints.at(here.u, here.v);
                return {static_cast<float>(colour.red * much), static_cast<float>(colour.green * much), static_cast<float>(colour.blue * much), 0};
            }
            const auto fades = [](double value) { return 1 - std::clamp((std::fabs(value) - 0.60) / 0.40, 0.0, 1.0); };
            return {0, 0, 0, static_cast<float>(fades(x) * fades(y) * here.light)};
        };
        canvas.fill(points[0], points[1], points[2], false, false, paint);
        canvas.fill(points[1], points[3], points[2], false, false, paint);
        return;
    }
    const Vector normal = way_of(places, points[0].normal + points[1].normal + points[2].normal + points[3].normal);
    if (dot(normal, normal) < 0.5) return;
    if (normal.z < -0.3) {
        for (Point& point : points) point.normal = normal;  // Its colour cannot say that it looks down.
    }
    face.inside = !card && is_inner(normal, canvas);
    const auto paint = [&](const Point& here) -> Tone {
        const Tone colour = paints.at(here.u, here.v);
        if (colour.alpha < 0.5f) return {};
        if (face.inside) return kInside;
        return lit(colour, face, here, canvas);
    };
    canvas.fill(points[0], points[1], points[2], true, face.inside, paint);
    canvas.fill(points[1], points[3], points[2], true, face.inside, paint);
}

// All of it for a depth buffer, with what is soft last
void draw_all(Canvas& canvas, const Built& body, const Paints& paints) {
    for (const bool soft : {false, true}) {
        for (const std::vector<Corner>* const corners : {&body.behind, &body.seen}) {
            for (size_t first = 0; first + 4 <= corners->size(); first += 4) draw_body(canvas, &(*corners)[first], paints, soft);
        }
        for (size_t first = 0; first + 4 <= body.plants.size() && !soft; first += 4) draw_plant(canvas, &body.plants[first], body.flora);
    }
}
// What the camera of the game sees, one face after the other
void draw_seen(Canvas& canvas, const Built& body, const Paints& paints) {
    for (size_t first = 0; first + 4 <= body.seen.size(); first += 4) {
        for (const bool soft : {false, true}) draw_body(canvas, &body.seen[first], paints, soft);
    }
    for (size_t first = 0; first + 4 <= body.plants.size(); first += 4) draw_plant(canvas, &body.plants[first], body.flora);
}

}  // namespace

Vector spot_of(const Corner& corner, bool grows) {
    constexpr double kUp = 0.9;  // so that a crown stands over its trunk from every side
    Vector at = place_of(corner);
    if (grows) at.z += high_of(corner) * kUp;
    else if (is_card(corner)) at.z += (corner.colour >> 16 & 255) * kSolidRise;
    return at;
}

const float (*shades_of(int colours, const Flora* flora))[3] {
    if (flora) {
        for (const Flora::Tint& tint : flora->tints) {
            if (tint.width > 0 && static_cast<int>(tint.colours) == colours) return tint.shades;
        }
    }
    return &kPlantPalette[colours * kColoursOfPlant];
}

const Pixels& painted_canvas() {
    static const Pixels canvas = [] {
        Pixels all{Atlas::kCanvasWidth, Atlas::kCanvasHeight - Atlas::kRoofsTop, {}};
        all.rgba.resize(static_cast<size_t>(all.width) * static_cast<size_t>(all.height) * 4);
        const auto put = [&](const Pixels& from, int left, int top) {
            for (int row = 0; row < from.height; row++) {
                const auto first = from.rgba.begin() + static_cast<std::ptrdiff_t>(row) * from.width * 4;
                std::copy_n(first, from.width * 4, all.rgba.begin() + (static_cast<std::ptrdiff_t>(top + row) * all.width + left) * 4);
            }
        };
        put(paint_rampart(), Atlas::kRampart, 0);
        put(PaintBox::picture(), 0, Atlas::kPaints - Atlas::kRoofsTop);
        for (int row = Atlas::kScreens - Atlas::kRoofsTop; row < all.height; row++) {
            for (int column = 0; column < all.width; column++) {
                constexpr uint8_t kGlass[] = {34, 40, 54, 255};
                std::copy_n(kGlass, 4, all.rgba.begin() + (static_cast<std::ptrdiff_t>(row) * all.width + column) * 4);
            }
        }
        return all;
    }();
    return canvas;
}

Paints::Paints(Pixels drawing) : drawing_(std::move(drawing)) {}

bool Paints::place(float u, float v, double& column, double& row) {
    constexpr float kHalf = 32768;
    constexpr auto kPlain = static_cast<float>(Modeller::kPlain);
    const bool painted = u >= Props::kOnCanvas - kHalf;
    while (v >= kHalf) v -= kPlain;  // it has the colour of one pixel, and may be a part of what turns
    if (painted) u -= Props::kOnCanvas, v -= static_cast<float>(Atlas::kRoofsTop);
    else if (u >= kHalf) u -= Props::kOverhead;
    column = static_cast<double>(u), row = static_cast<double>(v);
    return painted;
}

Tone Paints::at(float u, float v) const {
    double column = 0, row = 0;
    const Pixels& picture = place(u, v, column, row) ? painted_canvas() : drawing_;
    if (picture.width == 0) return {0.62f, 0.60f, 0.58f, 1};
    const int x = std::clamp(static_cast<int>(std::floor(column)), 0, picture.width - 1), y = std::clamp(static_cast<int>(std::floor(row)), 0, picture.height - 1);
    const uint8_t* const pixel = &picture.rgba[(static_cast<size_t>(y) * static_cast<size_t>(picture.width) + static_cast<size_t>(x)) * 4];
    return {static_cast<float>(pixel[0]) / 255, static_cast<float>(pixel[1]) / 255, static_cast<float>(pixel[2]) / 255, static_cast<float>(pixel[3]) / 255};
}

Seen take_portrait(const Built& body, const Paints& paints, const Portrait& how, const Sight& sight, Pixels& to, int left, int top) {
    Canvas canvas(how, sight);
    canvas.lay_ground(body);
    how.in_order ? draw_seen(canvas, body, paints) : draw_all(canvas, body, paints);
    return canvas.put_into(to, left, top);
}

double disorder(const Built& body, const Paints& paints, Portrait how, const Sight& sight) {
    if (!body.plants.empty()) return 0;
    how.in_order = false;
    Portrait game = how;
    game.in_order = true;
    Canvas nearest(how, sight), drawn(game, sight);
    draw_seen(nearest, body, paints), draw_seen(drawn, body, paints);
    return drawn.differs_from(nearest);
}

void take_draft(const Built& body, const std::vector<uint16_t>& marks, const Portrait& how, const Sight& sight, Pixels& to, int left, int top) {
    constexpr std::pair<int, Tone> kColours[] = {{Mesh::kIsHidden, {0.95f, 0.25f, 0.25f, 1}}, {Mesh::kIsFloating, {0.76f, 0.45f, 0.95f, 1}}, {Mesh::kIsThrough, {0.98f, 0.58f, 0.25f, 1}},
                                                 {Mesh::kIsTwice, {0.42f, 0.62f, 1.00f, 1}}, {Mesh::kHangs, {0.42f, 0.84f, 0.45f, 1}}, {Mesh::kIsSpare, {0.98f, 0.86f, 0.35f, 1}}};
    constexpr Tone kPlain{0.84f, 0.83f, 0.80f, 1}, kThrough{0.95f, 0.20f, 0.20f, 0.45f};
    constexpr int kRing[] = {0, 1, 3, 2};
    Canvas canvas(how, sight);
    std::vector<std::array<Point, 4>> hidden;
    size_t number = 0;
    for (const std::vector<Corner>* const corners : {&body.seen, &body.behind}) {
        for (size_t first = 0; first + 4 <= corners->size(); first += 4, number++) {
            const Corner* const face = &(*corners)[first];
            if (matter_of(face[0]) == Matter::kShade || is_card(face[0])) continue;
            Vector places[4], says;
            std::array<Point, 4> points;
            for (size_t i = 0; i < 4; i++) places[i] = spot_of(face[i], false), points[i] = canvas.see(places[i]), says = says + facing_of(face[i].colour);
            const Vector way = way_of(places, says);
            if (dot(way, way) < 0.5) continue;
            const int wrong = number < marks.size() ? marks[number] : 0;
            const auto* const colour = std::find_if(std::begin(kColours), std::end(kColours), [&](const auto& one) { return wrong & one.first; });
            if (wrong & Mesh::kIsHidden) hidden.push_back(points);
            const bool inside = is_inner(way, canvas);
            const Tone& own = inside ? kInside : colour == std::end(kColours) ? kPlain : colour->second;
            const auto lit = static_cast<float>(0.55 + 0.45 * std::max(dot(way, canvas.to_light()), 0.0));
            // How dark it is there: how near to one of its edges, or to the line between its two triangles
            const auto away = [&](const Point& here, const Point& from, const Point& end) {
                const double x = end.x - from.x, y = end.y - from.y, size = std::hypot(x, y);
                return size < 1e-6 ? 1e9 : std::fabs((here.x - from.x) * y - (here.y - from.y) * x) / size;
            };
            const auto paint = [&](const Point& here) -> Tone {
                double edge = 1e9;
                for (size_t i = 0; i < 4; i++) edge = std::min(edge, away(here, points[static_cast<size_t>(kRing[i])], points[static_cast<size_t>(kRing[(i + 1) % 4])]));
                const float much = lit * (edge < 0.8 ? 0.22f : away(here, points[1], points[2]) < 0.6 ? 0.62f : 1.0f);
                return {own.red * much, own.green * much, own.blue * much, 1};
            };
            canvas.fill(points[0], points[1], points[2], true, inside, paint);
            canvas.fill(points[1], points[3], points[2], true, inside, paint);
        }
    }
    for (const std::array<Point, 4>& points : hidden) {
        for (size_t i = 0; i < 4; i++) canvas.line(points[static_cast<size_t>(kRing[i])], points[static_cast<size_t>(kRing[(i + 1) % 4])], kThrough);
    }
    canvas.put_into(to, left, top);
}

Seen look_at(const Built& body, const Portrait& how, const Sight& sight) {
    Canvas canvas(how, sight);
    const auto look = [&](const std::vector<Corner>& corners, bool grows) {
        for (size_t first = 0; first + 4 <= corners.size(); first += 4) {
            const Corner* const face = &corners[first];
            if (!grows && matter_of(face[0]) == Matter::kShade) continue;
            Vector places[4], says;
            Point points[4];
            for (int i = 0; i < 4; i++) places[i] = spot_of(face[i], grows), points[i] = canvas.see(places[i]), says = says + facing_of(face[i].colour);
            const Vector way = way_of(places, says);
            const bool inside = !grows && !is_card(face[0]) && is_inner(way, canvas);
            canvas.cover(points[0], points[1], points[2], inside);
            canvas.cover(points[grows ? 0 : 1], points[grows ? 2 : 3], points[grows ? 3 : 2], inside);
        }
    };
    look(body.behind, false);
    look(body.seen, false);
    look(body.plants, true);
    return canvas.seen();
}

}  // namespace beyond
