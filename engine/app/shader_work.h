// A child with a hidden window. It says hello (0), gives the quality (1 to 4), then the percentage of its share (5 to 105).
// Only 100 percent followed by a clean exit means that the driver has put its work away.
#pragma once

namespace beyond {

constexpr int kFirstPercent = 5, kMostChildren = 4;
int prepare_shaders(int count, char** arguments);

}  // namespace beyond
