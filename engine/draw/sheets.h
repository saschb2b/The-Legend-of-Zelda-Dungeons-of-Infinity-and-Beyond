// Finds places for many small pictures on few large ones, so that they can be drawn without changing the texture.
#pragma once

#include <vector>

namespace beyond {

class Sheets {
public:
    explicit Sheets(int side) : side_(side) {}  // of a sheet, in pixels

    struct Place {
        int sheet = 0;  // from 0 on
        int x = 0, y = 0;
    };
    // Whether a picture is small enough, with the border of one pixel that it gets.
    bool fits(int width, int height) const { return width + 2 <= side_ && height + 2 <= side_; }
    // Little room is lost if the highest pictures come first.
    Place add(int width, int height);
    int count() const { return count_; }  // of the sheets

private:
    // Pictures stand side by side in rows.
    struct Row {
        int sheet, y, height;
        int used;  // from the left
    };
    int side_, count_ = 0;
    std::vector<Row> rows_;
};

}  // namespace beyond
