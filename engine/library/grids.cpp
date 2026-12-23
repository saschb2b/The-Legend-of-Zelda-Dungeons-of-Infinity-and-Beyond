// ds_grids. ds_grid_shuffle is in random.cpp.
#include <algorithm>

#include "library/engine.h"
#include "library/library.h"
#include "library/sort.h"
#include "script/convert.h"

namespace beyond {

namespace {

// The grid that the first argument names.
inline Grid* grid_of(Call& call) {
    Grid* const grid = call.scripts().engine.data.grids.find(place(call, 0));
    return grid ? grid : find_grid(call, 0);
}

// Whether a grid of this size is possible. Otherwise the script has made a mistake.
bool is_size(Call& call, int i) {
    const int64_t width = std::max(call.whole(i), 0), height = std::max(call.whole(i + 1), 0);
    if (width * height > kLongestArray) call.fail("a grid of %d x %d is too large", call.whole(i), call.whole(i + 1));
    return !call.failed();
}

Value ds_grid_create(Call& call) {
    if (!is_size(call, 0)) return {};
    Grid grid;
    grid.resize(call.whole(0), call.whole(1));
    return call.engine().data.grids.add(std::move(grid));
}
Value ds_grid_destroy(Call& call) {
    if (find_grid(call, 0)) call.engine().data.grids.remove(call.whole(0));
    return {};
}
Value ds_grid_resize(Call& call) {
    Grid* const grid = grid_of(call);
    if (grid && is_size(call, 1)) grid->resize(call.whole(1), call.whole(2));
    return {};
}
Value ds_grid_width(Call& call) {
    const Grid* const grid = grid_of(call);
    return grid ? grid->width : 0;
}
Value ds_grid_height(Call& call) {
    const Grid* const grid = grid_of(call);
    return grid ? grid->height : 0;
}

// Outside of the grid nothing happens, and there is nothing to find.
Value ds_grid_get(Call& call) {
    Grid* const grid = grid_of(call);
    const int x = place(call, 1), y = place(call, 2);
    return grid && grid->has(x, y) ? grid->at(x, y) : Value();
}
Value ds_grid_set(Call& call) {
    Grid* const grid = grid_of(call);
    const int x = place(call, 1), y = place(call, 2);
    if (grid && grid->has(x, y)) grid->at(x, y) = call[3];
    return {};
}
Value ds_grid_clear(Call& call) {
    if (Grid* const grid = grid_of(call)) std::fill(grid->cells.begin(), grid->cells.end(), call[1]);
    return {};
}

// Adds a number to a number or a text to a text. Everything else takes the place of what was there.
Value ds_grid_add(Call& call) {
    Grid* const grid = grid_of(call);
    const int x = place(call, 1), y = place(call, 2);
    if (!grid || !grid->has(x, y)) return {};
    Value& cell = grid->at(x, y);
    if (cell.is_number() && call[3].is_number()) {
        double number = 0;
        to_real(cell, number);
        cell = number + call.real(3);
    } else if (cell.text() && call[3].text()) {
        cell = join(*cell.text(), *call[3].text());
    } else {
        cell = call[3];
    }
    return {};
}

// The cells of a region that lie in the grid. Its corners can be given in any order and belong to it.
struct Region {
    int left, top, right, bottom;
};
Region region(Call& call, int i, const Grid& grid) {
    return {std::max(std::min(call.whole(i), call.whole(i + 2)), 0), std::max(std::min(call.whole(i + 1), call.whole(i + 3)), 0),
            std::min(std::max(call.whole(i), call.whole(i + 2)), grid.width - 1), std::min(std::max(call.whole(i + 1), call.whole(i + 3)), grid.height - 1)};
}
// Calls `visit` with each cell, row by row, as long as it answers true.
template <typename Visit>
void visit_region(Grid& grid, const Region& region, Visit&& visit) {
    for (int y = region.top; y <= region.bottom; y++) {
        for (int x = region.left; x <= region.right; x++) {
            if (!visit(grid.at(x, y))) return;
        }
    }
}

Value ds_grid_get_sum(Call& call) {
    Grid* const grid = grid_of(call);
    if (!grid) return {};
    double sum = 0;
    visit_region(*grid, region(call, 1, *grid), [&sum](const Value& cell) {
        double number;
        if (to_real(cell, number)) sum += number;
        return true;
    });
    return sum;
}
Value ds_grid_get_max(Call& call) {
    Grid* const grid = grid_of(call);
    if (!grid) return {};
    Value highest;
    visit_region(*grid, region(call, 1, *grid), [&highest](const Value& cell) {
        if (highest.is_undefined() || compare(cell, highest, 0) == Order::kGreater) highest = cell;
        return true;
    });
    return highest;
}
Value ds_grid_value_exists(Call& call) {
    Grid* const grid = grid_of(call);
    if (!grid) return 0;
    bool exists = false;
    visit_region(*grid, region(call, 1, *grid), [&](const Value& cell) { return !(exists = is_match(cell, call[5], call.engine().data.precision)); });
    return exists ? 1 : 0;
}

// ds_grid_set_grid_region(to, from, x1, y1, x2, y2, to_x, to_y). Both can be the same grid.
Value ds_grid_set_grid_region(Call& call) {
    Grid* const to = find_grid(call, 0);
    Grid* const from = find_grid(call, 1);
    if (!to || !from) return {};
    const Region part = region(call, 2, *from);
    std::vector<Value> copied;
    visit_region(*from, part, [&copied](const Value& cell) { return copied.push_back(cell), true; });
    // The part of the region that lies outside of the grid still counts for the place of the rest.
    const int64_t across = int64_t{call.whole(6)} - std::min(call.whole(2), call.whole(4)), down = int64_t{call.whole(7)} - std::min(call.whole(3), call.whole(5));
    size_t next = 0;
    for (int y = part.top; y <= part.bottom; y++) {
        for (int x = part.left; x <= part.right; x++, next++) {
            const int64_t to_x = x + across, to_y = y + down;
            if (to_x >= 0 && to_x < to->width && to_y >= 0 && to_y < to->height) to->at(static_cast<int>(to_x), static_cast<int>(to_y)) = std::move(copied[next]);
        }
    }
    return {};
}

// Puts whole rows into the order of one column.
Value ds_grid_sort(Call& call) {
    Grid* const grid = grid_of(call);
    const int column = place(call, 1);
    if (!grid || !grid->has(column, 0)) return {};
    std::vector<int> rows;
    for (int y = 0; y < grid->height; y++) rows.push_back(y);
    sort_by_value(rows, call.yes(2), [&](int y) -> const Value& { return grid->at(column, y); });
    std::vector<Value> cells;
    cells.reserve(grid->cells.size());
    for (const int y : rows) {
        for (int x = 0; x < grid->width; x++) cells.push_back(std::move(grid->at(x, y)));
    }
    grid->cells = std::move(cells);
    return {};
}

const Function grid_functions[] = {
    {"ds_grid_create", 2, 2, ds_grid_create},
    {"ds_grid_destroy", 1, 1, ds_grid_destroy},
    {"ds_grid_resize", 3, 3, ds_grid_resize},
    {"ds_grid_width", 1, 1, ds_grid_width},
    {"ds_grid_height", 1, 1, ds_grid_height},
    {"ds_grid_get", 3, 3, ds_grid_get},
    {"ds_grid_set", 4, 4, ds_grid_set},
    {"ds_grid_clear", 2, 2, ds_grid_clear},
    {"ds_grid_add", 4, 4, ds_grid_add},
    {"ds_grid_get_sum", 5, 5, ds_grid_get_sum},
    {"ds_grid_get_max", 5, 5, ds_grid_get_max},
    {"ds_grid_value_exists", 6, 6, ds_grid_value_exists},
    {"ds_grid_set_grid_region", 8, 8, ds_grid_set_grid_region},
    {"ds_grid_sort", 3, 3, ds_grid_sort},
};

}  // namespace

void add_grid_functions(Scripts& scripts) { scripts.add(grid_functions); }

}  // namespace beyond
