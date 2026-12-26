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
    explicit Film(const Options& options) : options_(options.film), between_(options.between) {}
    ~Film() { stop(); }
    Film(const Film&) = delete;
    Film& operator=(const Film&) = delete;

    // Begins the file if a film is wanted. False with a reason if it cannot be written.
    bool start(std::string& error);
    // Whether the picture after this step belongs to the film.
    bool wants(int64_t step) const;
    // The game waits after this step (App::linger), and the film goes on. False if there is one, but it has not begun yet or is over.
    bool wait(int64_t step, int sixtieths);
    // All pictures have the size of the first one. The film ends with a message if one has another size or cannot be written.
    void add(const Pixels& picture);
    void stop();

private:
    const Options::Film& options_;
    const int& between_;  // so many pictures more it has for each step
    FILE* file_ = nullptr;
    int width_ = 0, height_ = 0;
    int64_t waited_ = 0;  // sixtieths of a second since its first picture
};

}  // namespace beyond
