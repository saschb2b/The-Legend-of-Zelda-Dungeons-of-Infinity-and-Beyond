#include "view/ground_work.h"

#include <algorithm>
#include <cstring>
#include <utility>

#include "view/skin_painter.h"

namespace beyond {

namespace {

#if defined(__3DS__)
uint64_t sum_of(const BandedPixels& picture) {
    uint64_t sum = 1, eight;
    const size_t stride = static_cast<size_t>(picture.width) * 4;
    for (int y = 0; y < picture.height; ++y) {
        const uint8_t* const row = picture.row(y);
        for (size_t at = 0; at + sizeof eight <= stride; at += sizeof eight) {
            std::memcpy(&eight, row + at, sizeof eight);
            sum = (sum ^ eight) * 0x9E3779B97F4A7C15u;
            sum ^= sum >> 29;
        }
    }
    return sum;
}
#else
uint64_t sum_of(const Pixels& picture) {
    uint64_t sum = 1, eight;
    for (size_t at = 0; at + sizeof eight <= picture.rgba.size(); at += sizeof eight) {
        std::memcpy(&eight, &picture.rgba[at], sizeof eight);
        sum = (sum ^ eight) * 0x9E3779B97F4A7C15u;
        sum ^= sum >> 29;
    }
    return sum;
}
#endif

// Some lines of a picture. Its alpha says how much of what lies below stays, but the graphics processor wants to know how much is covered: then a
// floor that comes slowly only needs a colour for all of it (Scene::lay_ground).
void send_lines(Graphics& graphics, int texture, const Pixels& picture, int first, int count) {
    if (count <= 0) return;
    const size_t line = static_cast<size_t>(picture.width) * 4;
    const auto from = picture.rgba.begin() + static_cast<ptrdiff_t>(static_cast<size_t>(first) * line);
    std::vector<uint8_t> pixels(from, from + static_cast<ptrdiff_t>(static_cast<size_t>(count) * line));
    for (size_t at = 3; at < pixels.size(); at += 4) pixels[at] = static_cast<uint8_t>(255 - pixels[at]);
    graphics.fill_texture(texture, first, count, pixels.data());
}

}  // namespace

void GroundModel::remove(Graphics& graphics) const {
    for (const int one : {paint, texture}) {
        if (one) graphics.remove_texture(one);
    }
    if (tiles) graphics.remove_block(tiles);
}

void GroundModel::take(GroundModel& other) {
    picture = std::move(other.picture);
#if defined(__3DS__)
    banded_picture = std::move(other.banded_picture);
#endif
    skin = std::move(other.skin);
    paint = std::exchange(other.paint, 0);
    texture = std::exchange(other.texture, 0);
    rows = other.rows;
    sum = std::exchange(other.sum, 0);
    dust = std::move(other.dust);
    dusty = other.dusty;
    shown = other.shown;
}

void GroundModel::leave_out(Graphics& graphics, const GroundPlan& plan) {
    if (picture.rgba.empty()) return;
    bool any = false;
    for (size_t i = 0; i < plan.grounds.size(); i++) {
        uint8_t* const pixel = &picture.rgba[i * 4];
        if (plan.grounds[i] != GroundStyle::kNothing || pixel[3] == 255) continue;
        std::fill_n(pixel, 3, uint8_t{0});
        pixel[3] = 255;
        any = true;
    }
    if (any) send_lines(graphics, paint, picture, 0, picture.height);
}

GroundWork::~GroundWork() {
    for (const Floor& floor : floors_) {
        for (const int one : {floor.is_shown ? 0 : floor.paint, floor.texture}) {
            if (one) graphics_.remove_texture(one);
        }
    }
}

void GroundWork::add(bool upper, GroundPlan plan) {
#if defined(__3DS__)
    constexpr int fine = 1;
#else
    const int fine = full_ ? SkinPainter::kBestFine : SkinPainter::kLightFine;
#endif
    floors_[upper].painter = std::make_unique<GroundPainter>(std::move(plan), grit_, fine, !full_);
}

void GroundWork::take(bool upper, GroundWork& other) { std::swap(floors_[upper], other.floors_[upper]); }

void GroundWork::let_in(bool upper, std::vector<GroundPlan::Drip> drips) {
    if (floors_[upper].painter) floors_[upper].painter->let_in(std::move(drips));
}

void GroundWork::mark(bool upper, std::vector<GroundTrace> traces) {
    if (floors_[upper].painter) floors_[upper].painter->mark(std::move(traces));
}

bool GroundWork::find_form(bool upper, GroundModel& model) {
    GroundPainter* const painter = floors_[upper].painter.get();
    if (!painter || painter->has_form()) return false;
    painter->step();
    if (painter->has_form()) model.form = painter->form();
    return true;
}

void GroundWork::begin_with(int top, int bottom) {
    for (Floor& floor : floors_) {
        if (!floor.painter) continue;
        const int height = floor.painter->ground().height();
        floor.seen = {std::clamp(top, 0, height), std::clamp(bottom, 0, height)};
        floor.painter->begin_with(floor.seen.top, floor.seen.bottom);
    }
}

// The floor that lacks something that somebody sees, and then one after the other
int GroundWork::next() const {
    for (const bool all : {false, true}) {
        for (int upper = 0; upper < kNone; upper++) {
            const Floor& floor = floors_[upper];
            if (floor.painter && (all || (floor.seen.any() && !floor.painter->finished(floor.seen.top, floor.seen.bottom).any()))) return upper;
        }
    }
    return kNone;
}

int GroundWork::step(GroundModel (&ground)[2], int texels, bool softly) {
    const int upper = next();
    if (upper == kNone) return 0;
    Floor& floor = floors_[upper];
    const int took = floor.painter->step(texels);
    if (took > 0) send(floor), show(floor, ground[upper], softly);
    else finish(floor, ground[upper], softly);
    return std::max(took, 1);
}

bool GroundWork::paints() const {
    const int upper = next();
    return upper != kNone && floors_[upper].painter->paints();
}

// What somebody sees of a floor, if there was nothing before, and then whatever is finished around that.
void GroundWork::show(Floor& floor, GroundModel& model, bool softly) {
    if (!floor.is_shown && (model.paint || !floor.seen.any())) return;
    const GroundPainter::Lines from = floor.is_shown ? model.rows : floor.seen, rows = floor.painter->finished(from.top, from.bottom);
    if (!rows.any()) return;
    model.rows = rows;
    if (std::exchange(floor.is_shown, true)) return;
    model.paint = floor.paint;
    model.shown = softly ? 0.0f : 1.0f;
}

void GroundWork::send(Floor& floor) {
#if defined(__3DS__)
    return;  // RoomPicture uses the original pixels directly.
#endif
    const GroundPainter& painter = *floor.painter;
    const auto [first, last] = painter.fresh();
    if (last <= first) return;
    const GroundSkin& skin = painter.skin();
    const Pixels& picture = painter.picture();
    if (!floor.paint) {
        floor.paint = graphics_.add_empty_texture(picture.width, picture.height, false);
        floor.texture = graphics_.add_empty_texture(skin.width, skin.height, !full_);
    }
    const int fine = skin.width / picture.width;
    graphics_.fill_texture(floor.texture, first * fine, (last - first) * fine, skin.row(first * fine));
    send_lines(graphics_, floor.paint, picture, first, last - first);
}

// In place of what was there until now. That looked nearly the same, so nothing has to come softly then.
void GroundWork::finish(Floor& floor, GroundModel& model, bool softly) {
    for (const int one : {floor.is_shown ? 0 : model.paint, model.texture}) {
        if (one) graphics_.remove_texture(one);
    }
    if (!floor.is_shown) model.shown = softly && !model.paint ? 0.0f : 1.0f;
    model.paint = std::exchange(floor.paint, 0);
    model.texture = std::exchange(floor.texture, 0);
    model.rows = {0, floor.painter->ground().height()};
#if defined(__3DS__)
    model.banded_picture = floor.painter->take_banded_picture();
    model.picture = {};
    model.skin = floor.painter->take_skin();
    model.sum = sum_of(model.banded_picture);
#else
    model.picture = floor.painter->take_picture();
    model.skin = floor.painter->take_skin();
    model.sum = sum_of(model.picture);
#endif
    model.dust = floor.painter->dust();
    model.dusty = floor.painter->dusty();
    floor = {};
}

}  // namespace beyond
