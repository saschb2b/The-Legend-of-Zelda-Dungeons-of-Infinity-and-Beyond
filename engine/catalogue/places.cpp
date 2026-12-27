// What stands in one place of the game only: the castle's outer wall in the forest, and what the end of the year brings to the square of the village.
#include <algorithm>
#include <utility>

#include "catalogue/gather.h"

namespace beyond {

namespace {

Props with(std::vector<PropCell> cells, int columns, int rows, bool snows, bool evening, bool is_square, bool fine) {
    Props props;
    props.width = columns, props.height = rows;
    props.cells = std::move(cells);
    props.snows = snows, props.evening = evening, props.pole.there = is_square;
    PropBuilder builder(props, fine);
    while (builder.step()) {}
    builder.finish();
    return props;
}

// From the west it runs to the east, then to the north, and to the east again, as before the castle. In that last part a bomb opens it.
Props rampart(bool fine) {
    constexpr int kWide = 32, kHigh = 24, kCorner = 9, kSouth = 15, kNorth = 9;
    std::vector<PropCell> cells(static_cast<size_t>(kWide * kHigh * Props::kPlanes));
    const auto put = [&](int column, int row, Prop::Shape shape, int rows) {
        PropCell& cell = cells[static_cast<size_t>((Props::kUpper * kHigh + row) * kWide + column)];
        cell.prop.shape = shape;
        cell.prop.rows = static_cast<uint8_t>(rows);
        cell.rampart = cell.cover = true;
        cell.matter = Matter::kWet;
    };
    for (int column = 0; column < kWide; column++) {
        const bool west = column < kCorner, turns = west && column >= kCorner - 4;
        const int foot = west ? kSouth : kNorth;
        for (int row = turns ? 2 : foot - 7; row < foot - 3; row++) put(column, row, Prop::kTop, 3);
        for (int row = foot - 3; row < foot && column != kCorner - 1; row++) put(column, row, Prop::kFront, foot - row);
    }
    for (int row = 2; row < 6; row++) put(kCorner - 1, row, Prop::kTop, 3);
    for (int row = 6; row < kSouth; row++) put(kCorner - 1, row, Prop::kSlope, 3);
    return with(std::move(cells), kWide, kHigh, false, false, false, fine);
}

void add_rampart(Bodies& to) {
    for (const bool breach : {false, true}) {
        Body body;
        body.key = breach ? "rampart breach" : "rampart";
        body.place = Body::kLeans;  // Behind it lies the castle.
        // The game draws it with these, in another order everywhere, and its door is a thing.
        if (breach) body.object = "oCastleWallDoor";
        else body.also = {drawing_of(88, 81, 5, 13)};
        body.build = [breach](bool fine, Built& built) {
            take_faces(rampart(fine), built, [breach](int group, const Corner*) { return (group == Props::kBreach) == breach; });
        };
        to.push_back(std::move(body));
    }
}

void add_winter(Bodies& to) {
    constexpr int kSquare = 60;  // tiles. Snowman and lanterns have their places in the room of the square
    const auto square = [](bool evening, bool fine) { return with(std::vector<PropCell>(static_cast<size_t>(kSquare * kSquare * Props::kPlanes)), kSquare, kSquare, true, evening, true, fine); };
    Body snowman;
    snowman.key = "snowman";
    snowman.build = [square](bool fine, Built& built) { take_faces(square(false, fine), built, [](int, const Corner*) { return true; }); };
    to.push_back(std::move(snowman));
    Body lanterns;
    lanterns.key = "lanterns";
    lanterns.state = "a cord of them";
    lanterns.build = [square](bool fine, Built& built) {
        // The one between the northern houses
        take_faces(square(true, fine), built, [](int, const Corner* corners) {
            return std::all_of(corners, corners + 4, [](const Corner& corner) { return corner.x > 100 && corner.x < 270 && corner.y > 300 && corner.y < 400; });
        });
    };
    to.push_back(std::move(lanterns));
}

}  // namespace

void add_places(Bodies& to) {
    add_rampart(to);
    add_winter(to);
}

}  // namespace beyond
