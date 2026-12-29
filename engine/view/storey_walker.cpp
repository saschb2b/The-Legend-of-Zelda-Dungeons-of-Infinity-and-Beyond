#include "view/storey_walker.h"

#include "view/atlas.h"
#include "view/props.h"
#include "view/read.h"

namespace beyond {

namespace {

constexpr int kFine = 4;  // Pictures of bodies are read softly. So each of his pixels has so many there, and stays sharp.
constexpr int kSteps = 9;  // of the game, for each of his

Area place(bool to_west) { return {to_west ? (StoreyWalker::kWide + 2) * kFine : 0, Atlas::kScreens, StoreyWalker::kWide * kFine, StoreyWalker::kTall * kFine}; }

}  // namespace

Modeller::Picture StoreyWalker::picture(bool to_west) {
    constexpr double kInside = 0.5;
    const Area at = place(to_west);
    const double left = static_cast<double>(Props::kOnCanvas) + at.x;
    return {left + kInside, at.y + kInside, left + at.width - kInside, at.y + at.height - kInside};
}

void StoreyWalker::lay(Drawing& drawing, const StoreyMoment& moment, bool flat_kept) {
    if (!flat_kept) {
        laid_name_ = nullptr;
        laid_frame_ = -1;
    }
    const char* const name = moment.walker();
    if (!name) return;
    if (name != name_) name_ = name, sprite_ = find_sprite(game_, name);
    const Drawing::Sprite* const sprite = drawing.find_sprite(sprite_);
    if (!sprite) return;
    const bool west = moment.goes_west();
    const int frame = moment.age() / kSteps;
    if (flat_kept && name == laid_name_ && west == laid_west_ && frame == laid_frame_) return;
    const Area at = place(west);
    drawing.graphics.set_view(0, 0, kWide, kTall, at);
    if (flat_kept) {
        drawing.graphics.set_clip(at);
        drawing.graphics.clear(0);
        drawing.graphics.set_clip({});
    }
    drawing.sprite_part_ext(sprite_, frame, 0, 0, kWide, kTall, 0, 0, 1, 1, 0xFFFFFF, 1);
    laid_name_ = name;
    laid_west_ = west;
    laid_frame_ = frame;
}

}  // namespace beyond
