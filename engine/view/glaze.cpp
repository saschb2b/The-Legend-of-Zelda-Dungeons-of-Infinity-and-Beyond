#include "view/glaze.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/lamp_shade.h"
#include "view/lighting.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;

double softly(double part) {
    part = std::clamp(part, 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
double mix(double from, double to, double part) { return from + (to - from) * part; }

// The outside of a pot (thing_shapes.cpp), from below to above: so wide it is so high, and so far up it faces there.
struct Ring {
    double wide, high, faces;
};
constexpr Ring kShoulders[] = {{5.95, 4.8, -0.08}, {6.0, 5.5, 0.05}, {5.6, 7.3, 0.36}, {5.2, 8.0, 0.68}, {4.4, 8.7, 1.0}};
constexpr Ring kRims[] = {{4.1, 10.5, 0.1}, {3.8, 11.3, 0.75}, {3.55, 11.47, 1.2}, {3.3, 11.6, 1.5}, {3.0, 11.5, 1.85}};

Ring ring_at(const Ring* rings, size_t count, double faces) {
    faces = std::clamp(faces, rings[0].faces, rings[count - 1].faces);
    size_t next = 1;
    while (next + 1 < count && rings[next].faces < faces) next++;
    const Ring &a = rings[next - 1], &b = rings[next];
    const double part = (faces - a.faces) / (b.faces - a.faces);
    return {mix(a.wide, b.wide, part), mix(a.high, b.high, part), faces};
}

// A light with much of one colour is still a light in there, and nearly white.
Colour nearly_white(const Colour& colour) {
    const float most = std::max({colour.red, colour.green, colour.blue, 0.01f});
    const auto part = [&](float value) { return 0.62f + 0.38f * value / most; };
    return {part(colour.red), part(colour.green), part(colour.blue)};
}

uint32_t with_strength(const Colour& colour, float strength) {
    const auto part = [&](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value * strength, 0.0f, 1.0f) * 255)); };
    return part(1) << 24 | part(colour.blue) << 16 | part(colour.green) << 8 | part(colour.red);
}

}  // namespace

std::vector<Glaze::Light> Glaze::lights_on(const Frame& frame, const Vector& middle, bool low, float kept) {
    constexpr float kLeast = 0.04f;
    const Lighting& lighting = frame.lighting;
    const Lighting::Room& room = lighting.room_at(middle.x, middle.y);
    const float x = static_cast<float>(middle.x), y = static_cast<float>(middle.y), z = static_cast<float>(middle.z);
    std::vector<Light> all;
    const auto add = [&](const Vector& way, const Colour& colour, float strength, bool is_window, bool is_lamp) {
        if (strength > kLeast) all.push_back({unit(way), nearly_white(colour), std::min(strength, 1.0f), is_window, is_lamp});
    };
    // Whatever stands in its light shows it in the same place, before the room and a little to the left, as the game draws it.
    const float (&shine)[3] = Lighting::kDay.shine;
    const Colour& key = room.mood.key;
    add({shine[0], shine[1], shine[2]}, key, 0.9f * std::min((key.red + key.green + key.blue) / 1.5f, 1.0f) * room.open * (1 - kept) * lighting.moonlight(middle.x, middle.y), false, false);
    for (int i = 0; i < room.sunlight.count; i++) {
        constexpr float kNear = 50, kFar = 150;
        const Sunlight::Pane& pane = room.sunlight.panes[i];
        const Vector way{pane.x - room.sunlight.across * pane.z - x, pane.y - room.sunlight.down * pane.z - y, pane.z - z};
        add(way, room.sun, room.glass * (1 - static_cast<float>(softly((length(way) - kNear) / (kFar - kNear)))), true, false);
    }
    const ShadeOfLamps shade = frame.fires.at(middle.x, middle.y, low);
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lighting.lamps().at(i);
        const Lamp::Arrival arrival = lamp.arrive(x, y, z);
        if (lamp.broad || arrival.part <= 0) continue;
        const float up = lamp.z - z, near = arrival.part * std::min(lamp.sum(), 1.0f) * (1 - shade.kept(i, static_cast<float>(kMiddle.z)));
        add({arrival.across, arrival.down, up}, lamp.colour, 2.2f * near, false, true);
    }
    return all;
}

Glaze::Spot Glaze::spot_on(Part part, const Turn& turn, const Vector& to_eye, const Light& light) {
    const Turn back{-turn.x, -turn.y, -turn.z, turn.w};
    const Vector eye = turned(to_eye, back), half = unit(eye + turned(light.way, back));
    const double flat = std::hypot(half.x, half.y), faces = std::atan2(half.z, flat);
    const Ring ring = part == kShoulder ? ring_at(kShoulders, std::size(kShoulders), faces) : ring_at(kRims, std::size(kRims), faces);
    const Vector out = flat > 1e-6 ? Vector{half.x / flat, half.y / flat, 0} : Vector{0, 1, 0}, top{0, 0, 1};
    const Vector normal = out * std::cos(ring.faces) + top * std::sin(ring.faces);
    constexpr double kRaised = 0.12;
    Spot spot;
    const double wide = part == kMouth ? 0.62 : light.is_window ? 0.85 : light.is_lamp ? 0.95 : 1.05, high = part == kMouth ? 0.30 : light.is_window ? 0.80 : 0.55;
    spot.at = kMiddle + out * ring.wide + top * (ring.high - kMiddle.z) + normal * kRaised;
    spot.along = Vector{-out.y, out.x, 0} * wide;
    spot.up = (top * std::cos(ring.faces) - out * std::sin(ring.faces)) * high;
    double clear = softly((dot(normal, eye) - 0.1) / 0.25);
    if (part == kShoulder && eye.z > 0.05) {
        // Behind its rim nobody sees it.
        constexpr double kRimHigh = 10.5, kRimWide = 3.9;
        const Vector over = out * ring.wide + eye * ((kRimHigh - ring.high) / eye.z);
        clear *= softly((std::hypot(over.x, over.y) - kRimWide) / 0.8);
    }
    // Something right between the light and the eye would run around the whole pot at the least step.
    constexpr double kSteep[] = {1.2, 1.4};
    clear *= 1 - softly((std::fabs(faces) - kSteep[part]) / (kPi / 2 - 0.05 - kSteep[part]));
    spot.clear = static_cast<float>(clear);
    return spot;
}

void Glaze::draw(const Frame& frame, const Stand& stand, const Vector& corner, const std::vector<Light>& lights) const {
    const TiltedCamera::Way eye = frame.camera.eye();
    const Vector to_eye = unit(Vector{static_cast<double>(eye.x), static_cast<double>(eye.y), static_cast<double>(eye.z)} - corner - turned(kMiddle, stand.turn));
    for (const Light& light : lights) {
        lay(spot_on(kShoulder, stand.turn, to_eye, light), corner, stand.turn, light);
        if (light.is_lamp) lay(spot_on(kMouth, stand.turn, to_eye, light), corner, stand.turn, light);
    }
    graphics_.set_matrix(Graphics::kWorld, {});
}

// Its edge is firm, but not jagged.
void Glaze::lay(const Spot& spot, const Vector& corner, const Turn& turn, const Light& light) const {
    constexpr float kSeen = 0.05f, kInner = 0.72f;
    constexpr int kMostSides = 12;
    const float strength = light.strength * spot.clear;
    if (strength < kSeen) return;
    const Vector at = corner + turned(spot.at, turn), along = turned(spot.along, turn), up = turned(spot.up, turn);
    Matrix place;
    const auto row = [&](int number, const Vector& way) {
        place.at[4 * number] = static_cast<float>(way.x);
        place.at[4 * number + 1] = static_cast<float>(way.y);
        place.at[4 * number + 2] = static_cast<float>(way.z);
    };
    row(0, along);
    row(1, up);
    row(3, at);
    graphics_.set_matrix(Graphics::kWorld, place);
    const int sides = light.is_window ? 8 : kMostSides;
    float across[kMostSides + 1], down[kMostSides + 1];
    for (int i = 0; i <= sides; i++) {
        const double angle = 2 * kPi * i / sides, far = light.is_window && i % 2 ? 1.25 : 1;
        across[i] = static_cast<float>(std::cos(angle) * far);
        down[i] = static_cast<float>(std::sin(angle) * far);
    }
    const Graphics::Plain plain = graphics_.plain();
    const uint32_t inside = with_strength(light.colour, strength), outside = 0;
    Vertex* corners = graphics_.quads(sides / 2 + sides, plain.texture);
    const auto put = [&](int side, float far, uint32_t colour) { *corners++ = {across[side] * far, down[side] * far, colour, plain.u, plain.v}; };
    for (int i = 0; i < sides; i += 2) {
        put(i, 0, inside);
        for (int side = i; side <= i + 2; side++) put(side, kInner, inside);
    }
    for (int i = 0; i < sides; i++) {
        put(i, kInner, inside);
        put(i + 1, kInner, inside);
        put(i + 1, 1, outside);
        put(i, 1, outside);
    }
}

}  // namespace beyond
