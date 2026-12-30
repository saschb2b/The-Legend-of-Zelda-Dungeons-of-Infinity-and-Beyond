// The carved figures (view/sculptures.h) of this checkout, for tests that look at them. CMakeLists.txt says where it is.
#pragma once

#include <string>
#include <vector>

#include "system/real_files.h"
#include "view/sculptures.h"

namespace beyond {

inline void load_carved() {
    Sculpture::load([](const std::string& path, std::vector<uint8_t>& to) { return read_file(BEYOND_CHECKOUT "/game/" + path, to); });
}

}  // namespace beyond
