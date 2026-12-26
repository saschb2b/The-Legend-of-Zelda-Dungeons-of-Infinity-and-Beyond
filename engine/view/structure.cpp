#include "view/structure.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/shade_maps.h"
#include "view/shader_tools.h"
#include "view/skin_texture.h"

namespace beyond {

namespace {

int add_square(Graphics& graphics, bool is_small) {
    constexpr int kFine = 4;  // with a power of two it can be repeated everywhere
    std::vector<uint32_t> texels;
    for (int i = 0; i < kFine * kFine; i++) texels.push_back(SkinPainter::square(i % kFine, i / kFine, kFine));
    return add_skin(graphics, kFine, kFine, texels, is_small);
}

constexpr uint32_t kEveryPlace = (1u << Atlas::kPlaces) - 1;  // all flat pictures

template <typename One>
bool has(const std::vector<One>& all, const One& one) { return std::find(all.begin(), all.end(), one) != all.end(); }

}  // namespace

void Structure::open(Quality quality, const Atlas& atlas) {
    const bool full = is_full(quality);
    height_ = std::max(static_cast<int>(Atlas::kCells), atlas.is_tall() ? atlas.high : 0);
    is_small_ = !full;
    has_shade_ = quality == Quality::kSmallest;
    fine_ = full ? SkinPainter::kBestFine : SkinPainter::kLightFine;
    skins_.open(fine_, is_small_);
    bodies_.open(fine_, is_small_);
    pieces_.open(full);
    const auto add = [&](int height) { return is_small_ ? graphics_.add_small_surface(Atlas::kCanvasWidth * fine_, height * fine_) : graphics_.add_surface(Atlas::kCanvasWidth * fine_, height * fine_); };
    canvas_ = add(height_);
    things_ = add(Atlas::kCellsHeight);
    square_ = add_square(graphics_, is_small_);
}

Area Structure::area_of(const Atlas& atlas, Atlas::Place place) {
    Area area = atlas.area(place);
    if (area.y >= Atlas::kCanvasHeight) area.y -= Atlas::kCanvasHeight;
    return area;
}

void Structure::close() {
    for (int* const canvas : {&canvas_, &things_, &square_}) {
        if (*canvas) graphics_.remove_texture(*canvas);
        *canvas = 0;
    }
    skins_.close();
    bodies_.close();
    pieces_.close();
    left_.clear();
}

bool Structure::prepare(const Atlas& atlas) {
    if (!canvas_ || !rooms_.tile_set()) return false;
    if (!atlas.is_tall() && pieces_.prepare()) return true;  // The title's floor has none of them.
    return skins_.prepare({atlas.x, atlas.y, atlas.x + Atlas::kWidth, atlas.y + static_cast<float>(atlas.high)});
}

void Structure::leave(Atlas::Place place, const Rectangle& part, uint8_t kind) {
    if (part.right <= part.left || part.bottom <= part.top) return;
    while (kind && pieces_.prepare()) {}
    left_.push_back({place, {std::floor(part.left), std::floor(part.top), std::ceil(part.right), std::ceil(part.bottom)}, kind});
}

void Structure::lay(Atlas::Place place, const FloorPiece& piece) {
    pieces_.lay(piece);
    if (style_of(piece.kind).moves) moved_ = piece.phase;
    left_.push_back({place, piece.part, piece.kind});
}

float Structure::begin_at(float now, float last, Slack slack) {
    constexpr float kJump = 48;
    const float way = now - last, quarter = (slack.before + slack.after) / 4;
    if (way == 0 || std::fabs(way) > kJump) return now;
    return now + (way > 0 ? slack.after - quarter : quarter - slack.before);
}

void Structure::draw(const Frame& frame, const Roofs& roofs) {
    const Atlas& atlas = frame.atlas;
    if (atlas.fine > 1) return draw_fine(frame);
    bodies_.draw(things_);
    const bool is_low = frame.camera.is_low();
    const Slack aside = is_low ? kSlackLow : kSlackAcross, down = is_low ? kSlackLow : kSlackDown;
    const auto is_past = [](float begins, float now, Slack slack) { return begins < now - slack.before || begins > now + slack.after; };
    const bool is_far = is_fine_ || graphics_.is_blank(canvas_) || is_past(known_.x, atlas.x, aside) || is_past(known_.y, atlas.y, down);
    const float left = is_far ? begin_at(atlas.x, x_, aside) : known_.x, top = is_far ? begin_at(atlas.y, y_, down) : known_.y;
    const float right = left + Atlas::kWidth, bottom = top + static_cast<float>(atlas.high);
    x_ = atlas.x;
    y_ = atlas.y;
    // A room that comes into the picture may still lie far away, before the camera jumps there, and one that is gone does not matter any more.
    const auto is_beside = [&](const auto& place) {
        return place.right < left - kBeside || place.left > right + kBeside || place.bottom < top - kBeside || place.top > bottom + kBeside;
    };
    shown_.clear();
    is_bare_ = true;
    rooms_.each([&](const RoomModel& room) {
        if (is_beside(room)) return;
        const bool has_lower = room.ground[0].has_skin(), has_upper = room.ground[1].has_skin();
        // The tiles that show nothing else belong to the model.
        const uint64_t floors = static_cast<uint64_t>(room.serial) + (has_lower ? room.ground[0].sum : 0) + (has_upper ? room.ground[1].sum * 3 : 0);
        const uint32_t skin = skins_.number_of(room);
        shown_.push_back({room.floor, room.index, skin, skins_.places_of(room), floors, roofs.place_of(room).x, room.rampart != 0, skin && has_shade_ ? shade_of(frame, room) : 0});
        // A light quality waits for the skin: a canvas full of squares would be too much for the few pictures until then.
        if (skin || (!is_small_ && (has_lower || has_upper))) is_bare_ = false;
    });
    left_.erase(std::remove_if(left_.begin(), left_.end(), [&](const Left& one) { return is_beside(one.part); }), left_.end());
    if (is_bare_) return;
    // Mostly only one room has got more of its skin, or something lies in another place. Then that part is enough. Rooms that are gone may stay
    // on the canvas, where nobody sees them.
    constexpr size_t kMostParts = 12;
    const Known before = std::exchange(known_, {left, top, shown_, left_});
    std::vector<const Left*> moved;
    if (!is_far && !(left_ == before.left)) {
        for (const Left& one : left_) if (!has(before.left, one)) moved.push_back(&one);
        for (const Left& one : before.left) if (!has(left_, one)) moved.push_back(&one);
    }
    const bool is_other = is_far || moved.size() > kMostParts;
    const auto is_known = [&](const Shown& room) { return !is_other && has(before.skins, room); };
    if (!is_other && moved.empty() && std::all_of(shown_.begin(), shown_.end(), is_known)) return;
    is_fine_ = false;

    graphics_.set_target(canvas_);
    graphics_.set_blending(false);
    if (is_other) paint(frame, kEveryPlace, {left, top, right, bottom});
    else for (const Left* const one : moved) paint(frame, one->place, one->part);
    size_t at = 0;
    rooms_.each([&](const RoomModel& room) {
        if (is_beside(room)) return;
        const Shown& now = shown_[at++];
        if (is_known(now)) return;
        if (!is_other) {
            const auto was = std::find_if(before.skins.begin(), before.skins.end(), [&](const Shown& one) { return one.is_of(now); });
            paint(frame, was == before.skins.end() ? kEveryPlace : now.changed_since(*was),
                  {static_cast<float>(room.left), static_cast<float>(room.top), static_cast<float>(room.right), static_cast<float>(room.bottom)});
        }
        const auto draw_part = [&](float x, float y, int width, int height, RoomPicture::Part part) {
            graphics_.set_view(0, 0, static_cast<float>(width), static_cast<float>(height),
                               {static_cast<int>(x) * fine_, static_cast<int>(y) * fine_, width * fine_, height * fine_});
            graphics_.clear(is_small_ ? kSmallLevel : SkinPainter::kLevel);
            if (!skins_.draw(room, part)) skins_.leave({0, 0, static_cast<float>(width), static_cast<float>(height)});
        };
        const Roofs::Place roof = roofs.place_of(room);
        if (roof.x >= 0) draw_part(roof.x - WallStones::kMargin, roof.y - WallStones::kMargin, WallStones::kWidth, WallStones::kHeight, RoomPicture::kStones);
        if (room.rampart) draw_part(Atlas::kRampart, Atlas::kRoofsTop, RampartStones::kWidth, RampartStones::kHeight, RoomPicture::kRampart);
    });
    graphics_.set_blending(true);
    graphics_.reset_target();
}

// This part of the room anew, on one of the flat pictures or on some of them
void Structure::paint(const Frame& frame, Atlas::Place place, const Rectangle& there) {
    if (leaves_out(frame.atlas, place)) return;
    const Area area = area_of(frame.atlas, place);
    const Rectangle part{std::max(there.left, known_.x), std::max(there.top, known_.y), std::min(there.right, known_.x + Atlas::kWidth),
                         std::min(there.bottom, known_.y + static_cast<float>(area.height))};
    const int width = static_cast<int>(part.right - part.left) * fine_, height = static_cast<int>(part.bottom - part.top) * fine_;
    if (width <= 0 || height <= 0) return;
    graphics_.set_view(part.left, part.top, part.right - part.left, part.bottom - part.top,
                       {(area.x + static_cast<int>(part.left - known_.x)) * fine_, (area.y + static_cast<int>(part.top - known_.y)) * fine_, width, height});
    graphics_.clear(is_small_ ? kSmallLevel : SkinPainter::kLevel);
    skins_.draw(place, part);
    for (const Left& one : left_) {
        if (one.place == place && (!one.piece || !pieces_.draw_skin(one.piece, one.part))) skins_.leave(one.part);
    }
    if (has_shade_ && (place == Atlas::kLower || place == Atlas::kUpper)) darken(frame, place == Atlas::kUpper);
}

void Structure::paint(const Frame& frame, uint32_t places, const Rectangle& part) {
    for (int place = 0; place < Atlas::kPlaces; place++) {
        if (places >> place & 1) paint(frame, static_cast<Atlas::Place>(place), part);
    }
}

// Another number for every state of it: a room that gets lit changes in a few steps.
uint32_t Structure::shade_of(const Frame& frame, const RoomModel& room) const {
    constexpr float kLevels = 20;
    const uint32_t number = static_cast<uint32_t>(frame.shades.number_of(room));
    return number ? number << 5 | (1 + static_cast<uint32_t>(std::lround(frame.lighting.room(room.index).darker * kLevels))) : 0;
}

bool Structure::keeps_shade(const RoomModel& room) const {
    return !is_bare_ && std::any_of(known_.skins.begin(), known_.skins.end(), [&](const Shown& one) { return one.floor == room.floor && one.index == room.index && one.shade; });
}

void Structure::darken(const Frame& frame, bool upper) {
    graphics_.set_blending(true);
    graphics_.set_blend_factors(9, 1, 9, 1);
    graphics_.set_filter(true);
    graphics_.set_shader(shaders_[ShaderSet::kStillOnSkin]);
    rooms_.each([&](const RoomModel& room) {
        const int texture = keeps_shade(room) ? frame.shades.texture(room, upper) : 0;
        if (!texture) return;
        beyond::put(graphics_, "Darker", frame.lighting.room(room.index).darker);
        put_picture(graphics_, texture, {static_cast<float>(room.left), static_cast<float>(room.top), static_cast<float>(room.right), static_cast<float>(room.bottom)});
    });
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.set_blend_factors(5, 6, 2, 6);
    graphics_.set_blending(false);
}

void Structure::draw_fine(const Frame& frame) {
    is_fine_ = true;
    is_bare_ = false;
    known_ = {frame.atlas.x, frame.atlas.y, {}, {}};
    graphics_.set_target(canvas_);
    graphics_.clear(is_small_ ? kSmallLevel : SkinPainter::kLevel);
    if (is_small_) {
        graphics_.reset_target();
        return;
    }
    graphics_.set_blending(false);
    graphics_.set_view(0, 0, Atlas::kCanvasWidth, static_cast<float>(height_), {0, 0, Atlas::kCanvasWidth * fine_, height_ * fine_});
    graphics_.set_shader(shaders_[ShaderSet::kFineSkin]);
    constexpr float kAcross = 1.0f / Atlas::kCanvasWidth, kDown = 1.0f / Atlas::kCanvasHeight;  // nobody shows a tall floor like that
    for (const Atlas::Place place : {Atlas::kLower, Atlas::kUpper, Atlas::kHigher, Atlas::kRoof, Atlas::kScenery, Atlas::kOverhead}) {
        const Area area = frame.atlas.area(place);
        const Rectangle to{static_cast<float>(area.x), static_cast<float>(area.y), static_cast<float>(area.x + area.width), static_cast<float>(area.y + area.height)};
        const Rectangle from{to.left * kAcross, to.top * kDown, to.right * kAcross, to.bottom * kDown};
        beyond::put(graphics_, "Canvas", {kAcross, kDown});
        beyond::put(graphics_, "Part", {from.left + 0.5f * kAcross, from.top + 0.5f * kDown, from.right - 0.5f * kAcross, from.bottom - 0.5f * kDown});
        put_part(graphics_, frame.flat, to, from);
    }
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.reset_target();
}

void Structure::put(const Atlas& atlas, Atlas::Place place) const {
    if (is_bare_) {
        put_texture(graphics_, "Structure", square_, Graphics::kFiltered | Graphics::kRepeated);
        beyond::put(graphics_, "OnSkin", {0, 0, 1, 1});
        return;
    }
    const Area there = atlas.area(place), here = area_of(atlas, place);
    put_texture(graphics_, "Structure", canvas_, Graphics::kFiltered);
    beyond::put(graphics_, "OnSkin", {atlas.x - known_.x, atlas.y - known_.y + static_cast<float>(here.y - there.y), 1.0f / Atlas::kCanvasWidth, 1.0f / static_cast<float>(std::max(height_, 1))});
    beyond::put(graphics_, "Moved", moved_);
}

void Structure::put_things() const {
    put_texture(graphics_, "Structure", things_, Graphics::kFiltered);
    beyond::put(graphics_, "OnSkin", {0, -Atlas::kCells, 1.0f / Atlas::kCanvasWidth, 1.0f / Atlas::kCellsHeight});
    beyond::put(graphics_, "Moved", moved_);
}

}  // namespace beyond
