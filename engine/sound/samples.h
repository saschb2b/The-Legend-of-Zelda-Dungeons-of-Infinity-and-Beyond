// The loops over many samples, the only parts of the mixer whose speed counts. They are written so that GCC and Clang turn
// them into vector instructions. The memory that a function writes never overlaps what it reads.
#pragma once

#include <cstdint>

namespace beyond {

// 16 bit samples as floats. `unit` is what a sample of 1 becomes.
void unpack(const int16_t* from, int count, float unit, float* to);

// Floats as 16 bit samples, rounded, and cut where they do not fit. `full` is what 1.0 becomes.
void pack(const float* from, int count, float full, int16_t* to);

// Adds samples to a sum. Their gain starts at `gain` and grows by `slope` with each of them.
void add(const float* from, int count, float gain, float slope, float* sum);

// Adds a value that goes back to nothing in kEase samples. Hides a jump in a sum, if the value is the jump turned around.
constexpr int kEase = 128;
void ease(float value, float* sum);

// Reads between the samples, with a cubic curve through the four around each place. The first place lies `fraction` / 2^32
// behind from[1], the next ones `step` / 2^32 further each.
void interpolate(const float* from, uint32_t fraction, uint64_t step, int count, float* to);

// Multiplies with a gain as add() does, then bends what is louder than kLoud so that it never goes beyond 1.
constexpr float kLoud = 0.8f;
void limit(float* samples, int count, float gain, float slope);

}  // namespace beyond
