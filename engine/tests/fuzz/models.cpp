// Carved figures. Try the bytes as supplied, or repair only the outer
// lengths so a mutation inside a mesh also reaches the carving reader.
#include <algorithm>
#include <cmath>

#include "tests/fuzz/input.h"
#include "view/all_around.h"
#include "view/models.h"
#include "view/sculptures.h"

namespace beyond {

namespace {

void try_file(Bytes file) {
    Sculpture figure;
    std::string error;
    const bool good = figure.read(file, error);
    must(good != figure.is_empty() && good == error.empty(), "a file is a figure, or there is none and a reason");
    if (!good) return;
    for (const bool around : {true, false}) {
        AllAround::set(around);
        for (const bool fine : {true, false}) {
            std::vector<Corner> corners;
            figure.add({space_on_floor(0, 0, 0, 0, 0), fine, corners}, {{{}, {}}});
            must(corners.size() % 4 == 0 && corners.size() <= 2 * file.size, "each face that it shows is in the file");
            must(std::all_of(corners.begin(), corners.end(), [](const Corner& one) { return std::fabs(one.x) <= 128 && std::fabs(one.y) <= 128 && std::fabs(one.z) <= 128 && std::isfinite(one.u + one.v); }),
                 "each corner has a place");
        }
    }
}

}  // namespace

void fuzz_models(Bytes all) {
    Pieces in(all);
    const bool repair = in.byte() % 2 != 0;
    const auto glb = in.rest();
    if (!repair || glb.size < 28 || glb.size > 4 * 1024 * 1024) return try_file(glb);
    const size_t json = glb.u32(12);
    if (json > glb.size - 28) return try_file(glb);
    std::vector<uint8_t> file(glb.data, glb.data + glb.size);
    for (size_t i = 0; i < 4; i++) {
        file[8 + i] = static_cast<uint8_t>(glb.size >> (8 * i));
        file[20 + json + i] = static_cast<uint8_t>((glb.size - 28 - json) >> (8 * i));
    }
    try_file(view(file));
}

}  // namespace beyond
