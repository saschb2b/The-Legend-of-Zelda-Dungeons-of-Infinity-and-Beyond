// Translated programs of the last start, for the next one. Most systems keep them by themselves: Mesa, Android, browsers. The drivers of many
// handhelds do not, and there every start would take as long as the first.
//
// Plain bytes in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "core/bytes.h"

namespace beyond {

class KeptPrograms {
public:
    struct Program {
        uint32_t format = 0;  // the driver's own number for the kind of its bytes
        Bytes code;           // nothing if there is no such program
    };

    // `file` is what take() gave once, or anything else. Only the same `maker` can use that: the driver, its version and ours. From now on
    // programs are kept.
    void open(std::vector<uint8_t> file, std::string_view maker);
    void close();
    bool is_open() const { return is_open_; }

    static uint64_t key_of(std::string_view vertex, std::string_view fragment);
    Program find(uint64_t key) const;
    // Another one to be kept. For as long as it lives the bytes of find() may be somewhere else afterwards.
    void add(uint64_t key, uint32_t format, Bytes code);
    // The driver does not want its own programs any more.
    void forget();

    // Whether there is something that is not on the disk: whoever reads the file removes it, too. And all of it.
    bool has_news() const { return has_news_; }
    const std::vector<uint8_t>& take();

private:
    struct Entry {
        uint64_t key;
        uint32_t format, size;
        size_t at;  // of its bytes
    };

    bool is_open_ = false, has_news_ = false;
    size_t head_ = 0;             // so long is what stands before the first of them
    std::vector<uint8_t> file_;
    std::vector<Entry> entries_;
};

}  // namespace beyond
