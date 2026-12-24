// Keeps answers that only depend on the question and on what is built. What stands still or hangs on a wall asks for the same in every
// picture, and some of these answers take a long way through the walls of a room.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>

namespace beyond {

// A `Question` has a number(), which should mostly be another one for another question, and can be compared. More than `kTries` that want
// the same places take them from each other, so there may be any number of them.
template <typename Question, typename Answer, uint32_t kPlaces, uint32_t kTries = 4>
class Answers {
public:
    // The answer, from `find()` if nobody has asked since `version`, which is another one after every change, was the same.
    template <typename Find>
    const Answer& get(uint32_t version, const Question& question, Find&& find) {
        const uint32_t first = question.number();
        Entry* entry = &entries_[first % kPlaces];
        for (uint32_t i = 0; i < kTries; i++) {
            Entry& next = entries_[(first + i) % kPlaces];
            if (next.known && next.version == version && next.question == question) return next.answer;
            if (next.known && next.version == version) continue;
            entry = &next;  // Whoever asked before found this one free, too, so nothing of this version lies behind it.
            break;
        }
        *entry = {true, version, question, find()};
        return entry->answer;
    }

private:
    struct Entry {
        bool known = false;
        uint32_t version = 0;
        Question question{};
        Answer answer{};
    };
    Entry entries_[kPlaces];
};

// A place in a room as such a number. Most of them are whole pixels or halves, and many of these whole tiles.
inline uint32_t number_of_place(double x, double y) {
    const auto whole = [](double from) { return static_cast<uint32_t>(static_cast<int>(from * 2)); };
    const uint32_t both = whole(x) * 0x9E3779B1u ^ whole(y) * 0x85EBCA77u;
    return both >> 16 ^ both;
}

}  // namespace beyond
