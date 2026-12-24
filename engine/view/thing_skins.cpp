#include "view/thing_skins.h"

#include <algorithm>
#include <cstring>
#include <utility>

#include "view/shader_tools.h"
#include "view/skin_texture.h"

namespace beyond {

namespace {

constexpr int kWidth = Atlas::kCanvasWidth, kHeight = Atlas::kCellsHeight;
constexpr size_t kMostLooks = 200;  // those of rooms that are far behind are not needed any more
constexpr int kBright = 240;        // the brightest part of a picture, however dark the room is in which it is seen first

Rectangle place_on(const Area& cell) {
    const float left = static_cast<float>(cell.x), top = static_cast<float>(cell.y - Atlas::kCells);
    return {left, top, left + static_cast<float>(cell.width), top + static_cast<float>(cell.height)};
}

// What is seen best in the dark is as bright afterwards as by day, or else nobody finds the lines there.
void brighten(std::vector<uint32_t>& picture) {
    uint32_t most = 1;
    for (const uint32_t pixel : picture) most = std::max({most, pixel & 255, pixel >> 8 & 255, pixel >> 16 & 255});
    if (most >= kBright) return;
    for (uint32_t& pixel : picture) pixel = (pixel & 0xff000000) | (pixel & 255) * kBright / most | (pixel >> 8 & 255) * kBright / most << 8 | (pixel >> 16 & 255) * kBright / most << 16;
}

}  // namespace

void ThingSkins::open(int fine, bool is_small) {
    close();
    is_small_ = is_small;
    painter_ = std::make_unique<SkinPainter>(fine, is_small);
    drawn_ = graphics_.add_surface(kWidth, kHeight);
    std::vector<uint32_t> cell(static_cast<size_t>(painter_->side() * painter_->side()));
    painter_->paint_squares(cell.data(), painter_->side());
    squares_ = add_skin(graphics_, painter_->side(), painter_->side(), cell, is_small_);
    is_new_ = true;
}

void ThingSkins::close() {
    remove_looks();
    for (int* const texture : {&drawn_, &squares_}) {
        if (*texture) graphics_.remove_texture(*texture);
        *texture = 0;
    }
    painter_.reset();
    new_.clear();
}

void ThingSkins::remove_looks() {
    for (const Look& look : looks_) {
        graphics_.remove_texture(look.skin);
        if (look.ways) graphics_.remove_texture(look.ways);
    }
    looks_.clear();
    shown_.clear();
    is_new_ = true;
}

void ThingSkins::lay(std::vector<Stand>& stands, SolidThings& bodies, const TiltedCamera& camera) {
    if (looks_.size() > kMostLooks) remove_looks();
    std::swap(new_, last_);
    new_.clear();
    const bool is_blank = graphics_.is_blank(drawn_);
    if (!is_blank) read_one(stands);
    graphics_.set_target(drawn_);
    if (is_blank) {
        graphics_.clear(0);
        kept_.forget();
    }
    bodies.lay(stands, camera, kept_);
    graphics_.reset_target();

    places_.clear();
    for (const Stand& stand : stands) {
        if (stand.cell.width == 0 || bodies.grows(stand)) continue;
        // All chests lie in the same place.
        const auto is_there = [&](const Place& place) { return place.cell.x == stand.cell.x && place.cell.y == stand.cell.y; };
        if (stand.chest >= 0 && std::any_of(places_.begin(), places_.end(), is_there)) continue;
        places_.push_back({stand.chest >= 0 ? kSmooth : look_of(stand), stand.cell});
    }

    graphics_.set_view(0, 0, kWidth, Atlas::kCanvasHeight, {0, 0, kWidth, Atlas::kCanvasHeight});
    graphics_.set_blending(false);
    for (const Place& place : places_) {
        const Rectangle on = place_on(place.cell), to{on.left, on.top + Atlas::kCells, on.right, on.bottom + Atlas::kCells};
        const Rectangle from{on.left / kWidth, on.top / kHeight, on.right / kWidth, on.bottom / kHeight};
        const int ways = place.look >= 0 ? looks_[static_cast<size_t>(place.look)].ways : 0;
        if (!ways) {
            put_part(graphics_, drawn_, to, from);
            continue;
        }
        graphics_.set_shader(shaders_[ShaderSet::kWithoutLines]);
        put_texture(graphics_, "Drawn", drawn_, 0);
        put(graphics_, "Part", {from.left, from.top, from.right - from.left, from.bottom - from.top});
        put(graphics_, "Pixel", {1.0f / kWidth, 1.0f / kHeight});
        put_part(graphics_, ways, to, {0, 0, 1, 1});
        graphics_.set_shader(-1);
    }
    graphics_.set_blending(true);
}

// In other colours it still has the same skin, but the first picture must show it as it is.
int ThingSkins::look_of(const Stand& stand) {
    const Graphics::Mark mark = graphics_.mark_of(stand.drawing, stand.left, stand.top);
    const auto found = std::find_if(looks_.begin(), looks_.end(), [&](const Look& look) { return look.mark == mark.sum && look.width == stand.cell.width && look.height == stand.cell.height; });
    if (found != looks_.end()) return static_cast<int>(found - looks_.begin());
    if (mark.plain) {
        new_.push_back({mark.sum, stand.cell, stand.type->matter});
        // The game has skulls among its pots.
        if (stand.form && stand.form->shape == ThingShape::kSkull) new_.back().matter = Matter::kBone;
    }
    return kSquares;
}

// Reads one that was there in the last picture and still is, before that is painted over. One that is there for a moment only is not read.
void ThingSkins::read_one(const std::vector<Stand>& stands) {
    for (const Unknown& unknown : last_) {
        const auto is_it = [&](const Stand& stand) { return stand.form && graphics_.mark_of(stand.drawing, stand.left, stand.top).sum == unknown.mark; };
        if (std::none_of(stands.begin(), stands.end(), is_it)) continue;
        read_look(unknown);
        return;
    }
}

void ThingSkins::read_look(const Unknown& unknown) {
    const Area& cell = unknown.cell;
    std::vector<uint32_t> pixels(static_cast<size_t>(cell.width * cell.height));
    graphics_.read_sent(drawn_, {cell.x, cell.y - Atlas::kCells, cell.width, cell.height}, reinterpret_cast<uint8_t*>(pixels.data()));

    Look look;
    look.mark = unknown.mark;
    look.width = cell.width;
    look.height = cell.height;
    look.columns = (cell.width + kTile - 1) / kTile;
    look.rows = (cell.height + kTile - 1) / kTile;
    // With a tile of nothing around it
    const int width = (look.columns + 2) * kTile, height = (look.rows + 2) * kTile;
    std::vector<uint32_t> picture(static_cast<size_t>(width * height));
    const auto place_of = [&](int x, int y) { return static_cast<size_t>((y + kTile) * width + x + kTile); };
    for (int y = 0; y < cell.height; y++) {
        for (int x = 0; x < cell.width; x++) {
            const uint32_t pixel = pixels[static_cast<size_t>(y * cell.width + x)];
            if (pixel >> 24 >= 128) picture[place_of(x, y)] = pixel | 0xff000000;
        }
    }
    brighten(picture);
    const std::vector<uint8_t> hands(picture.size(), unknown.matter);
    std::vector<uint8_t> lines;
    outlines_.take(picture, hands, width, lines);

    // Red and green: the way to the pixel that is shown, in steps of 32 from the middle
    std::vector<uint32_t> ways(pixels.size(), 0xff808080);
    bool has_lines = false;
    outlines_.each([&](size_t line, size_t owner) {
        const int x = static_cast<int>(line) % width, y = static_cast<int>(line) / width, over = static_cast<int>(owner) % width - x, down = static_cast<int>(owner) / width - y;
        ways[static_cast<size_t>((y - kTile) * cell.width + x - kTile)] = 0xff800000 | static_cast<uint32_t>(128 + over * 32) | static_cast<uint32_t>(128 + down * 32) << 8;
        has_lines = true;
    });
    if (has_lines) look.ways = add_skin(graphics_, cell.width, cell.height, ways, false);

    const int side = painter_->side(), across = look.columns * side;
    std::vector<uint32_t> skin(static_cast<size_t>(across * look.rows * side));
    SkinPainter::Patch patch;
    for (int at = 0; at < look.columns * look.rows; at++) {
        const int column = at % look.columns, row = at / look.columns;
        for (int i = 0; i < SkinPainter::kPixels; i++) {
            const size_t from = place_of(column * kTile + i % SkinPainter::kSide - SkinPainter::kAround, row * kTile + i / SkinPainter::kSide - SkinPainter::kAround);
            patch.colours[i] = picture[from];
            patch.hands[i] = hands[from];
            patch.lines[i] = lines[from];
        }
        painter_->paint(patch, column, row, &skin[static_cast<size_t>(row * side * across + column * side)], across);
    }
    look.skin = add_skin(graphics_, across, look.rows * side, skin, is_small_);
    looks_.push_back(look);
}

void ThingSkins::draw(int canvas) {
    if (!is_new_ && places_ == shown_ && !graphics_.is_blank(canvas)) return;
    graphics_.set_target(canvas);
    graphics_.clear(is_small_ ? kSmallLevel : SkinPainter::kLevel);
    graphics_.set_blending(false);
    graphics_.set_view(0, 0, kWidth, kHeight, {0, 0, kWidth * painter_->fine(), kHeight * painter_->fine()});
    for (const Place& place : places_) {
        const Rectangle on = place_on(place.cell);
        if (place.look == kSquares) {
            // A tile again and again
            for (float top = on.top; top < on.bottom; top += kTile) {
                for (float left = on.left; left < on.right; left += kTile) {
                    const float right = std::min(left + kTile, on.right), bottom = std::min(top + kTile, on.bottom);
                    put_part(graphics_, squares_, {left, top, right, bottom}, {0, 0, (right - left) / kTile, (bottom - top) / kTile});
                }
            }
        } else if (place.look >= 0) {
            const Look& look = looks_[static_cast<size_t>(place.look)];
            put_part(graphics_, look.skin, on, {0, 0, (on.right - on.left) / static_cast<float>(look.columns * kTile), (on.bottom - on.top) / static_cast<float>(look.rows * kTile)});
        }
    }
    graphics_.set_blending(true);
    graphics_.reset_target();
    shown_ = places_;
    is_new_ = false;
}

}  // namespace beyond
