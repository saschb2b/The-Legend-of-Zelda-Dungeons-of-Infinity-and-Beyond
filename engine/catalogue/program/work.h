// What the files of this program share (bodies.cpp).
#pragma once

#include <array>
#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "catalogue/bodies.h"
#include "catalogue/judge.h"
#include "catalogue/mesh.h"
#include "catalogue/portraits.h"
#include "catalogue/sources.h"
#include "core/sha256.h"
#include "system/real_files.h"

namespace beyond {

std::string quoted(const std::string& text);
std::string number(double value);

// A name for whatever has gone into it. Two of a few thousand never have the same 16 letters.
class Name {
public:
    template <typename T>
    Name& add(const std::vector<T>& all) {
        sum_.add({reinterpret_cast<const uint8_t*>(all.data()), all.size() * sizeof(T)});
        return add(std::to_string(all.size()));
    }
    Name& add(const std::string& text) {
        sum_.add({reinterpret_cast<const uint8_t*>(text.data()), text.size()});
        return *this;
    }
    Name& add(const Pixels& picture) { return add(picture.rgba).add(std::to_string(picture.width)); }
    std::string finish() { return sum_.finish().substr(0, 16); }

private:
    Sha256 sum_;
};

// A drawing without its colours: of each pixel the how manieth of them it has, 0 where there is none
struct Lines {
    int width = 0;
    size_t colours = 0;
    std::vector<uint8_t> at;
};

// The game builds with one thread, and what it has made once it may keep for all that comes later. So the threads here take turns, in the order of the list:
// then a body is always the same, and the same functions have built it.
class Turns {
public:
    template <typename Make>
    void take(size_t number, Make&& make) {
        std::unique_lock<std::mutex> lock(mutex_);
        done_.wait(lock, [&] { return next_ == number; });
        make();
        next_++;
        done_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable done_;
    size_t next_ = 0;
};

struct Work {
    std::vector<Body> bodies;
    std::vector<std::string> told;
    Sources sources;
    std::string folder;
    std::string salt;     // of the names of all pictures
    std::string colours;  // that everything is made of
    int side = 144;       // of one picture, in pixels
    std::atomic<size_t> next{0};
    Turns turns;
    std::atomic<int> failed{0};
    std::mutex reads;  // of the game's pages
    std::mutex names;
    std::set<std::string> written;
    std::map<std::string, Lines> lines;  // of all drawings by their names
    // For one round of somebody's work: the scripts of the shapes that a body had before (shapes.h), near and far, and then what the game drew of it in both,
    // or nothing if nobody knows that. By its key and its state
    bool is_round = false;
    std::map<std::string, std::vector<std::array<std::string, kLevels * 2>>> before;
};

bool write(Work& work, const std::string& path, const std::vector<uint8_t>& contents);
// Unless it is there, or somebody else is about to
template <typename Make>
void write_once(Work& work, const std::string& name, Make&& make) {
    {
        const std::lock_guard<std::mutex> lock(work.names);
        if (!work.written.insert(name).second) return;
    }
    const std::string path = work.folder + "/" + name;
    if (!file_size(path)) write(work, path, make());
}

// How many pixels one of the game has in such a picture
double scale_of(const Work& work, const Extent& size);
// A body in one of its levels, from its sides (kSightsOf) beside each other. The camera of the game gets `drawn`, in the order of its faces if that is known, and
// every other eye gets `built`. `size` is that of all that shall fit into a picture, and a line goes around the place of its `drawing`.
Pixels strip_of(const Work& work, const Body& body, const Built& built, const Built& drawn, bool in_order, const Extent& size, const Paints& paints, const Pixels& drawing, Level level);
extern const std::vector<int> kSightsOf[kLevels];  // sight_of()
constexpr int kBesideDrawn = kBehindHim + 1;       // and among them from beside, what the game itself draws
std::vector<uint8_t> file_of(Pixels strip);
// The numbers of a mesh, what is too much of each, and what they are made from, for the list
std::string told_of(const Mesh& mesh, Level level);

// What it was before, measured and drawn like what it is now, how far its outline has moved, and what one does not see any more. Empty if there was none.
struct Levels {
    const Built& near;
    const Built& far;
    const Mesh& near_mesh;
    const Mesh& far_mesh;
    const Built& near_drawn;  // strip_of()
    const Built& far_drawn;
    bool in_order;
    Extent size;
};
// Whether that order is known of all that it was before. If not, nothing is drawn in it, or one could not compare them.
bool knows_order(const Work& work, const Body& body);
std::string before_of(Work& work, const Body& body, const Levels& now, const Paints& paints, const Pixels& drawing);
// The names of the pictures that show the bare form of both levels
std::string drafts_of(Work& work, const Levels& levels);

}  // namespace beyond
