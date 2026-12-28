#include "view/glaze.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/lamp_shade.h"
#include "view/lighting.h"
#include "view/pots.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;

double softly(double part) {
    part = std::clamp(part, 0.0, 1.0);
    return part * part * (3 - 2 * part);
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
    const auto add = [&](const Vector& way, const Colour& colour, float strength, bool is_window) {
        if (strength > kLeast) all.push_back({unit(way), nearly_white(colour), std::min(strength, 1.0f), is_window});
    };
    const Colour& key = room.mood.key;
    add(kAsDrawn, key, 0.9f * std::min((key.red + key.green + key.blue) / 1.5f, 1.0f) * room.open * (1 - kept) * lighting.moonlight(middle.x, middle.y), false);
    for (int i = 0; i < room.sunlight.count; i++) {
        constexpr float kNear = 50, kFar = 150;
        const Sunlight::Pane& pane = room.sunlight.panes[i];
        const Vector way{pane.x - room.sunlight.across * pane.z - x, pane.y - room.sunlight.down * pane.z - y, pane.z - z};
        add(way, room.sun, room.glass * (1 - static_cast<float>(softly((length(way) - kNear) / (kFar - kNear)))), true);
    }
    const ShadeOfLamps shade = frame.fires.at(middle.x, middle.y, low);
    for (int i = 0; i < Lamps::kMost; i++) {
        const Lamp& lamp = lighting.lamps().at(i);
        const Lamp::Arrival arrival = lamp.arrive(x, y, z);
        if (lamp.broad || arrival.part <= 0) continue;
        const float up = lamp.z - z, near = arrival.part * std::min(lamp.sum(), 1.0f) * (1 - shade.kept(i, static_cast<float>(kMiddle.z)));
        add({arrival.across, arrival.down, up}, lamp.colour, 2.2f * near, false);
    }
    return all;
}

Glaze::Spot Glaze::spot_on(const PotForm& form, const Turn& turn, const Vector& to_eye, const Light& light) {
    // On the belt it goes so far up its side, and no further than there is slip.
    constexpr double kLowest = 7.45, kHighest = 8.75, kSteepest = 1.35, kRaised = 0.08;
    const Turn back{-turn.x, -turn.y, -turn.z, turn.w};
    const Vector eye = turned(to_eye, back), half = unit(eye + turned(light.way, back));
    const double flat = std::hypot(half.x, half.y), faces = std::atan2(half.z, flat);
    const double angle = (flat > 1e-6 ? std::atan2(half.x, half.y) : 0) / (2 * kPi) - static_cast<double>(form.turned) / PotForm::kSides;
    const PotForm::Spot on = form.at(angle, kLowest + (kHighest - kLowest) * softly(faces / kSteepest));
    const Vector along = unit(Vector{on.faces.y, -on.faces.x, 0});
    Spot spot;
    spot.at = Vector{kPotX, kPotY, 0} + on.at + on.faces * kRaised;
    spot.along = along * (light.is_window ? 2.3 : 1.9);
    spot.up = cross(on.faces, along) * 1.05;
    double clear = softly((dot(on.faces, eye) - 0.1) / 0.3);
    if (eye.z > 0.05) {
        // Behind its lip nobody sees it.
        constexpr double kLipWide = 4.1, kLipHigh = 10.6;
        const Vector over = on.at + eye * ((kLipHigh - on.at.z) / eye.z);
        clear *= softly((std::hypot(over.x, over.y) - kLipWide) / 0.9);
    }
    // Something right between the light and the eye would run around the whole pot at the least step.
    constexpr double kSteep = 1.25;
    clear *= 1 - softly((std::fabs(faces) - kSteep) / (kPi / 2 - 0.04 - kSteep));
    spot.clear = static_cast<float>(clear);
    return spot;
}

// The game draws one white spot on a pot, and between two lamps one with two of them would have eyes. So there is one white heart: the strongest spot that one sees has nearly
// all of it, and two alike share it. Then nothing jumps from one to the other while he walks.
std::vector<Glaze::Spot> Glaze::spots_on(const PotForm& form, const Turn& turn, const Vector& to_eye, const std::vector<Light>& lights) {
    constexpr float kFirst = 8, kLeast = 0.01f;
    std::vector<Spot> spots;
    float most = kLeast, all = 0;
    for (const Light& light : lights) {
        spots.push_back(spot_on(form, turn, to_eye, light));
        most = std::max(most, light.strength * spots.back().clear);
    }
    for (size_t i = 0; i < lights.size(); i++) {
        spots[i].heart = std::pow(lights[i].strength * spots[i].clear / most, kFirst);
        all += spots[i].heart;
    }
    for (Spot& spot : spots) spot.heart /= std::max(all, 1.0f);
    return spots;
}

void Glaze::draw(const PotForm& form, const Turn& turn, const Vector& corner, const Vector& eye, const std::vector<Light>& lights) const {
    const std::vector<Spot> spots = spots_on(form, turn, unit(eye - corner - turned(kMiddle, turn)), lights);
    for (size_t i = 0; i < lights.size(); i++) lay(spots[i], corner, turn, lights[i]);
    graphics_.set_matrix(Graphics::kWorld, {});
}

// Its heart is as large as the two white pixels of the game's drawing, and around that the light fades without an edge.
void Glaze::lay(const Spot& spot, const Vector& corner, const Turn& turn, const Light& light) const {
    constexpr float kSeen = 0.04f;
    constexpr int kSides = 12;
    struct Ring {
        float far, glow, heart;
    };
    constexpr Ring kRings[] = {{0, 0.34f, 0.62f}, {0.26f, 0.32f, 0.56f}, {0.46f, 0.22f, 0.10f}, {0.72f, 0.08f, 0}, {1, 0, 0}};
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
    float across[kSides + 1], down[kSides + 1];
    for (int i = 0; i <= kSides; i++) {
        const double angle = 2 * kPi * i / kSides;
        across[i] = static_cast<float>(std::cos(angle));
        down[i] = static_cast<float>(std::sin(angle));
    }
    const Graphics::Plain plain = graphics_.plain();
    constexpr int kSteps = static_cast<int>(std::size(kRings)) - 1;
    Vertex* corners = graphics_.quads(kSides / 2 + (kSteps - 1) * kSides, plain.texture);
    const auto put = [&](int side, const Ring& ring) {
        *corners++ = {across[side] * ring.far, down[side] * ring.far, with_strength(light.colour, strength * (ring.glow + spot.heart * ring.heart)), plain.u, plain.v};
    };
    for (int i = 0; i < kSides; i += 2) {
        put(i, kRings[0]);
        for (int side = i; side <= i + 2; side++) put(side, kRings[1]);
    }
    for (int step = 1; step < kSteps; step++) {
        for (int i = 0; i < kSides; i++) {
            put(i, kRings[step]);
            put(i + 1, kRings[step]);
            put(i + 1, kRings[step + 1]);
            put(i, kRings[step + 1]);
        }
    }
}

}  // namespace beyond
