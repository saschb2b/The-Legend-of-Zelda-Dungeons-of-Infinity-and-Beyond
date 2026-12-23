// Puts many small pictures together on few large ones, so that they can be drawn without changing the texture.
#pragma once

#include <vector>

#include "core/png.h"

namespace beyond {

class Sheets {
public:
    explicit Sheets(int side) : side_(side) {}  // of a sheet, in pixels

    struct Place {
        int sheet = 0;  // number in sheets()
        int x = 0, y = 0;
    };
    // Whether a picture is small enough, with the border of one pixel that it gets.
    bool fits(const Pixels& picture) const { return picture.width + 2 <= side_ && picture.height + 2 <= side_; }
    // Little room is lost if the highest pictures come first.
    Place add(const Pixels& picture);

    const std::vector<Pixels>& sheets() const { return sheets_; }

private:
    // Pictures stand side by side in rows.
    struct Row {
        int sheet, y, height;
        int used;  // from the left
    };
    int side_;
    std::vector<Row> rows_;
    std::vector<Pixels> sheets_;
};

}  // namespace beyond
