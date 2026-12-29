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

template <typename One>
bool has(const std::vector<One>& all, const One& one) { return std::find(all.begin(), all.end(), one) != all.end(); }

int best_fine(Quality quality) { return is_full(quality) ? SkinPainter::kBestFine : SkinPainter::kLightFine; }

}  // namespace

Size Structure::size_for(Quality quality, const Atlas& atlas) {
    const int fine = best_fine(quality);
    const int below = atlas.is_around ? (Atlas::kPlaces + atlas.columns - 1) / atlas.columns : atlas.rows_below();
    const int rows = atlas.is_tall() ? std::max(static_cast<int>(Atlas::kCells), atlas.high) : top_of_stones(atlas) + WallStones::kHeight + below * atlas.part.height;
    return {atlas.canvas_width() * fine, rows * fine};
}

// For an eye that goes around the player the pictures may be so large that no canvas can have as many as there should be.
int Structure::fine_for(const Atlas& atlas) const {
    const Size size = size_for(quality_, atlas);
    const int best = best_fine(quality_), longest = std::max(size.width, size.height) / best;
    return atlas.is_around ? std::clamp(graphics_.largest_texture() / longest, 1, best) : best;
}

int Structure::add(int width, int height) const {
    return is_small_ ? graphics_.add_small_surface(width * fine_, height * fine_) : graphics_.add_surface(width * fine_, height * fine_);
}

void Structure::add_canvas(const Atlas& atlas) {
    const Size size = size_for(quality_, atlas);
    width_ = size.width / best_fine(quality_);
    height_ = size.height / best_fine(quality_);
    canvas_ = add(width_, height_);
}

void Structure::open(Quality quality, const Atlas& atlas) {
    const bool full = is_full(quality);
    quality_ = quality;
    is_small_ = !full;
    has_shade_ = quality == Quality::kSmallest;
    fine_ = fine_for(atlas);
    skins_.open(fine_, is_small_);
    bodies_.open(fine_, is_small_);
    pieces_.open(full);
    add_canvas(atlas);
    things_ = add(Atlas::kCanvasWidth, Atlas::kCellsHeight);
    square_ = add_square(graphics_, is_small_);
}

void Structure::resize(const Atlas& atlas) {
    if (fine_for(atlas) != fine_) {
        close();
        return open(quality_, atlas);
    }
    if (canvas_) graphics_.remove_texture(canvas_);
    add_canvas(atlas);
}

Area Structure::area_of(const Atlas& atlas, Atlas::Place place) {
    Area area = atlas.area(place);
    if (atlas.is_around) return {area.x, WallStones::kHeight + place / atlas.columns * area.height, area.width, area.height};
    if (area.y >= Atlas::kCanvasHeight) area.y -= Atlas::kCanvasHeight - (atlas.is_tall() ? 0 : Atlas::kCells);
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
    soot_.clear();
}

bool Structure::prepare(const Atlas& atlas) {
    if (!canvas_ || !rooms_.tile_set()) return false;
    if (!atlas.is_tall() && pieces_.prepare()) return true;  // The title's floor has none of them.
    return skins_.prepare({atlas.x, atlas.y, atlas.x + static_cast<float>(atlas.part.width), atlas.y + rows_of(atlas)});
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

void Structure::draw(const Frame& frame, const Roofs& roofs) {
    const Atlas& atlas = frame.atlas;
    const std::vector<Left> renewed = std::exchange(renewed_, {});
    has_painted_ = false;
    if (atlas.fine > 1) return draw_fine(frame);
    bodies_.draw(things_);
    const bool is_low = frame.camera.is_low();
    across_.go_to(atlas.x, is_low ? kSlackLow : kSlackAcross);
    down_.go_to(atlas.y, is_low ? kSlackLow : kSlackDown);
    pictures_++;
    // Whoever loses the context is in the middle of the game: then all of it has to be there again at once, however long that picture takes.
    const bool is_lost = !is_fine_ && graphics_.is_blank(canvas_) && std::any_of(std::begin(sheets_), std::end(sheets_), [](const Sheet& sheet) { return sheet.is_there; });
    if (is_fine_ || graphics_.is_blank(canvas_)) forget();
    // A room that comes into the picture may still lie far away, before the camera jumps there, and one that is gone does not matter any more.
    const float left = atlas.x - across_.slack.before - kBeside, right = atlas.x + static_cast<float>(atlas.part.width) + across_.slack.after + kBeside;
    const float top = atlas.y - down_.slack.before - kBeside, bottom = atlas.y + rows_of(atlas) + down_.slack.after + kBeside;
    const auto is_beside = [&](const auto& place) { return place.right < left || place.left > right || place.bottom < top || place.top > bottom; };
    shown_.clear();
    is_bare_ = true;
    rooms_.each([&](const RoomModel& room) {
        if (is_beside(room)) return;
        const bool has_lower = room.ground[0].has_skin(), has_upper = room.ground[1].has_skin();
        // The tiles that show nothing else belong to the model.
        const uint64_t floors = static_cast<uint64_t>(room.serial) + (has_lower ? room.ground[0].sum : 0) + (has_upper ? room.ground[1].sum * 3 : 0);
        const uint32_t skin = skins_.number_of(room);
        // During a slide the sheets move every few steps. Leave the shade on the smaller floor map (Shadows::draw_still).
        const bool bake = skin && has_shade_ && !rooms_.slides();
        shown_.push_back({room.floor, room.index, skin, skins_.places_of(room), floors, roofs.place_of(room).x, room.rampart != 0, bake ? shade_of(frame, room) : 0});
        // A light quality waits for the skin: a canvas full of squares would be too much for the few pictures until then.
        if (skin || (!is_small_ && (has_lower || has_upper))) is_bare_ = false;
    });
    left_.erase(std::remove_if(left_.begin(), left_.end(), [&](const Left& one) { return is_beside(one.part); }), left_.end());
    if (is_bare_) return;
    is_fine_ = false;

    const auto is_gone = [&](const Shown& one) { return std::none_of(shown_.begin(), shown_.end(), [&](const Shown& room) { return room.is_of(one); }); };
    const bool jumps = across_.jumps() || down_.jumps();
    int painted = paint_stones(atlas, roofs) ? 1 : 0;
    for (int i = 0; i < Atlas::kPlaces; i++) {
        const Atlas::Place place = static_cast<Atlas::Place>(i);
        Sheet& sheet = sheets_[i];
        sheet.rooms.erase(std::remove_if(sheet.rooms.begin(), sheet.rooms.end(), is_gone), sheet.rooms.end());
        if (leaves_out(atlas, place)) {
            sheet = {};
        } else if (is_nothing(place)) {
            if (!sheet.is_empty) paint_sheet(frame, place);  // which only clears it
            sheet.x = atlas.x, sheet.y = atlas.y;
        } else if (sheet.is_there && is_past(sheet)) {
            if (is_small_ && !jumps) paint_sheet(frame, place), painted++;
            else sheet.is_there = false;
        } else if (sheet.is_there) {
            paint_pieces(frame, place);
        }
    }
    // Something lies on a floor that is on its sheet already. That is always a small part.
    for (const Left& one : renewed) {
        if (sheets_[one.place].is_there) paint(frame, one.place, one.part);
    }
    // The best qualities paint all at once. The lighter ones paint one, and the stones of new rooms count as such.
    const int due = is_small_ ? count_due() : 0, most = is_small_ && !is_lost ? std::max(due, 1) : 2 * static_cast<int>(Atlas::kPlaces);
    for (; painted < most; painted++) {
        int next = due > 0 ? find_ending() : -1;
        if (next < 0) next = find_missing(atlas);
        if (next >= 0) {
            paint_sheet(frame, static_cast<Atlas::Place>(next));
        } else {
            next = find_changed();
            if (next < 0) break;
            paint_rooms(frame, static_cast<Atlas::Place>(next));
        }
    }
    has_painted_ = painted > 0;
    if (!std::exchange(is_entered_, false)) return;
    graphics_.set_blending(true);
    graphics_.reset_target();
}

void Structure::enter() {
    if (std::exchange(is_entered_, true)) return;
    graphics_.set_target(canvas_);
    graphics_.set_blending(false);
}

void Structure::forget() {
    for (Sheet& sheet : sheets_) sheet = {};
    stones_.clear();
}

// --- Which sheet comes next ------------------------------------------------------------------------------------------

bool Structure::is_nothing(Atlas::Place place) const {
    return std::none_of(shown_.begin(), shown_.end(), [&](const Shown& room) { return room.places >> place & 1; }) &&
        std::none_of(left_.begin(), left_.end(), [&](const Left& one) { return one.place == place; });
}

bool Structure::has_changed(Atlas::Place place, const Shown& room) const {
    const std::vector<Shown>& rooms = sheets_[place].rooms;
    const auto was = std::find_if(rooms.begin(), rooms.end(), [&](const Shown& one) { return one.is_of(room); });
    return was == rooms.end() || (room.changed_since(*was) >> place & 1);
}

int Structure::count_due() const {
    float ends[Atlas::kPlaces];
    int count = 0;
    for (const Sheet& sheet : sheets_) if (sheet.is_there && !sheet.is_empty) ends[count++] = lasts(sheet);
    return sheets_due(ends, count);
}

int Structure::find_ending() const {
    int next = -1;
    for (int i = 0; i < Atlas::kPlaces; i++) {
        const Sheet& sheet = sheets_[i];
        if (sheet.is_there && !sheet.is_empty && (next < 0 || lasts(sheet) < lasts(sheets_[next]))) next = i;
    }
    return next;
}

// The floors come first, which are most of the picture.
int Structure::find_missing(const Atlas& atlas) const {
    for (const Atlas::Place place : {Atlas::kUpper, Atlas::kLower, Atlas::kHigher, Atlas::kScenery, Atlas::kOverhead, Atlas::kRoof}) {
        if (!sheets_[place].is_there && !leaves_out(atlas, place)) return place;
    }
    return -1;
}

// Of those the one that was painted last before all others, or a room that gets lit would leave no time for the rest.
int Structure::find_changed() const {
    int next = -1;
    for (int i = 0; i < Atlas::kPlaces; i++) {
        if (!sheets_[i].is_there || (next >= 0 && sheets_[i].painted >= sheets_[next].painted)) continue;
        if (std::any_of(shown_.begin(), shown_.end(), [&](const Shown& room) { return has_changed(static_cast<Atlas::Place>(i), room); })) next = i;
    }
    return next;
}

// --- Painting --------------------------------------------------------------------------------------------------------

// Where one is painted in every picture, whoever turns round finds others that last. Otherwise all of them have to last for a part of the way back.
void Structure::paint_sheet(const Frame& frame, Atlas::Place place) {
    const auto back = [&](const SheetWay& way) { return is_small_ ? 2 : (way.slack.before + way.slack.after) / 4; };
    Sheet& sheet = sheets_[place];
    sheet = {true, is_nothing(place), across_.begin(back(across_)), down_.begin(back(down_)), shown_, {}, pictures_};
    for (const Left& one : left_) if (one.place == place) sheet.left.push_back(one);
    paint(frame, place, {sheet.x, sheet.y, sheet.x + static_cast<float>(frame.atlas.part.width), sheet.y + rows_of(frame.atlas)});
}

// What the game draws over the floors and walls since the last picture, or does no more. That cannot wait.
void Structure::paint_pieces(const Frame& frame, Atlas::Place place) {
    constexpr size_t kMostParts = 12;
    Sheet& sheet = sheets_[place];
    std::vector<Left> moved;
    for (const Left& one : left_) if (one.place == place && !has(sheet.left, one)) moved.push_back(one);
    for (const Left& one : sheet.left) if (!has(left_, one)) moved.push_back(one);
    if (moved.empty()) return;
    if (moved.size() > kMostParts) return paint_sheet(frame, place);
    sheet.left.clear();
    for (const Left& one : left_) if (one.place == place) sheet.left.push_back(one);
    sheet.is_empty = false;
    for (const Left& one : moved) paint(frame, place, one.part);
}

// Mostly only one room has got more of its skin. Rooms that are gone may stay on the canvas, where nobody sees them.
void Structure::paint_rooms(const Frame& frame, Atlas::Place place) {
    std::vector<Rectangle> parts;
    size_t at = 0;
    rooms_.each([&](const RoomModel& room) {
        if (at == shown_.size() || !shown_[at].is_of({room.floor, room.index})) return;
        if (has_changed(place, shown_[at++])) parts.push_back({static_cast<float>(room.left), static_cast<float>(room.top), static_cast<float>(room.right), static_cast<float>(room.bottom)});
    });
    Sheet& sheet = sheets_[place];
    sheet.rooms = shown_;
    sheet.painted = pictures_;
    sheet.is_empty = false;
    for (const Rectangle& part : parts) paint(frame, place, part);
}

// They lie beside the flat pictures and stay there wherever the camera goes.
bool Structure::paint_stones(const Atlas& atlas, const Roofs& roofs) {
    bool is_new = false;
    size_t at = 0;
    rooms_.each([&](const RoomModel& room) {
        if (at == shown_.size() || !shown_[at].is_of({room.floor, room.index})) return;
        const Shown& now = shown_[at++];
        const Roofs::Place roof = roofs.place_of(room);
        if ((roof.x < 0 && !room.rampart) || std::any_of(stones_.begin(), stones_.end(), [&](const Shown& one) { return one.has_stones_of(now); })) return;
        const auto draw_part = [&](float x, float y, int width, int height, RoomPicture::Part part) {
            enter();
            graphics_.set_view(0, 0, static_cast<float>(width), static_cast<float>(height),
                               {static_cast<int>(x) * fine_, static_cast<int>(y) * fine_, width * fine_, height * fine_});
            graphics_.clear(is_small_ ? kSmallLevel : SkinPainter::kLevel);
            if (!skins_.draw(room, part)) skins_.leave({0, 0, static_cast<float>(width), static_cast<float>(height)});
        };
        const float stones = static_cast<float>(top_of_stones(atlas));
        if (roof.x >= 0) draw_part(roof.x - WallStones::kMargin, roof.y - WallStones::kMargin - Atlas::kRoofsTop + stones, WallStones::kWidth, WallStones::kHeight, RoomPicture::kStones);
        if (room.rampart) draw_part(Atlas::kRampart, stones, RampartStones::kWidth, RampartStones::kHeight, RoomPicture::kRampart);
        is_new = true;
    });
    stones_ = shown_;
    return is_new;
}

// This part of the room anew, on its sheet
void Structure::paint(const Frame& frame, Atlas::Place place, const Rectangle& there) {
    const Sheet& sheet = sheets_[place];
    const Area area = area_of(frame.atlas, place);
    const Rectangle part{std::max(there.left, sheet.x), std::max(there.top, sheet.y), std::min(there.right, sheet.x + static_cast<float>(area.width)),
                         std::min(there.bottom, sheet.y + static_cast<float>(area.height))};
    const int width = static_cast<int>(part.right - part.left) * fine_, height = static_cast<int>(part.bottom - part.top) * fine_;
    if (width <= 0 || height <= 0) return;
    enter();
    graphics_.set_view(part.left, part.top, part.right - part.left, part.bottom - part.top,
                       {(area.x + static_cast<int>(part.left - sheet.x)) * fine_, (area.y + static_cast<int>(part.top - sheet.y)) * fine_, width, height});
    graphics_.clear(is_small_ ? kSmallLevel : SkinPainter::kLevel);
    skins_.draw(place, part);
    for (const Left& one : left_) {
        if (one.place == place && (!one.piece || !pieces_.draw_skin(one.piece, one.part))) skins_.leave(one.part);
    }
    if (place != Atlas::kLower && place != Atlas::kUpper) return;
    soot_.draw(part, place == Atlas::kUpper, is_small_);
    if (has_shade_) darken(frame, place == Atlas::kUpper);
}

// Another number for every state of it: a room that gets lit changes in a few steps.
uint32_t Structure::shade_of(const Frame& frame, const RoomModel& room) const {
    constexpr float kLevels = 20;
    const uint32_t number = static_cast<uint32_t>(frame.shades.number_of(room));
    return number ? number << 5 | (1 + static_cast<uint32_t>(std::lround(frame.lighting.room(room.index).darker * kLevels))) : 0;
}

bool Structure::keeps_shade(const RoomModel& room, bool upper) const {
    const Sheet& sheet = sheets_[upper ? Atlas::kUpper : Atlas::kLower];
    return !is_bare_ && sheet.is_there && std::any_of(sheet.rooms.begin(), sheet.rooms.end(), [&](const Shown& one) { return one.floor == room.floor && one.index == room.index && one.shade; });
}

void Structure::darken(const Frame& frame, bool upper) {
    graphics_.set_blending(true);
    graphics_.set_blend_factors(9, 1, 9, 1);
    graphics_.set_filter(true);
    graphics_.set_shader(shaders_[ShaderSet::kStillOnSkin]);
    rooms_.each([&](const RoomModel& room) {
        if (!keeps_shade(room, upper)) return;
        beyond::put(graphics_, "Darker", frame.lighting.room(room.index).darker);
        frame.shades.show_all(room, upper);
    });
    graphics_.set_shader(-1);
    graphics_.set_filter(false);
    graphics_.set_blend_factors(5, 6, 2, 6);
    graphics_.set_blending(false);
}

void Structure::draw_fine(const Frame& frame) {
    is_fine_ = true;
    is_bare_ = false;
    forget();
    for (Sheet& sheet : sheets_) sheet.is_there = true, sheet.x = frame.atlas.x, sheet.y = frame.atlas.y;
    graphics_.set_target(canvas_);
    graphics_.clear(is_small_ ? kSmallLevel : SkinPainter::kLevel);
    if (is_small_) {
        graphics_.reset_target();
        return;
    }
    graphics_.set_blending(false);
    graphics_.set_view(0, 0, static_cast<float>(width_), static_cast<float>(height_), {0, 0, width_ * fine_, height_ * fine_});
    graphics_.set_shader(shaders_[ShaderSet::kFineSkin]);
    const float across = 1.0f / static_cast<float>(width_), down = 1.0f / static_cast<float>(frame.atlas.canvas_height());  // nobody shows a tall floor like that
    for (const Atlas::Place place : {Atlas::kLower, Atlas::kUpper, Atlas::kHigher, Atlas::kRoof, Atlas::kScenery, Atlas::kOverhead}) {
        const auto rectangle = [](const Area& area) {
            return Rectangle{static_cast<float>(area.x), static_cast<float>(area.y), static_cast<float>(area.x + area.width), static_cast<float>(area.y + area.height)};
        };
        const Rectangle to = rectangle(area_of(frame.atlas, place)), flat = rectangle(frame.atlas.area(place));
        const Rectangle from{flat.left * across, flat.top * down, flat.right * across, flat.bottom * down};
        beyond::put(graphics_, "Canvas", {across, down});
        beyond::put(graphics_, "Part", {from.left + 0.5f * across, from.top + 0.5f * down, from.right - 0.5f * across, from.bottom - 0.5f * down});
        put_part(graphics_, frame.flat, to, from);
    }
    graphics_.set_shader(-1);
    graphics_.set_blending(true);
    graphics_.reset_target();
}

void Structure::put(const Atlas& atlas, Atlas::Place place) const {
    const Sheet& sheet = sheets_[place];
    // Without a player the game's own eye takes the place of the other, but the shaders are that one's.
    if (is_bare_ || !sheet.is_there || atlas.is_around != shaders_.is_around()) {
        put_texture(graphics_, "Structure", square_, Graphics::kFiltered | Graphics::kRepeated);
        beyond::put(graphics_, "OnSkin", {0, 0, 1, 1});
        return;
    }
    const Area there = atlas.area(place), here = area_of(atlas, place);
    put_texture(graphics_, "Structure", canvas_, Graphics::kFiltered);
    beyond::put(graphics_, "OnSkin", {atlas.x - sheet.x, atlas.y - sheet.y + static_cast<float>(here.y - there.y), 1.0f / static_cast<float>(std::max(width_, 1)), 1.0f / static_cast<float>(std::max(height_, 1))});
    beyond::put(graphics_, "Moved", moved_);
}

void Structure::put_things() const {
    put_texture(graphics_, "Structure", things_, Graphics::kFiltered);
    beyond::put(graphics_, "OnSkin", {0, -Atlas::kCells, 1.0f / Atlas::kCanvasWidth, 1.0f / Atlas::kCellsHeight});
    beyond::put(graphics_, "Moved", moved_);
}

}  // namespace beyond
