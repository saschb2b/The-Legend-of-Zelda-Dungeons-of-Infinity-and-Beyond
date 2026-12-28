// The form of a body as the viewer in the page reads it (tools/bodies.html): 20 bytes for each corner and four corners for each face, first those that the
// camera of the game sees, then the others, then plants. A program can read again what an older one has written, so that both are measured and drawn alike.
//
// Plain data in and out. It needs neither a window nor the game.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "catalogue/bodies.h"
#include "core/bytes.h"
#include "core/png.h"

namespace beyond {

// `makers` has the function that has built each face, `marks` what is wrong with it (mesh.h). Either may be empty.
std::vector<uint8_t> shape_of(const Built& built, const std::vector<int>& makers, const std::vector<uint16_t>& marks);

// A page on the disk may load nothing but scripts and pictures, and what such a picture shows is closed to its viewer. So this is a script with both: the shape
// and the drawing that lies on it.
std::vector<uint8_t> script_of(const std::string& name, const std::vector<uint8_t>& shape, const Pixels& drawing);
// False if it is none. The ground, and the colours that plants have in their area, are not in it and stay as they are.
bool read_script(Bytes script, Built& built, Pixels& drawing);

}  // namespace beyond
