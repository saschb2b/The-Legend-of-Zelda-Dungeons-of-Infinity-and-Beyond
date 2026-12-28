// What scripts make and then name by a number: ds_lists, maps, grids, queues, priority queues and buffers. And the files that
// are open. Engine::data owns all of it.
//
//     List* list = find_list(call, 7);           the one that an argument names, nullptr after an error if there is none
//     if (!list) return {};
//     list->values.push_back(…);
//
//     Map& map = data.maps[data.maps.add()];     a new one, whose number a function gives to the script
//     map.set("video_vendor", "…");
//
// Every kind has numbers of its own from 0 on, and a new thing gets the lowest free one. A pointer to a thing is good until
// the thing is destroyed. The values inside are held like any other, so Memory::collect needs to know nothing about them.
#pragma once

#include <algorithm>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <queue>
#include <string>
#include <utility>
#include <vector>

#include "core/bytes.h"
#include "library/ini.h"
#include "script/array.h"
#include "script/function.h"
#include "script/text.h"
#include "script/value.h"

namespace beyond {

template <typename Thing>
class Numbered {
public:
    // nullptr if there is none with this number.
    Thing* find(int number) const {
        const size_t place = static_cast<size_t>(number);
        return place < things_.size() ? things_[place].get() : nullptr;
    }
    Thing& operator[](int number) { return *things_[static_cast<size_t>(number)]; }

    // Gives the number of the new thing.
    int add(Thing thing = {}) {
        int number = static_cast<int>(things_.size());
        if (free_.empty()) {
            things_.emplace_back();
        } else {
            number = free_.top();
            free_.pop();
        }
        things_[static_cast<size_t>(number)] = std::make_unique<Thing>(std::move(thing));
        return number;
    }
    // False if there is none with this number.
    bool remove(int number) {
        if (!find(number)) return false;
        const std::unique_ptr<Thing> gone = std::move(things_[static_cast<size_t>(number)]);
        free_.push(number);
        return true;
    }

    template <typename Visit>
    void each(Visit&& visit) {
        for (const std::unique_ptr<Thing>& thing : things_) {
            if (thing) visit(*thing);
        }
    }

private:
    friend struct WholeState;
    std::vector<std::unique_ptr<Thing>> things_;
    std::priority_queue<int, std::vector<int>, std::greater<int>> free_;  // the numbers without a thing, the lowest on top
};

struct List {
    std::vector<Value> values;
};

// A text and a number are never the same key, true and 1 are. This game only keeps a few things in a map.
struct Map {
    std::vector<std::pair<Value, Value>> entries;  // the key and its value

    Value* find(const Value& key);
    void set(const Value& key, Value value);
};

struct Grid {
    int width = 0, height = 0;
    std::vector<Value> cells;  // row by row

    bool has(int x, int y) const { return static_cast<unsigned>(x) < static_cast<unsigned>(width) && static_cast<unsigned>(y) < static_cast<unsigned>(height); }
    Value& at(int x, int y) { return cells[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)]; }
    // Keeps what lies in both sizes, new cells hold 0.
    void resize(int new_width, int new_height);
};

struct Queue {
    std::deque<Value> values;  // the oldest first
};

struct Priority {
    struct Entry {
        Value value;
        Value priority;
    };
    std::vector<Entry> entries;  // the oldest first
};

// Bytes with a place where the next one is read or written.
struct Buffer {
    enum Kind { kFixed = 0, kGrow = 1, kWrap = 2, kFast = 3 };  // GameMaker's numbers

    int kind = kFixed;
    int alignment = 1;           // a number begins at a multiple of this
    std::vector<uint8_t> bytes;  // all there are, unless `file` holds them. Those never written hold 0
    Ref<Text> file;              // what buffer_load has read, until somebody writes into the buffer. A text of all of it is the same one
    bool ends_with_zero = false; // whether the 0 behind that text is in the file too, as after buffer_write with buffer_string
    size_t place = 0;
    size_t used = 0;             // up to here something was written

    // Copies bytes to a place, which a growing buffer makes room for. What does not fit is left out: false.
    bool put(size_t at, Bytes from);
    size_t size() const { return view().size; }
    Bytes view() const {
        if (!file) return {bytes.data(), bytes.size()};
        return {reinterpret_cast<const uint8_t*>(file->data()), file->size + (ends_with_zero ? size_t{1} : 0)};
    }
};

// A text that file_text_open_… has opened. It is read as a whole at the start and written as a whole at the end.
struct TextFile {
    std::string name;
    std::string text;
    size_t place = 0;     // where reading goes on
    bool writes = false;
};

struct Data {
    Numbered<List> lists;
    Numbered<Map> maps;
    Numbered<Grid> grids;
    Numbered<Queue> queues;
    Numbered<Priority> priorities;
    Numbered<Buffer> buffers;
    Numbered<TextFile> text_files;

    // Two numbers that are not further apart are the same for searches in these structures (ds_set_precision).
    double precision = 1e-8;

    // The ini file between ini_open and ini_close. There is only one at a time.
    bool ini_is_open = false;
    std::string ini_name;
    Ini ini;

    // What file_find_first has found and file_find_next has not given yet, the next one last.
    std::vector<std::string> search;

    // Shows every value in a list, map, grid or queue. It may be changed.
    void each_value(const std::function<void(Value&)>& visit);
};

// What argument i of a function names. If there is nothing with this number the script gets an error and the answer is nullptr.
List* find_list(Call& call, int i);
Map* find_map(Call& call, int i);
Grid* find_grid(Call& call, int i);
Queue* find_queue(Call& call, int i);
Priority* find_priority(Call& call, int i);
Buffer* find_buffer(Call& call, int i);

// Argument i as the number of a thing or a place in one: cut towards zero, and -1 for all that lie before the first. Scripts ask
// for thousands of them in every step, so the usual case is short.
inline int place(Call& call, int i) {
    const Value& number = call[i];
    if (number.holds_real() && number.real() >= 0 && number.real() < kLongestArray) return static_cast<int>(number.real());
    return std::max(call.whole(i), -1);
}

}  // namespace beyond
