#include "view/snow_cover.h"

#include <algorithm>
#include <utility>

#include "view/ground_fields.h"
#include "view/ground_paint.h"
#include "view/ground_snow.h"
#include "view/ground_styles.h"

namespace beyond {

namespace {

constexpr float kMostPaved = 12;  // pixels: the snow asks for no more

// How high what one walks on lies there: the tops of stones, or earth as it is in the middle between its lumps
float walked_at(const GroundStyle& style) { return style.near.high > 0 ? style.near.high : style.near.heaps > 0 ? 0.62f * style.near.heaps : SnowCover::kFlat; }

}  // namespace

SnowCover::SnowCover(const GroundPlan& ground, const GroundUse& use, int cell, int columns, int rows)
    : ground_(ground), use_(use), cell_(cell), columns_(columns), rows_(rows), high_(static_cast<size_t>(columns * rows)) {}

bool SnowCover::step() {
    constexpr int kNodes = 12000;
    const int each = std::max(4000 / std::max(columns_, 1), 1);
    const auto over = [&](auto&& visit) {
        for (int i = 0; i < each && done_ < rows_; i++) visit(done_++);
        if (done_ >= rows_) stage_++, done_ = 0;
        return true;
    };
    switch (stage_) {
        case kBlotch: blotch_ = GroundFields::find_blotch(ground_, use_), stage_++; return true;
        case kWarp: warp_ = GroundFields::find_warp(ground_, use_), stage_++; return true;
        case kPaved:
            if (!field_) {
                std::vector<uint8_t> inside(high_.size());
                bool any = false;
                for (size_t at = 0; at < inside.size(); at++) {
                    const int x = std::min(static_cast<int>(at) % columns_ * cell_, ground_.width() - 1), y = std::min(static_cast<int>(at) / columns_ * cell_, ground_.height() - 1);
                    inside[at] = GroundFields::is_paved(style_of(ground_.ground(x, y))), any = any || inside[at];
                }
                if (!any) return stage_++, true;
                field_ = std::make_unique<EdgeField>(std::move(inside), columns_, rows_, kMostPaved / static_cast<float>(cell_));
            }
            if (field_->step(kNodes)) return true;
            paved_ = field_->take();
            for (float& far : paved_) far *= static_cast<float>(cell_);
            field_.reset();
            stage_++;
            return true;
        case kLevel: return over([&](int row) { lay(row); });
        case kSoften:
            soften(done_++ > 0);
            if (done_ == 2) stage_++;
            return true;
        default: return false;
    }
}

void SnowCover::lay(int row) {
    GroundPlace here;
    for (int column = 0; column < columns_; column++) {
        const size_t at = static_cast<size_t>(row * columns_ + column);
        const float x = static_cast<float>(column * cell_), y = static_cast<float>(row * cell_);
        here.near = use_.between(use_.near(), x, y), here.walked = use_.between(use_.walked(), x, y);
        here.blotch = use_.between(blotch_, x, y), here.warp = use_.between(warp_, x, y);
        here.paved = paved_.empty() ? -kMostPaved : paved_[at];
        const GroundStyle& style = style_of(ground_.ground(std::min(column * cell_, ground_.width() - 1), std::min(row * cell_, ground_.height() - 1)));
        high_[at] = walked_at(style) + GroundSnow::level_at(here, use_.between(ground_.snow, x, y));
    }
}

// One ground ends beside another, and what lies on both of them does not.
void SnowCover::soften(bool down) {
    const int next = down ? columns_ : 1, lines = down ? columns_ : rows_, count = down ? rows_ : columns_, line_on = down ? 1 : columns_;
    for (int line = 0; line < lines; line++) {
        float* const first = &high_[static_cast<size_t>(line * line_on)];
        float before = first[0];
        for (int i = 0; i < count; i++) {
            float& here = first[i * next];
            const float was = here;
            here = (before + 2 * was + (i + 1 < count ? first[(i + 1) * next] : was)) / 4;
            before = was;
        }
    }
}

}  // namespace beyond
