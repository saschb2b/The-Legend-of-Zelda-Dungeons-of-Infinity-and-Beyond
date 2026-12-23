#include "core/single.h"

namespace beyond::single {
namespace {

// An angle in radians as whole quarter turns and a rest of at most an eighth turn to either side.
struct Quarters {
    double rest;
    uint32_t count;
};

constexpr double kQuarter = 0x1.921FB54442D18p0;  // pi / 2

// For angles from 120 on, where a double has too few digits of pi. Multiplies with the digits of 2 / pi that matter:
// higher ones only add full turns, lower ones are too small.
Quarters reduce_large(float angle) {
    static constexpr uint32_t kTwoByPi[] = {0xA2F9836E, 0x4E441529, 0xFC2757D1, 0xF534DDC0,
                                            0xDB629599, 0x3C439041, 0xFE5163AB};
    int exponent;
    const uint32_t mantissa = static_cast<uint32_t>(std::frexp(std::fabs(angle), &exponent) * 0x1p24f);
    // The angle is mantissa * 2^(exponent - 24). A digit of 2 / pi at place n, worth 2^-n, adds full turns up to here:
    const int skipped = exponent - 24 - 2;
    const auto digits = [skipped](int word) {  // 32 binary digits, `word` words behind the skipped ones
        const int at = skipped + 32 * word;
        if (at < 0) return kTwoByPi[0] >> -at;
        const uint64_t both = static_cast<uint64_t>(kTwoByPi[at / 32]) << 32 | kTwoByPi[at / 32 + 1];
        return static_cast<uint32_t>(both >> (32 - at % 32));
    };
    // The lowest 96 bits of the product hold two bits of quarter turns and 94 behind the point. The top 64 are enough.
    const uint64_t low = static_cast<uint64_t>(mantissa) * digits(2);
    const uint64_t middle = static_cast<uint64_t>(mantissa) * digits(1) + (low >> 32);
    const uint64_t high = static_cast<uint64_t>(mantissa) * digits(0) + (middle >> 32);
    const uint64_t turns = high << 32 | (middle & 0xFFFFFFFFu);
    const uint32_t count = static_cast<uint32_t>((turns + (1ull << 61)) >> 62);
    const int64_t left = static_cast<int64_t>(turns - (static_cast<uint64_t>(count) << 62));
    const double rest = static_cast<double>(left) * 0x1p-62 * kQuarter;
    return angle < 0 ? Quarters{-rest, 0u - count} : Quarters{rest, count};
}

Quarters reduce(float angle) {
    const double wide = angle;
    if (std::fabs(angle) < 0x1.921FB6p-1f) return {wide, 0};
    if (std::fabs(angle) < 120.0f) {
        const int32_t count = (static_cast<int32_t>(wide * 0x1.45F306DC9C883p+23) + 0x800000) >> 24;
        return {wide - count * kQuarter, static_cast<uint32_t>(count)};
    }
    if (!std::isfinite(angle)) return {NAN, 0};
    return reduce_large(angle);
}

// Sine and cosine between -pi / 4 and pi / 4.
double small_sine(double x) {
    const double x2 = x * x;
    const double x3 = x * x2;
    return (x + x3 * -0x1.555545995a603p-3) + x3 * x2 * (0x1.1107605230bc4p-7 + x2 * -0x1.994eb3774cf24p-13);
}
double small_cosine(double x) {
    const double x2 = x * x;
    const double x4 = x2 * x2;
    return ((1.0 + x2 * -0x1.ffffffd0c621cp-2) + x4 * 0x1.55553e1068f19p-5) +
           x4 * x2 * (-0x1.6c087e89a359dp-10 + x2 * 0x1.99343027bf8c3p-16);
}

float sine_of(Quarters angle) {
    const double value = angle.count & 1 ? small_cosine(angle.rest) : small_sine(angle.rest);
    return static_cast<float>(angle.count & 2 ? -value : value);
}

// The arctangent of a number from 0 on.
float arctangent_of(float x) {
    struct Base { float high, low; };  // The arctangents of 0.5, 1, 1.5 and infinity, each as a sum
    Base base = {0, 0};
    if (x < 0x1p-12f) return x;
    const bool reduced = x >= 0.4375f;
    if (x >= 2.4375f) {
        base = {1.5707962513e+00f, 7.5497894159e-08f};
        x = -1.0f / x;
    } else if (x >= 1.1875f) {
        base = {9.8279368877e-01f, 3.4473217170e-08f};
        x = (x - 1.5f) / (1.0f + 1.5f * x);
    } else if (x >= 0.6875f) {
        base = {7.8539812565e-01f, 3.7748947079e-08f};
        x = (x - 1.0f) / (x + 1.0f);
    } else if (reduced) {
        base = {4.6364760399e-01f, 5.0121582440e-09f};
        x = (2.0f * x - 1.0f) / (2.0f + x);
    }
    const float z = x * x;
    const float w = z * z;
    const float s = z * (3.3333328366e-01f + w * (1.4253635705e-01f + w * 6.1687607318e-02f)) +
                    w * (-1.9999158382e-01f + w * -1.0648017377e-01f);
    if (!reduced) return x - x * s;
    return base.high - ((x * s - base.low) - x);
}

}  // namespace

float sine(float angle) { return sine_of(reduce(angle)); }

float cosine(float angle) {
    Quarters turned = reduce(angle);
    turned.count++;
    return sine_of(turned);
}

float arctangent(float y, float x) {
    constexpr float kHalfTurn = 3.1415927410e+00f;
    constexpr float kRest = -8.7422776573e-08f;  // pi - kHalfTurn
    const float slope = std::fabs(y / x);
    float angle = 1.5707963705e+00f;  // Straight up or down, or so close that it makes no difference
    if (!(slope > 0x1p26f)) {
        angle = y == 0 ? 0 : arctangent_of(slope);
        if (std::signbit(x)) angle = kHalfTurn - (angle - kRest);
    }
    return std::signbit(y) ? -angle : angle;
}

float settle(float value, float margin) {
    const float whole = std::rint(value);
    return std::fabs(value - whole) < margin ? whole : value;
}

float direction(float x1, float y1, float x2, float y2) {
    if (x1 == x2 && y1 == y2) return 0;
    const float angle = arctangent(-(y2 - y1), x2 - x1) * 180.0f / kPi;
    return angle < 0 ? angle + 360.0f : angle;
}

float length(float x, float y) { return std::sqrt(fused(x, x, y * y)); }

// Close to 0 it is 0, with its sign. Other whole numbers attract nothing.
static float step(float value) { return std::fabs(value) < 0.00001f ? std::copysign(0.0f, value) : value; }
float lengthdir_x(float length, float degrees) { return step(length * cosine(radians(degrees))); }
float lengthdir_y(float length, float degrees) { return step(-length * sine(radians(degrees))); }

float angle_difference(float to, float from) {
    return std::fmod(std::fmod(to - from, 360.0f) + 540.0f, 360.0f) - 180.0f;
}

namespace {

constexpr float kSpeedMargin = 0.0001f;

// Brings a direction into 0 up to 360.
float around(float degrees) {
    degrees = std::fmod(degrees, 360.0f);
    return degrees < 0 ? degrees + 360.0f : degrees;
}

void parts_from_speed(Motion& motion) {
    const float angle = radians(motion.direction);
    motion.hspeed = settle(motion.speed * cosine(angle), kSpeedMargin) + 0.0f;
    motion.vspeed = settle(-(motion.speed * sine(angle)), kSpeedMargin) + 0.0f;
}

void speed_from_parts(Motion& motion) {
    float degrees = motion.direction;  // Stays when nothing moves
    if (motion.hspeed != 0) degrees = arctangent(-motion.vspeed, motion.hspeed) * 180.0f / kPi;
    else if (motion.vspeed != 0) degrees = motion.vspeed > 0 ? 270.0f : 90.0f;
    motion.direction = around(settle(degrees, kSpeedMargin) + 0.0f);
    motion.speed = settle(length(motion.hspeed, motion.vspeed), kSpeedMargin);
}

}  // namespace

void Motion::set_speed(float value) {
    if (value == speed) return;
    speed = value;
    parts_from_speed(*this);
}

void Motion::set_direction(float degrees) {
    direction = around(degrees);
    parts_from_speed(*this);
}

void Motion::set_hspeed(float value) {
    if (value == hspeed) return;
    hspeed = value;
    speed_from_parts(*this);
}

void Motion::set_vspeed(float value) {
    if (value == vspeed) return;
    vspeed = value;
    speed_from_parts(*this);
}

void Motion::set(float new_direction, float new_speed) {
    direction = around(new_direction);
    speed = new_speed;
    parts_from_speed(*this);
}

void Motion::add(float towards, float amount) {
    const float angle = radians(towards);
    hspeed = fused(amount, cosine(angle), hspeed);
    vspeed = fused(-amount, sine(angle), vspeed);
    speed_from_parts(*this);
}

void Motion::slow(float friction) {
    if (friction == 0 || speed == 0) return;
    float slower = speed > 0 ? speed - friction : speed + friction;
    if ((speed > 0) != (slower > 0)) slower = 0;
    set_speed(slower);
}

}  // namespace beyond::single
