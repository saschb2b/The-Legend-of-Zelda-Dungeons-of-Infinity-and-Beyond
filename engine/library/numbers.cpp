// Arithmetic: rounding, powers, angles, the smallest and the largest.
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/fused.h"
#include "library/engine.h"
#include "library/library.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;

double to_radians(double degrees) { return degrees * kPi / 180; }
double to_degrees(double radians) { return radians * 180 / kPi; }

// Sine and cosine come out differently in the last digit from one C library to another. These are the same everywhere, and the
// same as in the recordings. The polynomials are those of FDLIBM, good for up to an eighth of a turn, and this is its notice:
//     Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//     Developed at SunPro, a Sun Microsystems, Inc. business.
//     Permission to use, copy, modify, and distribute this software is freely granted, provided that this notice is preserved.
struct Angle {
    int quarters;       // turns of 90 degrees, 0 to 3
    double rest, more;  // what is left, and what the last digit of `rest` leaves out
};
Angle divide(double radians) {
    constexpr double kQuarter = 0x1.921FB54442D18p0, kMore = 0x1.1A62633145C07p-54;  // a quarter turn, the second part likewise
    int quarters = 0;
    const double rest = std::remquo(radians, kQuarter, &quarters);
    const double more = std::nearbyint((radians - rest) / kQuarter) * kMore;
    return {quarters & 3, rest - more, (rest - (rest - more)) - more};
}
double sine_of_rest(const Angle& angle) {
    const double x = angle.rest, square = x * x, cube = square * x;
    const double tail = 8.33333333332248946124e-03 + square * (-1.98412698298579493134e-04 + square * 2.75573137070700676789e-06) +
                        square * (square * square) * (-2.50507602534068634195e-08 + square * 1.58969099521155010221e-10);
    return x - ((square * (0.5 * angle.more - cube * tail) - angle.more) + cube * 1.66666666666666324348e-01);
}
double cosine_of_rest(const Angle& angle) {
    const double x = angle.rest, square = x * x, fourth = square * square;
    const double tail = square * (4.16666666666666019037e-02 + square * (-1.38888888888741095749e-03 + square * 2.48015872894767294178e-05)) +
                        fourth * fourth * (-2.75573143513906633035e-07 + square * (2.08757232129817482790e-09 + square * -1.13596475577881948265e-11));
    const double half = 0.5 * square, most = 1 - half;
    return most + (((1 - most) - half) + (square * tail - x * angle.more));
}
double sine(double radians, int quarters = 0) {
    const Angle angle = divide(radians);
    switch ((angle.quarters + quarters) & 3) {
        case 0: return sine_of_rest(angle);
        case 1: return cosine_of_rest(angle);
        case 2: return -sine_of_rest(angle);
        default: return -cosine_of_rest(angle);
    }
}
double cosine(double radians) { return sine(radians, 1); }

Value abs(Call& call) { return std::fabs(call.real(0)); }
Value floor(Call& call) { return std::floor(call.real(0)); }
Value ceil(Call& call) { return std::ceil(call.real(0)); }
// To the even neighbour at .5, and never -0.
Value round(Call& call) { return std::nearbyint(call.real(0)) + 0.0; }
Value frac(Call& call) { return std::fmod(call.real(0), 1); }
Value sign(Call& call) {
    const double number = call.real(0);
    return (number > 0) - (number < 0);
}

Value sqr(Call& call) { return call.real(0) * call.real(0); }
// A number that is only a little below 0 counts as 0.
Value sqrt(Call& call) {
    const double number = call.real(0);
    return std::sqrt(number < 0 && number >= -call.scripts().epsilon ? 0 : number);
}
// Without a result it is "not a number", which has a sign on some systems and here none.
Value power(Call& call) {
    const double result = std::pow(call.real(0), call.real(1));
    return std::isnan(result) ? std::fabs(result) : result;
}
Value exp(Call& call) { return std::exp(call.real(0)); }
Value ln(Call& call) { return std::log(call.real(0)); }
Value log2(Call& call) { return std::log2(call.real(0)); }
Value log10(Call& call) { return std::log10(call.real(0)); }
Value logn(Call& call) { return std::log(call.real(1)) / std::log(call.real(0)); }

Value sin(Call& call) { return sine(call.real(0)); }
Value cos(Call& call) { return cosine(call.real(0)); }
Value tan(Call& call) { return std::tan(call.real(0)); }
Value arcsin(Call& call) { return std::asin(call.real(0)); }
Value arccos(Call& call) { return std::acos(call.real(0)); }
Value arctan(Call& call) { return std::atan(call.real(0)); }
Value arctan2(Call& call) { return std::atan2(call.real(0), call.real(1)); }
Value dsin(Call& call) { return sine(to_radians(call.real(0))); }
Value dcos(Call& call) { return cosine(to_radians(call.real(0))); }
Value dtan(Call& call) { return std::tan(to_radians(call.real(0))); }
Value darctan(Call& call) { return to_degrees(std::atan(call.real(0))); }
Value darctan2(Call& call) { return to_degrees(std::atan2(call.real(0), call.real(1))); }
Value degtorad(Call& call) { return to_radians(call.real(0)); }
Value radtodeg(Call& call) { return to_degrees(call.real(0)); }

// These two give the argument itself with its kind.
Value min(Call& call) {
    int lowest = 0;
    for (int i = 1; i < call.count(); i++) {
        if (call.real(i) < call.real(lowest)) lowest = i;
    }
    return call[lowest];
}
Value max(Call& call) {
    int highest = 0;
    for (int i = 1; i < call.count(); i++) {
        if (call.real(i) > call.real(highest)) highest = i;
    }
    return call[highest];
}

Value mean(Call& call) {
    double sum = 0;
    for (int i = 0; i < call.count(); i++) sum += call.real(i);
    return sum / call.count();
}
// Of two in the middle the larger one.
Value median(Call& call) {
    std::vector<double> numbers;
    for (int i = 0; i < call.count(); i++) numbers.push_back(call.real(i));
    std::sort(numbers.begin(), numbers.end());
    return numbers[numbers.size() / 2];
}

Value clamp(Call& call) { return std::min(std::max(call.real(0), call.real(1)), call.real(2)); }
Value lerp(Call& call) { return fused(call.real(1) - call.real(0), call.real(2), call.real(0)); }

const Function number_functions[] = {
    {"abs", 1, 1, abs},
    {"sign", 1, 1, sign},
    {"floor", 1, 1, floor},
    {"ceil", 1, 1, ceil},
    {"round", 1, 1, round},
    {"frac", 1, 1, frac},
    {"sqr", 1, 1, sqr},
    {"sqrt", 1, 1, sqrt},
    {"power", 2, 2, power},
    {"exp", 1, 1, exp},
    {"ln", 1, 1, ln},
    {"log2", 1, 1, log2},
    {"log10", 1, 1, log10},
    {"logn", 2, 2, logn},
    {"sin", 1, 1, sin},
    {"cos", 1, 1, cos},
    {"tan", 1, 1, tan},
    {"arcsin", 1, 1, arcsin},
    {"arccos", 1, 1, arccos},
    {"arctan", 1, 1, arctan},
    {"arctan2", 2, 2, arctan2},
    {"dsin", 1, 1, dsin},
    {"dcos", 1, 1, dcos},
    {"dtan", 1, 1, dtan},
    {"darctan", 1, 1, darctan},
    {"darctan2", 2, 2, darctan2},
    {"degtorad", 1, 1, degtorad},
    {"radtodeg", 1, 1, radtodeg},
    {"min", 1, kAnyNumber, min},
    {"max", 1, kAnyNumber, max},
    {"mean", 1, kAnyNumber, mean},
    {"median", 1, kAnyNumber, median},
    {"clamp", 3, 3, clamp},
    {"lerp", 3, 3, lerp},
};

}  // namespace

void add_number_functions(Scripts& scripts) { scripts.add(number_functions); }

}  // namespace beyond
