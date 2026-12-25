#include "view/mood.h"

#include <cstddef>
#include <cstring>

namespace beyond {

namespace {

// In the order of the members of Mood:
//  ambient, key,
//  room, back,
//  haze and its strength, beams and their strength,
//  darker, brighter,
//  exposure, gloss, polish, leaves, clouds, panes, wind, mist, glow, corners, saturation, halo, night,
//  pool, corner, thrown, nets, sun, dusk, walls, ground
constexpr Mood kMoods[] = {
    // 0: the forest by day, sun through the leaves
    {{0.54f, 0.64f, 0.70f}, {1.16f, 1.05f, 0.74f},
     {0.30f, 0.24f, 0.14f}, {0.05f, 0.13f, 0.12f},
     {0.80f, 0.90f, 0.78f}, 0.18f, {1.00f, 0.92f, 0.62f}, 0.18f,
     {0.90f, 0.98f, 1.08f}, {1.06f, 1.02f, 0.92f},
     1, 0.55f, 0, 0.85f, 0, 0, 0.7f, 0.16f, 0.9f, 0.34f, 1.12f, 0.6f},
    // 1: the castle: the same night as before it, storm light through tall windows. Its stone is golden, and only the shade of it is blue
    {{0.37f, 0.355f, 0.36f}, {0.94f, 1.00f, 1.04f},
     {0.37f, 0.345f, 0.29f}, {0.05f, 0.07f, 0.15f},
     {0.22f, 0.25f, 0.32f}, 0.13f, {0.62f, 0.80f, 1.00f}, 0.30f,
     {0.95f, 0.98f, 1.08f}, {1.05f, 1.01f, 0.96f},
     1.18f, 0.45f, 0.17f, 0, 0, 0.95f, 0, 0, 1.0f, 0.40f, 1.05f, 0.8f, 0, 0.16f, 0.42f, 1.2f, 0, {1.00f, 1.01f, 1.13f}, {0.50f, 0.80f, 1.65f}},
    // 2: its basement, damp and without a window
    {{0.44f, 0.46f, 0.45f}, {0.34f, 0.42f, 0.38f},
     {0.14f, 0.15f, 0.14f}, {0.055f, 0.035f, 0.10f},
     {0.18f, 0.15f, 0.31f}, 0.16f, {}, 0,
     {0.96f, 0.97f, 1.05f}, {1.05f, 1.00f, 0.95f},
     1.18f, 0.40f, 0.08f, 0, 0, 0, 0, 0.10f, 1.0f, 0.42f, 1.05f, 0.8f, 0, 0.45f, 0.90f, 0.8f, 0, {1, 1, 1}, {0.97f, 0.95f, 1.10f}, 3.30f},
    // 3: the prison, a first grey light through bars
    {{0.58f, 0.575f, 0.60f}, {0.64f, 0.65f, 0.67f},
     {0.30f, 0.30f, 0.29f}, {0.03f, 0.05f, 0.07f},
     {0.26f, 0.27f, 0.36f}, 0.15f, {0.70f, 0.80f, 0.88f}, 0.26f,
     {0.96f, 0.99f, 1.05f}, {1.04f, 1.00f, 0.95f},
     1.18f, 0.40f, 0.10f, 0, 0, 0.95f, 0, 0.20f, 1.0f, 0.44f, 1.05f, 0.8f, 0, 0.20f, 0.90f, 0.8f, 0, {1.03f, 1.14f, 1.19f}, {1.00f, 1.00f, 1.02f}, 2.20f},
    // 4: the catacombs, nothing but lamps, and dust
    {{0.34f, 0.33f, 0.33f}, {0.52f, 0.49f, 0.46f},
     {0.24f, 0.21f, 0.17f}, {0.04f, 0.03f, 0.05f},
     {0.17f, 0.14f, 0.15f}, 0.18f, {}, 0,
     {0.98f, 0.97f, 1.04f}, {1.05f, 1.00f, 0.94f},
     1.18f, 0.30f, 0.05f, 0, 0, 0, 0, 0.24f, 1.0f, 0.44f, 1.05f, 0.8f, 0, 0.50f, 0.45f, 1.0f, 0, {1, 1, 1}, {1.10f, 0.78f, 1.05f}},
    // 5: the sewers, violet stone and brown earth, and a green glimmer from the water
    {{0.385f, 0.365f, 0.41f}, {0.66f, 0.70f, 0.74f},
     {0.31f, 0.27f, 0.31f}, {0.02f, 0.06f, 0.06f},
     {0.14f, 0.15f, 0.26f}, 0.15f, {0.50f, 0.86f, 0.74f}, 0.20f,
     {0.96f, 0.97f, 1.05f}, {1.05f, 1.01f, 0.93f},
     1.18f, 0.45f, 0.10f, 0, 0, 0.90f, 0, 0.26f, 1.0f, 0.44f, 1.05f, 0.8f, 0, 0.24f, 0.45f, 1.0f, 0.35f, {0.72f, 1.04f, 1.00f}, {0.60f, 0.90f, 1.30f}},
    // 6: the village, late golden sun after the rain. It is on the edges, the shade is blue, and where both meet every stone has its own colour
    {{0.30f, 0.42f, 0.62f}, {1.86f, 1.63f, 1.20f},
     {0.10f, 0.08f, 0.05f}, {0.12f, 0.10f, 0.16f},
     {0.84f, 0.74f, 0.58f}, 0.08f, {1.00f, 0.84f, 0.56f}, 0.12f,
     {0.97f, 0.97f, 1.05f}, {1.06f, 1.00f, 0.93f},
     1.06f, 0.70f, 0, 0, 0.20f, 0, 0, 0, 0.9f, 0.32f, 1.05f, 0.6f, 0, 0.5f, 0.5f, 1, 0, {1, 1, 1}, {1.10f, 0.88f, 1.25f}, 1, {0.42f, 0.45f, 0.42f}},
    // 7: Lanmola's lair, heat under the ground, and low light over the sand
    {{0.56f, 0.54f, 0.53f}, {0.42f, 0.42f, 0.37f},
     {0.13f, 0.12f, 0.10f}, {0.12f, 0.05f, 0.06f},
     {0.40f, 0.28f, 0.24f}, 0.15f, {}, 0,
     {0.98f, 0.96f, 1.03f}, {1.04f, 1.00f, 0.94f},
     1.18f, 0.35f, 0, 0, 0, 0, 0, 0.10f, 1.0f, 0.40f, 1.02f, 0.8f, 0, 0.45f, 0.45f, 1.0f, 0, {1, 1, 1}, {1.08f, 0.94f, 0.88f}, 3.20f},
    // 8: the ancient ruins, sun through a broken roof, and dust in it
    {{0.345f, 0.36f, 0.375f}, {1.10f, 1.12f, 1.26f},
     {0.26f, 0.26f, 0.25f}, {0.04f, 0.06f, 0.045f},
     {0.20f, 0.31f, 0.28f}, 0.15f, {0.96f, 0.94f, 0.54f}, 0.17f,
     {0.95f, 0.99f, 1.03f}, {1.05f, 1.00f, 0.93f},
     1.18f, 0.35f, 0.06f, 0, 0, 0.55f, 0, 0.14f, 1.0f, 0.38f, 1.05f, 0.7f, 0, 0.18f, 0.45f, 1.0f, 0, {1.13f, 1.07f, 0.40f}, {0.50f, 1.02f, 0.95f}},
    // 9: the Water Temple, light that has come through water
    {{0.42f, 0.412f, 0.435f}, {0.77f, 0.82f, 0.855f},
     {0.29f, 0.29f, 0.31f}, {0.02f, 0.08f, 0.11f},
     {0.15f, 0.20f, 0.33f}, 0.16f, {0.46f, 0.88f, 0.94f}, 0.28f,
     {0.96f, 0.97f, 1.07f}, {1.04f, 1.01f, 0.97f},
     1.18f, 0.45f, 0.18f, 0, 0, 0.90f, 0, 0.12f, 1.0f, 0.40f, 1.05f, 0.3f, 0, 0.30f, 0.45f, 1.0f, 0.80f, {0.75f, 1.12f, 1.19f}, {0.50f, 0.95f, 1.40f}},
    // 10: the town of the dwarves, fire in the rock, and soot
    {{0.36f, 0.325f, 0.315f}, {0.84f, 0.74f, 0.64f},
     {0.27f, 0.215f, 0.15f}, {0.08f, 0.03f, 0.02f},
     {0.30f, 0.17f, 0.11f}, 0.18f, {}, 0,
     {1.00f, 0.96f, 1.01f}, {1.05f, 1.00f, 0.92f},
     1.18f, 0.40f, 0.04f, 0, 0, 0, 0, 0.10f, 1.0f, 0.42f, 1.05f, 0.55f, 0, 0.45f, 0.45f, 1.0f, 0, {1, 1, 1}, {1.40f, 0.66f, 0.50f}, 1.40f},
    // 11: Moldorm's tower, high, thin and cold
    {{0.33f, 0.33f, 0.35f}, {0.80f, 0.83f, 0.90f},
     {0.21f, 0.205f, 0.20f}, {0.04f, 0.045f, 0.07f},
     {0.26f, 0.28f, 0.36f}, 0.15f, {0.72f, 0.84f, 1.00f}, 0.24f,
     {0.96f, 0.98f, 1.06f}, {1.04f, 1.01f, 0.95f},
     1.18f, 0.40f, 0.06f, 0, 0, 0.80f, 0, 0.08f, 1.0f, 0.38f, 1.05f, 0.8f, 0, 0.24f, 0.45f, 1.0f, 0, {0.97f, 1.02f, 1.07f}, {0.68f, 0.80f, 1.50f}, 1.40f},
    // 12: Agahnim's fortress, the second night, a hostile one
    {{0.40f, 0.392f, 0.405f}, {0.88f, 0.83f, 0.88f},
     {0.30f, 0.285f, 0.29f}, {0.045f, 0.028f, 0.08f},
     {0.17f, 0.15f, 0.23f}, 0.16f, {0.68f, 0.64f, 1.00f}, 0.30f,
     {0.97f, 0.96f, 1.06f}, {1.05f, 1.00f, 0.96f},
     1.18f, 0.45f, 0.14f, 0, 0, 0.80f, 0, 0.12f, 1.05f, 0.44f, 1.06f, 0.9f, 0, 0.24f, 0.45f, 1.0f, 0, {0.77f, 0.76f, 0.98f}, {0.92f, 0.80f, 1.28f}},
    // 13: the last fight, with nothing around it but stars. Its slate is grey, and white spikes and he himself stand out from that,
    // also in its corners, which no wall shades
    {{0.34f, 0.35f, 0.34f}, {0.74f, 0.79f, 0.77f},
     {0.16f, 0.16f, 0.17f}, {0.045f, 0.025f, 0.07f},
     {0.13f, 0.11f, 0.18f}, 0.18f, {}, 0,
     {0.98f, 1.01f, 1.02f}, {1.02f, 1.01f, 0.98f},
     1.18f, 0.45f, 0.10f, 0, 0, 0, 0, 0.14f, 1.1f, 0.08f, 1.06f, 0.9f, 0, 0.30f, 0.90f, 1.0f},
};
constexpr int kFloors = sizeof kMoods / sizeof *kMoods, kUnknownFloor = 2;

// A small warm light in a large cold night: moonlight on wet ground, and the lamp that the player carries.
constexpr Mood kRain = {{0.27f, 0.45f, 0.61f}, {0.58f, 0.84f, 1.20f},
                        {2.10f, 1.28f, 0.58f}, {0.02f, 0.04f, 0.07f},
                        {0.08f, 0.13f, 0.21f}, 0.24f, {0.50f, 0.70f, 1.00f}, 0,
                        {0.94f, 0.99f, 1.10f}, {1.04f, 1.01f, 0.96f},
                        1, 0.75f, 0, 0, 0, 0, 1.7f, 1, 1.0f, 0.32f, 1.05f, 0.8f, 0.75f};
// For two or three steps everything is hard, white and without colour.
constexpr Mood kStroke = {{0.34f, 0.42f, 0.58f}, {2.10f, 2.35f, 2.80f},
                          {2.10f, 1.28f, 0.58f}, {0.50f, 0.58f, 0.70f},
                          {0.55f, 0.64f, 0.78f}, 0.35f, {0.50f, 0.70f, 1.00f}, 0,
                          {0.92f, 1.00f, 1.14f}, {0.97f, 1.02f, 1.08f},
                          0.92f, 0.75f, 0, 0, 0, 0, 1.7f, 1, 0.8f, 0.20f, 0.36f, 0.4f, 0};
// Seen from afar it makes a shape of every crown and every tower, and all of them keep their colour.
constexpr Mood kFarStroke = {{0.28f, 0.41f, 0.57f}, {1.90f, 2.25f, 2.75f},
                             {2.10f, 1.28f, 0.58f}, {0.50f, 0.58f, 0.70f},
                             {0.55f, 0.64f, 0.78f}, 0.35f, {0.50f, 0.70f, 1.00f}, 0,
                             {0.94f, 1.00f, 1.10f}, {0.99f, 1.02f, 1.04f},
                             0.92f, 0.20f, 0, 0, 0, 0, 1.7f, 1, 0.8f, 0.24f, 0.92f, 0.4f, 0};

// People live there: cream, wood and lacquer in a clear light, the late sun through the window, and cool corners.
constexpr Mood kHouse = {{0.58f, 0.59f, 0.60f}, {0.68f, 0.67f, 0.62f},
                         {0.15f, 0.145f, 0.12f}, {0.09f, 0.07f, 0.11f},
                         {0.28f, 0.25f, 0.26f}, 0.10f, {1.00f, 0.66f, 0.32f}, 0.22f,
                         {0.97f, 0.97f, 1.04f}, {1.04f, 1.00f, 0.95f},
                         1.14f, 0.60f, 0.12f, 0, 0, 1.90f, 0, 0, 1.0f, 0.32f, 1.05f, 0.5f, 0, 0.56f, 0.62f, 2.0f, 0, {1.73f, 1.31f, 0.83f}, {0.78f, 0.82f, 1.30f}, 1.50f};
// The village under snow: a low pale sun, and the shade as blue as the sky. All light together is a little less than what makes something white, or
// snow would have no form.
constexpr Mood kWinter = {{0.28f, 0.41f, 0.62f}, {1.12f, 0.84f, 0.48f},
                          {0.10f, 0.08f, 0.05f}, {0.13f, 0.14f, 0.20f},
                          {0.80f, 0.82f, 0.88f}, 0.07f, {1.00f, 0.86f, 0.62f}, 0.09f,
                          {0.96f, 0.98f, 1.05f}, {1.11f, 1.10f, 1.055f},
                          1.24f, 0.70f, 0, 0, 0.12f, 0, 0, 0, 0.9f, 0.20f, 1.05f, 0.6f, 0, 0.5f, 0.5f, 1, 0, {1, 1, 1}, {1.02f, 0.96f, 1.20f}, 1, {0.55f, 0.58f, 0.62f}, {0.86f, 1.00f, 1.24f}};
// The blue hour over the same snow: the last light of the sky, which comes from everywhere, and a little of it from where the sun has gone. It is as dark as
// lamps need to be warm islands in it, and bright enough to read everything beside them.
constexpr Mood kLastEvening = {{0.180f, 0.235f, 0.365f}, {0.25f, 0.31f, 0.46f},
                               {0.10f, 0.08f, 0.05f}, {0.07f, 0.09f, 0.17f},
                               {0.30f, 0.38f, 0.60f}, 0.10f, {0.50f, 0.60f, 0.90f}, 0,
                               {0.95f, 0.98f, 1.08f}, {1.06f, 1.03f, 1.02f},
                               1.36f, 0.70f, 0, 0, 0, 0, 0, 0, 1.15f, 0.30f, 1.05f, 0.9f, 0, 0.5f, 0.5f, 1, 0, {1, 1, 1}, {1.00f, 0.98f, 1.10f}, 1, {0.40f, 0.46f, 0.60f}, {0.92f, 1.00f, 1.12f}};
// The game keeps its arcade dark, so most of this is muted before it counts (Lighting::update_room).
constexpr Mood kArcade = {{0.33f, 0.28f, 0.46f}, {0, 0, 0},
                          {0, 0, 0}, {0, 0, 0},
                          {0.30f, 0.12f, 0.55f}, 1.00f, {0, 0, 0}, 0,
                          {0.98f, 0.93f, 1.08f}, {1.04f, 1.00f, 1.02f},
                          1.12f, 0.80f, 1.40f, 0, 0, 0, 0, 0.60f, 1.30f, 0.30f, 1.04f, 1.2f, 0, 0.50f, 0.60f, 1.0f};

}  // namespace

const Mood& mood_of(int floor) { return kMoods[floor >= 0 && floor < kFloors ? floor : kUnknownFloor]; }

// Harder light, deeper corners and something red in the dark. Who fights there is lit as well as elsewhere.
Mood mood_of_a_boss(int floor) {
    Mood mood = mood_of(floor);
    mood.ambient = mood.ambient * 0.86f;
    mood.key = mood.key * 1.30f;
    mood.back = mood.back * 0.4f + Colour{0.17f, 0.03f, 0.05f};
    mood.haze = mood.haze * 0.5f + Colour{0.13f, 0.03f, 0.04f};
    mood.darker = {mood.darker.red * 1.05f, mood.darker.green * 0.95f, mood.darker.blue};
    mood.corners += 0.06f;
    mood.saturation += 0.04f;
    return mood;
}

// A place to rest: warm, calm and without anything in the air.
Mood mood_of_a_camp(int floor) {
    Mood mood = mood_of(floor);
    mood.brighter = {1.10f, 1.02f, 0.87f};
    mood.haze_strength = mood.beam_strength = mood.panes = mood.mist = 0;
    mood.corners *= 0.8f;
    mood.halo = 1;
    return mood;
}

const Mood& mood_of_the_rain() { return kRain; }
const Mood& mood_of_a_stroke() { return kStroke; }
const Mood& mood_of_a_far_stroke() { return kFarStroke; }
const Mood& mood_of_a_house() { return kHouse; }
// It is dark behind the windows, and blue. Inside there are lamps, so it is a little warmer there and as bright as before.
Mood mood_of_a_house_in_the_evening() {
    Mood mood = kHouse;
    mood.ambient = {0.57f, 0.55f, 0.54f};
    mood.key = {0.66f, 0.62f, 0.54f};
    mood.beam_strength = 0;
    mood.panes = 0.25f;
    mood.sun = {0.50f, 0.72f, 1.40f};
    return mood;
}
const Mood& mood_of_the_winter() { return kWinter; }
const Mood& mood_of_the_last_evening() { return kLastEvening; }
const Mood& mood_of_the_arcade() { return kArcade; }

Mood mix(const Mood& a, const Mood& b, float part) {
    constexpr size_t kNumbers = sizeof(Mood) / sizeof(float);
    float from[kNumbers], to[kNumbers];
    std::memcpy(from, &a, sizeof a);
    std::memcpy(to, &b, sizeof b);
    for (size_t i = 0; i < kNumbers; i++) from[i] += (to[i] - from[i]) * part;
    Mood mixed;
    std::memcpy(&mixed, from, sizeof mixed);
    return mixed;
}

}  // namespace beyond
