// A child with a hidden window. It says hello (0), gives the quality (1 to 4), the total shader count (low then high byte),
// then its contribution to the whole (5 to 105) after each shader. Only the last byte followed by a clean exit means
// that the driver has put its work away.
#pragma once

namespace beyond {

constexpr int kFirstPercent = 5, kFinished = 106, kMostChildren = 4;
int prepare_shaders(int count, char** arguments);

}  // namespace beyond
