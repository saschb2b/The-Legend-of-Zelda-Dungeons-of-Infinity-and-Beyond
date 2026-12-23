#include "core/fused.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace beyond {

#if defined(__FP_FAST_FMA)  // the processor has an instruction for it

double fused(double a, double b, double c) { return __builtin_fma(a, b, c); }

#else

// S. Boldo and G. Melquiond, "Emulation of a FMA and correctly rounded sums: proved algorithms using rounding to odd" (2008).

namespace {

// A result and what its rounding has left out. Both together are exact.
struct Exact {
    double result, rest;
};

Exact add(double a, double b) {
    const double sum = a + b, added = sum - a;
    return {sum, (a - (sum - added)) + (b - added)};
}

Exact multiply(double a, double b) {
    constexpr double kHalves = 0x1p27 + 1;  // cuts a number into two halves, whose products need no rounding
    const double a_high = a * kHalves - (a * kHalves - a), a_low = a - a_high;
    const double b_high = b * kHalves - (b * kHalves - b), b_low = b - b_high;
    const double product = a * b;
    return {product, a_low * b_low - (((product - a_high * b_high) - a_low * b_high) - a_high * b_low)};
}

// The sum, with an odd last digit if it was rounded, on the side where the true one lies. So it is never taken for the middle
// between two numbers when it is rounded once more.
double add_to_odd(double a, double b) {
    Exact sum = add(a, b);
    uint64_t bits;
    std::memcpy(&bits, &sum.result, sizeof bits);
    if ((sum.rest > 0 || sum.rest < 0) && (bits & 1) == 0) {
        bits += (sum.rest > 0) == (sum.result > 0) ? 1 : ~uint64_t{0};
        std::memcpy(&sum.result, &bits, sizeof bits);
    }
    return sum.result;
}

}  // namespace

double fused(double a, double b, double c) {
    constexpr double kLarge = 0x1p900;
    const double plain = std::fabs(a * b);
    if (!(plain > 1 / kLarge && plain < kLarge && std::fabs(a) < kLarge && std::fabs(b) < kLarge && std::fabs(c) < kLarge)) {
        return a * b + c;  // 0, no number, or nothing that a game counts with
    }
    const Exact product = multiply(a, b);
    const Exact low = add(c, product.rest);
    const Exact high = add(product.result, low.result);
    return high.result + add_to_odd(low.rest, high.rest);
}

#endif

}  // namespace beyond
