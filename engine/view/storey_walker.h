// Whoever walks along with what goes by up there (storey_moment.h), as the game has drawn them, like the miner who pushes a cart. The present one of their pictures is
// drawn on the canvas of the flat pictures, where the screens of the arcade have their place (atlas.h): that is on another floor. A card in the body of what goes by
// shows this place, so there is nobody on the side where nobody walks.
#pragma once

#include "data/game.h"
#include "draw/drawing.h"
#include "view/modeller.h"
#include "view/storey_moment.h"

namespace beyond {

class StoreyWalker {
public:
    static constexpr int kWide = 12, kTall = 16;  // of the game's pictures of him

    explicit StoreyWalker(const Game& game) : game_(game) {}
    // Into the present target, which is that canvas
    void lay(Drawing& drawing, const StoreyMoment& moment, bool flat_kept = false);
    // Where the one who goes to the west is on it, or to the east
    static Modeller::Picture picture(bool to_west);

private:
    const Game& game_;
    const char* name_ = nullptr;  // of the last sprite, and its number
    int sprite_ = -1;
    const char* laid_name_ = nullptr;
    bool laid_west_ = false;
    int laid_frame_ = -1;
};

}  // namespace beyond
