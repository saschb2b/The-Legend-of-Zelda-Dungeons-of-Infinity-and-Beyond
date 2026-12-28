// Carved figures: view/sculptures.cpp. One half are files as they come. The others get a right head and small numbers here, so that the changes are
// in their corners, their faces and the orders of these.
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
    if (in.byte() % 2 == 0) return try_file(in.rest());
    const uint8_t grades = 1 + in.byte() % 2, orders = 1 + in.byte() % 2, halves = 1 + in.byte() % 2;
    std::vector<uint8_t> file = {'B', 'E', 'Y', 'M', 1, grades, orders, halves, 0, 0, 0, 0, 0, 0, 0, 0};
    const auto add_number = [&](int number) { file.insert(file.end(), {static_cast<uint8_t>(number & 255), static_cast<uint8_t>(number >> 8)}); };
    const auto add_bytes = [&](size_t count) {
        for (size_t i = 0; i < count; i++) file.push_back(in.byte());
    };
    add_bytes(orders * 3u);
    if (file.size() % 2) file.push_back(0);
    for (int grade = 0; grade < grades; grade++) {
        const int points = 1 + in.byte() % 12, faces = 1 + in.byte() % 12;
        int sizes[2] = {};
        add_number(points), add_number(faces);
        for (int order = 0; order < orders; order++) add_number(sizes[order] = in.byte() % (faces * halves + 1));
        add_bytes(static_cast<size_t>(points) * 10 + static_cast<size_t>(faces + faces % 2));
        // Nearly all of these numbers are there.
        for (int i = 0; i < faces * 4; i++) add_number(in.byte() % (points * 32 + 1) % (points + 1));
        for (int order = 0; order < orders; order++) {
            for (int i = 0; i < sizes[order]; i++) {
                const int what = in.byte();
                add_number(what % faces + (halves > 1 && what > 127 ? 0x8000 : 0));
            }
        }
    }
    try_file(view(file));
}

}  // namespace beyond
