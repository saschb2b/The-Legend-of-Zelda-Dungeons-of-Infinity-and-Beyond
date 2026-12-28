// Sixteen groups of cumulus, each with a common floor. Depth and slopes let the light turn without painting them again.
#pragma once

#include <vector>

#include "draw/graphics.h"

namespace beyond {

class CloudBanks {
public:
    bool prepare(Graphics& graphics);
    int texture() const { return showing_ ? texture_ : 0; }
    float strength() const { return static_cast<float>(showing_) / kFade; }
    void close(Graphics& graphics);

private:
    static constexpr int kFade = 36;
    struct Billow {
        float x, y, width, height, floor;
    };
    void grow(int group);
    void row(int y, unsigned char* pixels) const;

    int texture_ = 0, rows_ = 0, showing_ = 0;
    std::vector<Billow> billows_;
};

}  // namespace beyond
