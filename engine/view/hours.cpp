#include "view/hours.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "view/stage.h"

namespace beyond {

namespace {

constexpr float kDay = 24, kNoon = 12;

// The light of the village in summer, around the clock. A mood of noon is as much brighter, darker and more colourful at every other time as this is there
struct Light {
    float clock;
    Colour ambient, key, back, haze;
    float haze_strength, beam_strength;
    Colour darker, brighter;
    float exposure, glow, corners, saturation, halo, night;
    Colour ground;
};
constexpr Light kLight[] = {
    // Night: the moon, and dark blue all around
    {0, {0.128f, 0.180f, 0.312f}, {0.225f, 0.320f, 0.525f}, {0.032f, 0.048f, 0.105f}, {0.105f, 0.150f, 0.290f}, 0.12f, 0,
     {0.94f, 0.98f, 1.11f}, {1.05f, 1.01f, 0.98f}, 1.32f, 1.20f, 0.36f, 1.02f, 0.95f, 0.30f, {0.14f, 0.19f, 0.30f}},
    {3.75f, {0.128f, 0.180f, 0.312f}, {0.205f, 0.292f, 0.485f}, {0.032f, 0.048f, 0.105f}, {0.115f, 0.160f, 0.300f}, 0.13f, 0,
     {0.94f, 0.98f, 1.11f}, {1.05f, 1.01f, 0.98f}, 1.32f, 1.20f, 0.36f, 1.02f, 0.95f, 0.30f, {0.14f, 0.19f, 0.30f}},
    // First light: it comes from everywhere, and first of all from the right
    {4.75f, {0.185f, 0.250f, 0.400f}, {0.140f, 0.190f, 0.310f}, {0.055f, 0.075f, 0.145f}, {0.270f, 0.340f, 0.510f}, 0.16f, 0,
     {0.95f, 0.98f, 1.10f}, {1.04f, 1.01f, 0.99f}, 1.32f, 1.08f, 0.34f, 1.02f, 0.90f, 0.15f, {0.21f, 0.27f, 0.39f}},
    {5.40f, {0.275f, 0.340f, 0.505f}, {0.360f, 0.300f, 0.345f}, {0.095f, 0.098f, 0.162f}, {0.560f, 0.540f, 0.660f}, 0.17f, 0.02f,
     {0.96f, 0.97f, 1.09f}, {1.06f, 1.00f, 0.96f}, 1.27f, 0.97f, 0.32f, 1.04f, 0.80f, 0, {0.33f, 0.36f, 0.45f}},
    // Morning: the sun has come over the hills
    {6.15f, {0.280f, 0.366f, 0.556f}, {2.450f, 1.180f, 0.760f}, {0.140f, 0.100f, 0.155f}, {1.000f, 0.680f, 0.480f}, 0.15f, 0.22f,
     {0.96f, 0.96f, 1.09f}, {1.10f, 0.99f, 0.88f}, 1.15f, 0.90f, 0.32f, 1.08f, 0.70f, 0, {0.45f, 0.40f, 0.42f}},
    {7.25f, {0.282f, 0.382f, 0.594f}, {3.350f, 1.880f, 1.180f}, {0.138f, 0.098f, 0.150f}, {1.040f, 0.770f, 0.480f}, 0.12f, 0.24f,
     {0.96f, 0.96f, 1.08f}, {1.10f, 1.00f, 0.87f}, 1.08f, 0.90f, 0.32f, 1.08f, 0.65f, 0, {0.47f, 0.44f, 0.38f}},
    {9.00f, {0.296f, 0.410f, 0.612f}, {2.200f, 1.690f, 1.130f}, {0.124f, 0.100f, 0.155f}, {0.920f, 0.780f, 0.560f}, 0.09f, 0.16f,
     {0.97f, 0.97f, 1.06f}, {1.07f, 1.00f, 0.92f}, 1.07f, 0.90f, 0.32f, 1.06f, 0.60f, 0, {0.43f, 0.45f, 0.41f}},
    // The village as its mood has it (mood.cpp)
    {kNoon, {0.300f, 0.420f, 0.620f}, {1.860f, 1.630f, 1.200f}, {0.120f, 0.100f, 0.160f}, {0.840f, 0.740f, 0.580f}, 0.08f, 0.12f,
     {0.97f, 0.97f, 1.05f}, {1.06f, 1.00f, 0.93f}, 1.06f, 0.90f, 0.32f, 1.05f, 0.60f, 0, {0.42f, 0.45f, 0.42f}},
    {15.5f, {0.297f, 0.412f, 0.610f}, {1.980f, 1.540f, 0.980f}, {0.122f, 0.098f, 0.155f}, {0.900f, 0.750f, 0.540f}, 0.085f, 0.13f,
     {0.97f, 0.97f, 1.05f}, {1.07f, 1.00f, 0.92f}, 1.06f, 0.90f, 0.32f, 1.05f, 0.60f, 0, {0.44f, 0.45f, 0.40f}},
    // Evening. The shade stays as cool as it is by day, so one sees how warm the sun is
    {17.5f, {0.276f, 0.385f, 0.580f}, {3.280f, 1.900f, 1.000f}, {0.140f, 0.094f, 0.148f}, {1.030f, 0.760f, 0.460f}, 0.10f, 0.20f,
     {0.965f, 0.965f, 1.07f}, {1.11f, 1.00f, 0.86f}, 1.07f, 0.90f, 0.32f, 1.08f, 0.65f, 0, {0.49f, 0.43f, 0.35f}},
    {18.9f, {0.250f, 0.345f, 0.530f}, {3.150f, 1.460f, 0.700f}, {0.150f, 0.082f, 0.142f}, {1.050f, 0.640f, 0.400f}, 0.12f, 0.18f,
     {0.96f, 0.96f, 1.08f}, {1.12f, 0.98f, 0.85f}, 1.10f, 0.95f, 0.33f, 1.09f, 0.75f, 0, {0.48f, 0.38f, 0.34f}},
    {19.6f, {0.226f, 0.292f, 0.478f}, {0.840f, 0.470f, 0.390f}, {0.115f, 0.082f, 0.155f}, {0.660f, 0.460f, 0.470f}, 0.12f, 0.02f,
     {0.96f, 0.97f, 1.08f}, {1.08f, 1.00f, 0.94f}, 1.22f, 1.05f, 0.34f, 1.06f, 0.85f, 0, {0.38f, 0.35f, 0.42f}},
    // The blue hour, as on the last evening of the year
    {20.25f, {0.200f, 0.260f, 0.405f}, {0.240f, 0.300f, 0.450f}, {0.068f, 0.083f, 0.168f}, {0.295f, 0.360f, 0.580f}, 0.11f, 0,
     {0.95f, 0.98f, 1.08f}, {1.05f, 1.02f, 1.00f}, 1.32f, 1.15f, 0.34f, 1.05f, 0.95f, 0.10f, {0.26f, 0.32f, 0.45f}},
    {21.25f, {0.138f, 0.194f, 0.332f}, {0.190f, 0.272f, 0.450f}, {0.034f, 0.050f, 0.110f}, {0.125f, 0.175f, 0.330f}, 0.12f, 0,
     {0.94f, 0.98f, 1.11f}, {1.05f, 1.01f, 0.98f}, 1.32f, 1.20f, 0.36f, 1.02f, 0.95f, 0.30f, {0.15f, 0.20f, 0.32f}},
};

// The way of the light and the sky above it. A shadow lies so far to the right and down for every pixel of height, and is so soft. The sun and the moon stand so
// many degrees over the hills, which has nothing to do with that: long before the evening every shadow would reach through the whole village.
struct Sky {
    float clock, across, down, soft, sun, moon;
    Colour zenith, horizon, glow;
    float stars, mist, dark;
};
constexpr Sky kSky[] = {
    {0, -0.10f, 0.42f, 0.05f, -50, 47, {0.045f, 0.075f, 0.180f}, {0.100f, 0.150f, 0.300f}, {}, 1, 0.28f, 1},
    {2, 0.55f, 0.34f, 0.05f, -40, 40, {0.045f, 0.075f, 0.180f}, {0.100f, 0.150f, 0.300f}, {}, 1, 0.36f, 1},
    {3.75f, 1.05f, 0.28f, 0.07f, -22, 19, {0.050f, 0.085f, 0.200f}, {0.120f, 0.175f, 0.330f}, {}, 0.9f, 0.56f, 1},
    {4.50f, 0.55f, 0.24f, 0.18f, -13, 6, {0.075f, 0.125f, 0.270f}, {0.220f, 0.290f, 0.460f}, {0.12f, 0.10f, 0.14f}, 0.45f, 0.76f, 0.85f},
    {5.10f, -0.30f, 0.22f, 0.26f, -6, -3, {0.120f, 0.190f, 0.380f}, {0.420f, 0.440f, 0.560f}, {0.45f, 0.28f, 0.24f}, 0.10f, 0.80f, 0.55f},
    {5.75f, -0.95f, 0.25f, 0.18f, 0, -10, {0.180f, 0.280f, 0.500f}, {0.730f, 0.580f, 0.540f}, {0.95f, 0.54f, 0.30f}, 0, 0.78f, 0.20f},
    {6.50f, -1.25f, 0.29f, 0.10f, 8, -18, {0.250f, 0.380f, 0.640f}, {0.920f, 0.740f, 0.580f}, {1.00f, 0.62f, 0.30f}, 0, 0.42f, 0},
    {8, -0.90f, 0.36f, 0.07f, 24, -30, {0.310f, 0.480f, 0.770f}, {0.880f, 0.820f, 0.720f}, {0.95f, 0.76f, 0.46f}, 0, 0.12f, 0},
    {10, -0.15f, 0.42f, 0.06f, 45, -45, {0.330f, 0.520f, 0.810f}, {0.820f, 0.830f, 0.800f}, {0.80f, 0.70f, 0.50f}, 0, 0, 0},
    {kNoon, 0.52f, 0.30f, 0.06f, 59, -55, {0.340f, 0.530f, 0.820f}, {0.800f, 0.830f, 0.820f}, {0.70f, 0.62f, 0.45f}, 0, 0, 0},
    {14, 0.82f, 0.30f, 0.06f, 52, -50, {0.340f, 0.525f, 0.810f}, {0.830f, 0.830f, 0.780f}, {0.78f, 0.67f, 0.45f}, 0, 0, 0},
    {16, 1.05f, 0.30f, 0.07f, 36, -40, {0.330f, 0.500f, 0.780f}, {0.880f, 0.820f, 0.700f}, {0.90f, 0.74f, 0.45f}, 0, 0, 0},
    {18, 1.30f, 0.28f, 0.08f, 14, -22, {0.290f, 0.430f, 0.700f}, {0.970f, 0.740f, 0.500f}, {1.00f, 0.62f, 0.28f}, 0, 0, 0},
    {19.25f, 1.40f, 0.26f, 0.13f, 2, -9, {0.200f, 0.300f, 0.560f}, {0.980f, 0.560f, 0.380f}, {1.00f, 0.44f, 0.18f}, 0, 0.05f, 0.25f},
    {19.90f, 0.95f, 0.24f, 0.21f, -6, -3, {0.130f, 0.200f, 0.430f}, {0.620f, 0.410f, 0.430f}, {0.70f, 0.29f, 0.18f}, 0.10f, 0.15f, 0.65f},
    {20.50f, 0.10f, 0.22f, 0.27f, -13, 4, {0.080f, 0.130f, 0.310f}, {0.270f, 0.290f, 0.450f}, {0.20f, 0.13f, 0.15f}, 0.55f, 0.20f, 0.90f},
    {21.10f, -0.75f, 0.27f, 0.14f, -22, 12, {0.050f, 0.085f, 0.210f}, {0.130f, 0.180f, 0.350f}, {}, 0.95f, 0.24f, 1},
    {22, -0.95f, 0.32f, 0.06f, -33, 26, {0.045f, 0.075f, 0.180f}, {0.100f, 0.150f, 0.300f}, {}, 1, 0.25f, 1},
};
constexpr float kMostSlanted = 1.60f;  // for every pixel of height, however low the sun of winter stands

// The rows before and after a time, and how far it is from one to the other. A table begins at midnight and goes once around the clock.
template <typename Row>
struct Between {
    const Row &from, &to;
    float part;
    Colour operator()(Colour Row::*member) const { return mix(from.*member, to.*member, part); }
    float operator()(float Row::*member) const { return mix(from.*member, to.*member, part); }
};
template <typename Row, size_t kRows>
Between<Row> find(const Row (&table)[kRows], float clock) {
    size_t next = 1;
    while (next < kRows && table[next].clock <= clock) next++;
    const Row &from = table[next - 1], &to = table[next % kRows];
    const float end = next < kRows ? to.clock : kDay;
    return {from, to, (clock - from.clock) / (end - from.clock)};
}
template <typename Row, size_t kRows>
const Row& noon_of(const Row (&table)[kRows]) {
    return find(table, kNoon).from;
}

Colour over(const Colour& a, const Colour& b) { return {a.red / b.red, a.green / b.green, a.blue / b.blue}; }
float brightness(const Colour& colour) { return 0.30f * colour.red + 0.59f * colour.green + 0.11f * colour.blue; }

// --- The weather -----------------------------------------------------------------------------------------------------

// The night in which it all begins has a storm, and everything is wet from it until the sun has been on it for a while. Later nights are dry.
float left_from_the_storm(double hours) { return softly(1 - part_of(static_cast<float>(std::min(hours, static_cast<double>(kDay))), 5.8f, 9.6f)); }

struct Weather {
    float clouds = 0.30f, rain = 0, wet = 0;
};

// One shower `since` it began. The clouds come before it, and what is wet dries in about an hour, which is six minutes.
void add_shower(Weather& weather, double since, double lasts) {
    constexpr double kBefore = 0.35, kAfter = 0.45, kDries = 1.3;
    if (since < -kBefore || since > lasts + kDries) return;
    const auto part = [](double value, double from, double to) { return softly(part_of(static_cast<float>(value), static_cast<float>(from), static_cast<float>(to))); };
    const float comes = part(since, 0, 0.10), goes = 1 - part(since, lasts - 0.12, lasts);
    weather.rain = std::max(weather.rain, std::min(comes, goes));
    weather.clouds = std::max(weather.clouds, mix(0.30f, 1, part(since, -kBefore, 0.05) * (1 - part(since, lasts - 0.05, lasts + kAfter))));
    weather.wet = std::max(weather.wet, part(since, 0.02, 0.16) * (1 - part(since, lasts + 0.05, lasts + kDries)));
}

// A number of its own between 0 and 1 for everything that an adventure has to decide. The parts of its number times a golden ratio are spread evenly, and those
// of numbers beside each other are far from each other.
double share(double number, int what) {
    const double all = std::fmod(number, 1e9) * 0.6180339887498949 + what * 0.7548776662466927;
    return all - std::floor(all);
}

// About every third adventure has showers, from the first morning on: three minutes of rain, and a quarter of an hour until the next one.
Weather weather_at(double hours, double number) {
    constexpr double kShare = 0.35, kFirst = 6.4, kLatest = 1.4, kApart = 2.0, kFurther = 1.2, kLeast = 0.42, kLonger = 0.16;
    Weather weather;
    weather.wet = left_from_the_storm(hours);
    if (number < 0) {
        add_shower(weather, std::fmod(hours, kDay) + number, 0.5);
        return weather;
    }
    if (number < 1 || share(number, 0) >= kShare) return weather;
    double begins = kFirst + kLatest * share(number, 1);
    for (int i = 2; begins < hours + 1; i += 2) {
        const double lasts = kLeast + kLonger * share(number, i);
        if (hours < begins + 3) add_shower(weather, hours - begins, lasts);
        begins += kApart + kFurther * share(number, i + 1);
    }
    return weather;
}

// Lamps are lit in the evening, about every second one goes out before midnight, and people get up before the sun.
float awake_at(float clock, float grey) {
    constexpr float kAtNight = 0.42f, kBeforeSunrise = 0.82f, kInClouds = 0.5f;
    const float since_noon = std::fmod(clock + kNoon, kDay);
    const auto over = [&](float from, float to) { return part_of(since_noon, from - kNoon, to - kNoon); };
    const float all = over(19.0f, 20.3f) - (1 - kAtNight) * over(22.6f, 24.8f) + (kBeforeSunrise - kAtNight) * over(28.2f, 29.6f) - kBeforeSunrise * over(29.8f, 31.0f);
    return std::max(all, kInClouds * softly(part_of(grey, 0.3f, 0.9f)));
}

}  // namespace

Hour hour_at(double hours, double number, bool winter) {
    Hour hour;
    hours = std::max(hours, 0.0);
    hour.adventure = number;
    hour.date = std::floor(hours / kDay);
    hour.clock = static_cast<float>(std::fmod(hours, kDay));
    hour.winter = winter;
    const auto sky = find(kSky, hour.clock);
    const auto light = find(kLight, hour.clock);
    const Weather weather = weather_at(hours, number);
    hour.clouds = weather.clouds;
    hour.rain = weather.rain;
    hour.wet = winter ? 0 : weather.wet;
    const float grey = grey_of(hour);

    // Where shadows come from there it stands, as long as it throws them. Before and after that it is below the hills, or nobody sees any.
    const auto stand = [](float clock, float height) {
        constexpr float kDegree = 0.017453293f;
        const auto there = find(kSky, clock);
        const float across = -there(&Sky::across), down = -there(&Sky::down), far = std::sqrt(across * across + down * down), flat = std::cos(height * kDegree) / far;
        return Hour::Orb{{across * flat, down * flat, std::sin(height * kDegree)}, {}, 0};
    };
    const auto turned = [](float clock) { return std::fmod(clock + kNoon, kDay); };  // counts from noon, so that a night is in one piece
    constexpr float kLower = 0.81f;  // so much lower it stands in winter
    const float height = sky(&Sky::sun), moon = sky(&Sky::moon);
    hour.sun = stand(std::clamp(hour.clock, 5.75f, 19.25f), height > 0 && winter ? height * kLower : height);
    hour.moon = stand(turned(std::clamp(turned(hour.clock), turned(21.5f), turned(3.75f))), moon);
    const Colour key = light(&Light::key);
    hour.sun.colour = height > 0 ? key * (1 / std::max({key.red, key.green, key.blue})) : Colour{1, 0.5f, 0.24f};
    hour.moon.colour = {0.45f, 0.64f, 1};
    hour.sun.much = part_of(height, -1, 11) * (1 - 0.85f * grey);
    hour.moon.much = part_of(moon, 1, 15) * (1 - 0.85f * grey);

    // Clouds have the colour of all the light above them.
    const auto clouded = [&](const Colour& colour, float bright) { return mix(colour, Colour{0.94f, 1.00f, 1.08f} * (brightness(colour) * bright), 0.85f * grey); };
    hour.zenith = clouded(sky(&Sky::zenith), 1.15f);
    hour.horizon = clouded(sky(&Sky::horizon), 0.82f);
    hour.glow = sky(&Sky::glow) * (1 - grey);
    hour.air = clouded(light(&Light::haze), 0.85f);
    hour.stars = sky(&Sky::stars) * (1 - grey);
    hour.mist = std::max(sky(&Sky::mist), 0.45f * hour.wet * (1 - weather.rain) * part_of(hour.clock, 5, 8) * (1 - part_of(hour.clock, 18, 20)));
    hour.dark = std::max(sky(&Sky::dark), 0.25f * grey);
    hour.awake = awake_at(hour.clock, grey);
    return hour;
}

// hour_shaders.h works out the same.
float light_behind_window(const Hour& hour, float sleeps) { return std::clamp((hour.awake * 1.01f - sleeps) * 100, 0.0f, 1.0f); }

float low_sun(const Hour& hour) {
    constexpr float kLow = 0.14f, kHigh = 0.64f;
    return 1 - part_of(hour.sun.way[2], kLow, kHigh);
}

float grey_of(const Hour& hour) { return part_of(hour.clouds, 0.40f, 1); }

OnThings light_on_things(const Hour& hour, bool in_house, bool grown) {
    // That of the moon. That of the blue sky, which reaches into the shadows of a red sun: there a thing is not as golden as the ground it stands on, and has
    // to keep its own colour. And that of clouds
    struct Given {
        OnThings moon, sky, clouds;
    };
    constexpr Given kThings{{{0.55f, 0.58f, 0.61f}, 0.19f, 0.25f}, {{1.05f, 1.05f, 1.40f}, 0.19f, 0.30f, 0.70f}, {{2.02f, 1.86f, 1.74f}, 0.31f, 0.25f}};
    constexpr Given kLeaves{{{0.28f, 0.29f, 0.31f}, 0.19f}, {{0.34f, 0.40f, 0.56f}, 0.12f}, {{0.43f, 0.43f, 0.40f}, 0.16f}};  // light already, and all of them look up
    constexpr Colour kOfLamps{0.33f, 0.27f, 0.20f};
    const float day = 1 - hour.dark, low = low_sun(hour), grey = grey_of(hour) * day;
    if (in_house) return {kOfLamps * (std::max({hour.dark, low * day, grey}) * (grown ? 0.5f : 1))};
    const Given& given = grown ? kLeaves : kThings;
    return {given.moon.above * hour.dark + mix(given.sky.above * (low * day), given.clouds.above, grey),
            std::max({given.moon.everywhere * hour.dark, given.sky.everywhere * low, given.clouds.everywhere * grey}),
            given.moon.lighter * hour.dark + mix(given.sky.lighter * (low * day), given.clouds.lighter, grey),
            given.moon.more * hour.dark + mix(given.sky.more * (low * day), given.clouds.more, grey)};
}

// hour_shaders.h works out the same.
float puddles_from(const Hour& hour) { return hour.wet > 0 ? mix(0.77f, 0.595f, hour.wet) + 0.30f * std::max(1 - 8 * hour.wet, 0.0f) : 2; }

Mood at_hour(const Mood& noon, const Hour& hour) {
    const auto now = find(kLight, hour.clock);
    const Light& day = noon_of(kLight);
    Mood mood = noon;
    const auto by = [&](Colour Mood::*mine, Colour Light::*its) { mood.*mine = both(noon.*mine, over(now(its), day.*its)); };
    by(&Mood::ambient, &Light::ambient);
    by(&Mood::key, &Light::key);
    by(&Mood::back, &Light::back);
    by(&Mood::haze, &Light::haze);
    by(&Mood::darker, &Light::darker);
    by(&Mood::brighter, &Light::brighter);
    by(&Mood::ground, &Light::ground);
    mood.haze_strength *= now(&Light::haze_strength) / day.haze_strength;
    mood.beam_strength *= now(&Light::beam_strength) / day.beam_strength;
    mood.exposure *= now(&Light::exposure) / day.exposure;
    mood.glow += now(&Light::glow) - day.glow;
    mood.corners += now(&Light::corners) - day.corners;
    mood.saturation += now(&Light::saturation) - day.saturation;
    mood.halo += now(&Light::halo) - day.halo;
    mood.night += now(&Light::night) - day.night;

    // Before a shower clouds take the main light away, and all that is left comes from everywhere.
    const float grey = grey_of(hour);
    if (grey <= 0) return mood;
    const auto pale = [&](const Colour& colour, const Colour& hue, float part) { return mix(colour, hue * brightness(colour), part * grey); };
    const Colour lost = mood.key * (0.70f * grey);
    mood.key = pale(mood.key - lost, {0.94f, 1.00f, 1.10f}, 0.6f);
    mood.ambient = pale(mood.ambient + lost * 0.17f, {0.90f, 1.00f, 1.14f}, 0.45f);
    mood.haze = pale(mood.haze, {0.92f, 1.00f, 1.10f}, 0.8f);
    mood.haze_strength += 0.01f * hour.rain;
    mood.beam_strength *= 1 - grey;
    mood.clouds *= 1 + 1.2f * grey * (1 - grey) * 4;
    mood.saturation -= 0.02f * grey;
    mood.exposure *= 1 + 0.16f * grey;
    return mood;
}

LightThere light_beside_noon(const Hour& hour) {
    const auto now = find(kLight, hour.clock);
    const Light& day = noon_of(kLight);
    return {over(now(&Light::key), day.key), over(now(&Light::ambient), day.ambient)};
}

// Most of its colour is lost, because it is so close.
Colour mist_beside_noon(const Hour& hour) {
    constexpr float kPale = 0.4f, kInClouds = 0.3f;
    const auto now = find(kLight, hour.clock);
    const Light& day = noon_of(kLight);
    const Colour air = over(hour.air, day.haze) * (now(&Light::exposure) / day.exposure * (1 - kInClouds * grey_of(hour)));
    const float bright = brightness(air);
    return mix(air, Colour{bright, bright, bright}, kPale);
}

float outshines(const Hour& hour) {
    constexpr float kInClouds = 0.6f;
    return (1 - hour.dark) * (1 - kInClouds * grey_of(hour));
}

Slant at_hour(const Slant& noon, const Hour& hour) {
    const auto now = find(kSky, hour.clock);
    const Sky& day = noon_of(kSky);
    Slant fall{noon.across * (now(&Sky::across) / day.across), noon.down * (now(&Sky::down) / day.down), noon.soft * (now(&Sky::soft) / day.soft)};
    const float far = std::sqrt(fall.across * fall.across + fall.down * fall.down);
    if (far > kMostSlanted) fall = {fall.across * kMostSlanted / far, fall.down * kMostSlanted / far, fall.soft};
    return fall;
}

}  // namespace beyond
