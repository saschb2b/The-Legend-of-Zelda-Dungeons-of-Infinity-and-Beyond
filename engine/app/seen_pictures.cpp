#include "app/seen_pictures.h"

#include <algorithm>

namespace beyond {

std::optional<Graphics::Seen> SeenPictures::next(int64_t step, bool is_saved) const {
    const Options& of = options_;
    const bool is_timed = of.time || of.benchmark || of.between > 0 || of.display > 0;
    if (of.every_picture || !of.hidden || !of.counted() || is_timed || !of.losses.empty()) return std::nullopt;
    // A step that begins a room has no picture of its own. Then the one before it is saved.
    if (is_saved || is_saved_until(step, step + of.every)) return Graphics::Seen::kWhole;
    const int64_t picture = step / of.every, one_in = of.one_picture_in;
    if (one_in > 0 && picture % one_in == 0) return Graphics::Seen::kWhole;
    // Walls that stand in water are drawn there from the picture before, which shows the water, too. So a picture has something of those before it.
    const int64_t before = Graphics::kEchoes - 1;
    const bool is_before_one = one_in > 0 && (picture + before) / one_in > picture / one_in;
    return is_before_one || is_saved_until(step, step + before * of.every) ? Graphics::Seen::kSoon : Graphics::Seen::kNobody;
}

bool SeenPictures::is_saved_until(int64_t step, int64_t last) const {
    const Options::Film& film = options_.film;
    if (!film.file.empty() && film.first <= last && step <= film.last) return true;
    return std::any_of(options_.shots.begin(), options_.shots.end(), [&](int64_t shot) { return shot > step && shot <= last; });
}

}  // namespace beyond
