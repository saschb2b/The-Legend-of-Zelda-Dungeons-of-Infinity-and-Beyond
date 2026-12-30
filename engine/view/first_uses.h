// The last work that a driver does on a shader. Some do it only when the shader draws for the first time, and once more where its colours mix in
// another way or go on a picture of another kind. On a PC with one of the fastest graphics chips that took three seconds for the first picture of the
// title, although all of its shaders had long been there. So whoever has time before that lets each of them draw once in every way in which the view does
// it, without a single pixel.
//
// The list of these ways is in first_uses.cpp. It comes from a recording of the title, of our pages and of every room of all floors. Nothing depends on
// it: a way that is missing there costs its moment later, in the dark before the title or in the first room that has it. The shader of everything that has
// none is not in it, because every Graphics has one of its own.
#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

#include "draw/graphics.h"
#include "view/quality.h"

namespace beyond {

class FirstUses {
public:
    explicit FirstUses(Graphics& graphics, bool hidden_window = false) : graphics_(graphics), hidden_window_(hidden_window) {}
    FirstUses(const FirstUses&) = delete;
    FirstUses& operator=(const FirstUses&) = delete;

    // Where one sees them: on the title and on every page of ours, or only later. What both have belongs to the title.
    // kAround covers shaders and depth-only passes used only by the camera behind Link.
    enum Place { kTitle, kForest, kRooms, kAround };
    // Lets some of these shaders draw in all their ways, and waits until the driver is through with that: for about so many seconds, but at least one of them.
    // False if none is left. They have to be prepared. For another quality or another place it begins anew.
    bool work(Quality quality, Place place, const std::vector<int>& shaders, double seconds, bool bright = false);
    void stop();  // needs the same OpenGL context as work()

    // So many have drawn, it took so many seconds, and the longest of them so many
    struct Done {
        int count = 0;
        double seconds = 0, longest = 0;
    };
    const Done& done() const { return done_; }
    size_t count() const { return uses_.size(); }
    size_t done_count() const { return next_; }
    double share() const { return uses_.empty() ? 0 : static_cast<double>(next_) / static_cast<double>(uses_.size()); }
    // All names in the list, for a test
    static std::vector<std::string_view> names(bool title_only = false);

private:
    struct Way;
    struct Use {
        const Way* way;
        int shader;
        bool bright;
    };
    static const Way kWays[];
    static std::vector<std::string_view> names_of(const Way& way);
    void find(Quality quality, Place place, const std::vector<int>& shaders);
    void draw(const Use& use);

    Graphics& graphics_;
    const bool hidden_window_;
    bool is_found_ = false, bright_ = false;            // whether uses_ is for these two:
    Quality quality_ = Quality::kSmallest;
    Place place_ = kTitle;
    std::vector<Use> uses_;
    size_t next_ = 0;                  // of them
    int canvas_ = 0, small_ = 0, light_ = 0, depth_canvas_ = 0, depth_light_ = 0, mesh_ = 0;
    Done done_;
};

}  // namespace beyond
