// Most tests want one picture of some hundred (--shots, --film), or none. With --hidden nobody sees the others, so the graphics chip draws them only as
// far as something needs them (Graphics::begin_picture). --every-picture draws all, and so does whatever asks how long a picture takes. --one-picture-in
// draws some of them, for whoever looks for what breaks there and has no time for all.
#pragma once

#include <cstdint>
#include <optional>

#include "draw/graphics.h"
#include "library/options.h"

namespace beyond {

class SeenPictures {
public:
    explicit SeenPictures(const Options& options) : options_(options) {}
    // What the picture after this step is for, which comes next. `is_saved`: it goes into a file. Nothing if all are drawn.
    std::optional<Graphics::Seen> next(int64_t step, bool is_saved) const;

private:
    bool is_saved_until(int64_t step, int64_t last) const;  // whether one after this step and up to the last goes into a file

    const Options& options_;
};

}  // namespace beyond
