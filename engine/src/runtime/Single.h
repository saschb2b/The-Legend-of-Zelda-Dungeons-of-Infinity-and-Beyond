// Single precision arithmetic with the results of GameMaker's own player, the same on every
// platform. GameMaker keeps positions, speeds and angles in 32-bit floats and calls the C library
// for sine and arctangent, whose last bit differs between systems.
//
// sine() and cosine() follow the algorithm of ARM's optimized-routines, which glibc and musl use
// (MIT, licenses/arm-optimized-routines.txt). arctangent() follows FreeBSD's msun:
//
//   Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//   Developed at SunPro, a Sun Microsystems, Inc. business.
//   Permission to use, copy, modify, and distribute this software is freely granted, provided
//   that this notice is preserved.
//
// The engine is built with -ffp-contract=off, so a product and a sum are only joined by fused().
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

namespace gm::single {

constexpr float kPi = 3.14159265358979f;

// a * b + c, rounded once.
inline float fused(float a, float b, float c) {
#if defined(__aarch64__) || defined(__FP_FAST_FMAF)
    return __builtin_fmaf(a, b, c);
#else
    // The product is exact in double precision. The sum is rounded to odd, so rounding it again
    // to single precision gives the correctly rounded result.
    const double product = static_cast<double>(a) * b;
    double sum = product + c;
    const double added = sum - product;
    const double lost = (product - (sum - added)) + (c - added);
    if (lost > 0 || lost < 0) {
        uint64_t bits;
        std::memcpy(&bits, &sum, sizeof bits);
        if (!(bits & 1)) bits += (lost > 0) == (sum > 0) ? 1 : -1;
        std::memcpy(&sum, &bits, sizeof bits);
    }
    return static_cast<float>(sum);
#endif
}

namespace detail {
// Whole quarter turns in a large angle, and what is left of it (-pi/4 to pi/4).
inline double quarters(uint32_t bits, int& turns) {
    static const uint32_t digits[] = {  // of 2 / pi
        0x000000a2, 0x0000a2f9, 0x00a2f983, 0xa2f9836e, 0xf9836e4e, 0x836e4e44, 0x6e4e4415, 0x4e441529,
        0x441529fc, 0x1529fc27, 0x29fc2757, 0xfc2757d1, 0x2757d1f5, 0x57d1f534, 0xd1f534dd, 0xf534ddc0,
        0x34ddc0db, 0xddc0db62, 0xc0db6295, 0xdb629599, 0x6295993c, 0x95993c43, 0x993c4390, 0x3c439041};
    const uint32_t* at = &digits[(bits >> 26) & 15];
    const uint32_t whole = ((bits & 0xffffff) | 0x800000) << ((bits >> 23) & 7);
    const uint64_t low = static_cast<uint64_t>(whole) * at[8], middle = static_cast<uint64_t>(whole) * at[4];
    uint64_t sum = ((low >> 32) | (static_cast<uint64_t>(whole * at[0]) << 32)) + middle;
    const uint64_t n = (sum + (1ull << 61)) >> 62;
    sum -= n << 62;
    turns = static_cast<int>(n);
    return static_cast<double>(static_cast<int64_t>(sum)) * 0x1.921FB54442D18p-62;
}

inline float wave(float angle, int cosine) {
    double x = angle;
    int n = 0, turned = 0;
    if (std::fabs(angle) < 120) {
        if (std::fabs(angle) >= 0x1.921FB6p-1f) {
            turned = n = (static_cast<int32_t>(x * 0x1.45F306DC9C883p+23) + 0x800000) >> 24;
            x -= n * 0x1.921FB54442D18p0;
        }
    } else if (std::isfinite(angle)) {
        uint32_t bits;
        std::memcpy(&bits, &angle, sizeof bits);
        x = quarters(bits, n);
        turned = n + (bits >> 31);
    } else {
        return angle - angle;
    }
    const double x2 = x * x;
    if ((n ^ cosine) & 1) {
        const double sign = turned & 2 ? -1 : 1, x4 = x2 * x2, x6 = x4 * x2;
        const double high = sign * -0x1.6c087e89a359dp-10 + x2 * (sign * 0x1.99343027bf8c3p-16);
        const double low = sign + x2 * (sign * -0x1.ffffffd0c621cp-2);
        return static_cast<float>((low + x4 * (sign * 0x1.55553e1068f19p-5)) + x6 * high);
    }
    if ((turned & 3) == 1 || (turned & 3) == 2) x = -x;
    const double x3 = x * x2, x7 = x3 * x2;
    const double high = 0x1.1107605230bc4p-7 + x2 * -0x1.994eb3774cf24p-13;
    return static_cast<float>((x + x3 * -0x1.555545995a603p-3) + x7 * high);
}

inline float arctangent(float x) {
    static const float high[] = {4.6364760399e-01f, 7.8539812565e-01f, 9.8279368877e-01f, 1.5707962513e+00f};
    static const float low[] = {5.0121582440e-09f, 3.7748947079e-08f, 3.4473217170e-08f, 7.5497894159e-08f};
    const bool negative = std::signbit(x);
    const float size = std::fabs(x);
    if (std::isnan(x)) return x;
    if (size >= 0x1p26f) return negative ? -high[3] : high[3];
    int part = -1;
    if (size < 0.4375f) {
        if (size < 0x1p-12f) return x;
    } else if (size < 0.6875f) {
        part = 0;
        x = (2.0f * size - 1.0f) / (2.0f + size);
    } else if (size < 1.1875f) {
        part = 1;
        x = (size - 1.0f) / (size + 1.0f);
    } else if (size < 2.4375f) {
        part = 2;
        x = (size - 1.5f) / (1.0f + 1.5f * size);
    } else {
        part = 3;
        x = -1.0f / size;
    }
    const float z = x * x, w = z * z;
    const float odd = z * (3.3333328366e-01f + w * (1.4253635705e-01f + w * 6.1687607318e-02f));
    const float even = w * (-1.9999158382e-01f + w * -1.0648017377e-01f);
    if (part < 0) return x - x * (odd + even);
    const float angle = high[part] - ((x * (odd + even) - low[part]) - x);
    return negative ? -angle : angle;
}
}  // namespace detail

inline float sine(float angle) { return detail::wave(angle, 0); }
inline float cosine(float angle) { return detail::wave(angle, 1); }

inline float arctangent(float y, float x) {
    if (std::isnan(x) || std::isnan(y)) return x + y;
    constexpr float pi = 3.1415927410e+00f, rest = -8.7422776573e-08f;
    const bool left = std::signbit(x), down = std::signbit(y);
    if (x == 1) return detail::arctangent(y);
    if (y == 0) return left ? (down ? -pi : pi) : y;
    if (x == 0) return down ? -pi / 2 : pi / 2;
    if (std::isinf(x)) {
        const float angle = std::isinf(y) ? (left ? 3 * (pi / 4) : pi / 4) : (left ? pi : 0.0f);
        return down ? -angle : angle;
    }
    uint32_t wide, high;
    std::memcpy(&wide, &x, sizeof wide);
    std::memcpy(&high, &y, sizeof high);
    wide &= 0x7fffffff;
    high &= 0x7fffffff;
    constexpr uint32_t apart = 26u << 23;  // one is more than 2^26 times the other
    if (std::isinf(y) || wide + apart < high) return down ? -pi / 2 : pi / 2;
    const float z = left && high + apart < wide ? 0.0f : detail::arctangent(std::fabs(y / x));
    if (!left) return down ? -z : z;
    return down ? (z - rest) - pi : pi - (z - rest);
}

// Degrees to radians.
inline float radians(float degrees) { return degrees * kPi / 180.0f; }

// The direction of a movement in degrees, 0 to the right and 90 up.
inline float direction(float right, float down) {
    const float degrees = arctangent(-down, right) * 180.0f / kPi;
    return degrees < 0 ? degrees + 360.0f : degrees;
}

// GameMaker's rounding of speeds: this close to a whole number they are that number.
inline float settle(float v, float close = 0.0001f) {
    const float whole = std::nearbyint(v);
    return std::fabs(v - whole) < close ? whole : v;
}

inline float length(float x, float y) { return std::sqrt(fused(x, x, y * y)); }

}  // namespace gm::single
