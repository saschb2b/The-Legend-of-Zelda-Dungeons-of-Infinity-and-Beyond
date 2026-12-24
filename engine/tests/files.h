// Small helpers for the tests of everything that reads and writes files.
#pragma once

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "core/bytes.h"

namespace beyond {

inline Bytes view(const std::vector<uint8_t>& bytes) { return {bytes.data(), bytes.size()}; }

// Empty if there is no such file.
inline std::vector<uint8_t> read_file(const std::string& path) {
    std::vector<uint8_t> bytes;
    FILE* file = fopen(path.c_str(), "rb");
    if (!file) return bytes;
    static uint8_t block[1 << 16];
    for (size_t size; (size = fread(block, 1, sizeof block, file)) > 0;) bytes.insert(bytes.end(), block, block + size);
    fclose(file);
    return bytes;
}

inline bool has_file(const std::string& path) {
    FILE* file = fopen(path.c_str(), "rb");
    return file && fclose(file) == 0;
}

inline bool write_file(const std::string& path, const std::vector<uint8_t>& bytes) {
    FILE* file = fopen(path.c_str(), "wb");
    if (!file) return false;
    const bool good = bytes.empty() || fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    return fclose(file) == 0 && good;
}

// Counts what went wrong and says it.
struct Failures {
    int count = 0;
    bool check(bool good, const std::string& what) {
        if (!good && ++count <= 20) printf("wrong: %s\n", what.c_str());
        return good;
    }
};

// The same numbers in every run.
struct TestDice {
    uint32_t state = 1;
    uint32_t roll() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    size_t below(size_t limit) { return roll() % limit; }
};

}  // namespace beyond
