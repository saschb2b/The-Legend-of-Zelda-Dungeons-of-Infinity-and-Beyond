// Arithmetic on 32-bit floats with exactly the results of GameMaker's player, see docs/LANGUAGE.md, "Numbers that must match".
// Angles of GML are in degrees, counted against the clock, while y grows downwards.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

namespace beyond::single {

constexpr float kPi = 3.14159265358979f;

// a * b + c, rounded once, on every machine.
inline float fused(float a, float b, float c) {
#if defined(__FP_FAST_FMAF) || defined(__FMA__) || defined(__ARM_FEATURE_FMA)
    return __builtin_fmaf(a, b, c);
#else
    // A double holds the product exactly, but rounds the sum. A sum that was rounded gets an odd last bit, on the side
    // where the true one lies. Then it never looks like the middle between two floats, and rounding it to a float is right.
    const double product = static_cast<double>(a) * b;
    double sum = product + c;
    const double added = sum - product;
    const double lost = (product - (sum - added)) + (c - added);
    uint64_t bits;
    std::memcpy(&bits, &sum, sizeof bits);
    if ((lost > 0 || lost < 0) && (bits & 1) == 0) {
        bits += (lost > 0) == (sum > 0) ? 1 : ~uint64_t{0};
        std::memcpy(&sum, &bits, sizeof sum);
    }
    return static_cast<float>(sum);
#endif
}

// Sine and cosine of an angle in radians, and the angle in radians of a point as seen from 0, 0.
float sine(float angle);
float cosine(float angle);
float arctangent(float y, float x);

inline float radians(float degrees) { return degrees * kPi / 180.0f; }

// The nearest whole number if it is closer than `margin`, otherwise the value itself.
float settle(float value, float margin);

// point_direction: the angle from the first point to the second in degrees, 0 up to 360.
float direction(float x1, float y1, float x2, float y2);

// point_distance is length(x2 - x1, y2 - y1).
float length(float x, float y);

// lengthdir_x and lengthdir_y: where a step of this length into a direction leads.
float lengthdir_x(float length, float degrees);
float lengthdir_y(float length, float degrees);

// The turn from `from` to `to` in degrees, -180 up to 180: angle_difference(to, from).
float angle_difference(float to, float from);

// The movement of an instance. GameMaker keeps both forms, and setting one works the other out.
struct Motion {
    float hspeed = 0;
    float vspeed = 0;
    float speed = 0;
    float direction = 0;

    void set_speed(float value);
    void set_direction(float degrees);
    void set_hspeed(float value);
    void set_vspeed(float value);

    // motion_set and move_towards_point: both at once.
    void set(float new_direction, float new_speed);
    // motion_add, and gravity in every step.
    void add(float towards, float amount);
    // Friction in every step: brings the speed closer to 0 and stops there.
    void slow(float friction);
};

}  // namespace beyond::single
