#include "library/data.h"

#include <algorithm>
#include <cstring>

#include "library/engine.h"
#include "script/convert.h"

namespace beyond {

// Keys are the same if they are exactly equal. A text would count as a number elsewhere, but not here.
static bool is_same_key(const Value& a, const Value& b) { return (a.text() == nullptr) == (b.text() == nullptr) && are_equal(a, b, 0); }

Value* Map::find(const Value& key) {
    for (std::pair<Value, Value>& entry : entries) {
        if (is_same_key(entry.first, key)) return &entry.second;
    }
    return nullptr;
}

void Map::set(const Value& key, Value value) {
    if (Value* const there = find(key)) *there = std::move(value);
    else entries.emplace_back(key, std::move(value));
}

void Grid::resize(int new_width, int new_height) {
    if (new_width == width && new_height > 0) {
        // Rows are added one at a time to list what has to be drawn. They lie behind each other.
        height = new_height;
        cells.resize(static_cast<size_t>(width) * static_cast<size_t>(height), Value(0));
        return;
    }
    Grid grid;
    grid.width = std::max(new_width, 0), grid.height = std::max(new_height, 0);
    grid.cells.assign(static_cast<size_t>(grid.width) * static_cast<size_t>(grid.height), Value(0));
    for (int y = 0; y < std::min(height, grid.height); y++) {
        for (int x = 0; x < std::min(width, grid.width); x++) grid.at(x, y) = std::move(at(x, y));
    }
    *this = std::move(grid);
}

bool Buffer::put(size_t at, Bytes from) {
    if (file) {
        bytes.assign(view().data, view().data + view().size);
        file = {};
    }
    const size_t end = at + from.size;
    if (end > bytes.size() && kind == kGrow) {
        size_t size = std::max<size_t>(bytes.size(), 1);
        while (size < end) size *= 2;
        bytes.resize(size);
    }
    const Bytes fitting = from.part(0, at < bytes.size() ? bytes.size() - at : 0);
    if (fitting.size > 0) memcpy(bytes.data() + at, fitting.data, fitting.size);
    used = std::max(used, at + fitting.size);
    return fitting.size == from.size;
}

void Data::each_value(const std::function<void(Value&)>& visit) {
    const auto all = [&visit](auto& values) {
        for (Value& value : values) visit(value);
    };
    lists.each([&](List& list) { all(list.values); });
    grids.each([&](Grid& grid) { all(grid.cells); });
    queues.each([&](Queue& queue) { all(queue.values); });
    maps.each([&](Map& map) {
        for (std::pair<Value, Value>& entry : map.entries) visit(entry.second);
    });
    priorities.each([&](Priority& priority) {
        for (Priority::Entry& entry : priority.entries) visit(entry.value);
    });
}

template <typename Thing>
static Thing* find_thing(Call& call, int i, const Numbered<Thing>& all, const char* name) {
    const int number = call.whole(i);
    Thing* const thing = all.find(number);
    if (!thing && !call.failed()) call.fail("there is no %s %d", name, number);
    return thing;
}

List* find_list(Call& call, int i) { return find_thing(call, i, call.engine().data.lists, "list"); }
Map* find_map(Call& call, int i) { return find_thing(call, i, call.engine().data.maps, "map"); }
Grid* find_grid(Call& call, int i) { return find_thing(call, i, call.engine().data.grids, "grid"); }
Queue* find_queue(Call& call, int i) { return find_thing(call, i, call.engine().data.queues, "queue"); }
Priority* find_priority(Call& call, int i) { return find_thing(call, i, call.engine().data.priorities, "priority queue"); }
Buffer* find_buffer(Call& call, int i) { return find_thing(call, i, call.engine().data.buffers, "buffer"); }

}  // namespace beyond
