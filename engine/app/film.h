// --film: the pictures of some steps, as they are and one after the other, for a program that makes a film of them.
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>

#include "core/png.h"
#include "library/options.h"

namespace beyond {

class Film {
public:
    explicit Film(const Options::Film& options) : options_(options) {}
    ~Film() { stop(); }
    Film(const Film&) = delete;
    Film& operator=(const Film&) = delete;

    // Begins the file if a film is wanted. False with a reason if it cannot be written.
    bool start(std::string& error);
    // Whether the picture after this step belongs to the film.
    bool wants(int64_t step) const;
    // All pictures have the size of the first one. The film ends with a message if one has another size or cannot be written.
    void add(const Pixels& picture);
    void stop();

private:
    const Options::Film& options_;
    FILE* file_ = nullptr;
    int width_ = 0, height_ = 0;
};

}  // namespace beyond
