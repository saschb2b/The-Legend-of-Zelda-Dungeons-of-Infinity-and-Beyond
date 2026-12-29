// Translated programs of the last start, for the next one. Most systems keep them by themselves: Mesa, Android, browsers. The drivers of many
// handhelds do not, and there every start would take as long as the first.
//
// Where the system does it, ours can cost more than they save: AMD's driver for Windows needs 75 ms to take one back and 2 ms to translate it again.
// Nobody knows all drivers, so as soon as taking back takes long, a few programs are translated as well, and the way that is quicker more often stays.
//
// While the first start of the program waits for the original game, somebody else may have translated them already (app/head_start.h): in a context of its own,
// and then hands over such a file, or in the same one, and then the programs themselves (add_ready).
//
// Plain bytes and numbers in and out, so it can be tested by itself.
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
    bool is_open() const { return is_open_; }  // also false for a maker who is quicker without us
    bool is_of(std::string_view maker) const;  // whether open() was for this one
    bool wants_keys() const { return is_open_ || !ready_.empty(); }
    int count() const { return static_cast<int>(entries_.size()); }

    static uint64_t key_of(std::string_view vertex, std::string_view fragment);
    Program find(uint64_t key) const;
    // Another one to be kept. For as long as it lives the bytes of find() may be somewhere else afterwards.
    void add(uint64_t key, uint32_t format, Bytes code);
    // The driver does not want its own programs any more.
    void forget();
    // The driver has taken one back in so many seconds. True if the same one shall be translated now as well, and compare() hears how long that took.
    // Once it is known which way is the quicker one, the file says so and nobody asks again.
    bool took_back(double seconds);
    void compare(double seconds);

    // One that is there in the present context, by OpenGL's number. Whoever finds it owns it from then on.
    void add_ready(uint64_t key, uint32_t program) { ready_.push_back({key, program}); }
    uint32_t find_ready(uint64_t key);          // 0 if there is none
    std::vector<uint32_t> take_ready();         // all that nobody has asked for

    // Whether there is something that is not on the disk: whoever reads the file removes it, too. And all of it.
    bool has_news() const { return has_news_; }
    const std::vector<uint8_t>& take();

private:
    struct Entry {
        uint64_t key;
        uint32_t format, size;
        size_t at;  // of its bytes
    };

    struct Ready {
        uint64_t key;
        uint32_t program;
    };

    // What the last byte of the head says: whether taking back is quicker than translating again.
    enum Answer : uint8_t { kUnknown = '?', kQuicker = 'y', kSlower = 'n' };
    Answer answer() const { return static_cast<Answer>(file_[head_ - 1]); }
    void give_up();

    bool is_open_ = false, has_news_ = false;
    size_t head_ = 0;             // so long is what stands before the first of them
    std::vector<uint8_t> file_;
    std::vector<Entry> entries_;
    std::vector<Ready> ready_;
    double all_ = 0, last_ = 0;   // seconds for taking back: all of them, and the last one
    int quicker_ = 0, slower_ = 0;  // so often it was that, compared with translating
};

}  // namespace beyond
