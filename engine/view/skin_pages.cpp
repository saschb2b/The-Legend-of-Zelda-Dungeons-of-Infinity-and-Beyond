#include "view/skin_pages.h"

#include <algorithm>
#include <cstring>

#include "view/skin_texture.h"

namespace beyond {

namespace {

constexpr int kAcross = 32, kOnPage = 16 * kAcross;       // cells side by side on a texture, and on all of it
constexpr int kCoversAcross = 64;                         // the same for what lies over the flat pictures
constexpr float kSorts = 0.02f, kFills = 0.3f, kCovers = 0.35f;  // thousandths of a millisecond for a cell, for every texel in a pixel of one, and for a tile

// The corners of a tile at a place in the room, with the picture of this number, of which `across` lie side by side in so many rows.
void add_tile(std::vector<Vertex>& to, double left, double top, int number, int across, int rows) {
    const float x = static_cast<float>(left), y = static_cast<float>(top), wide = 1 / static_cast<float>(across), high = 1 / static_cast<float>(rows);
    const float u = static_cast<float>(number % across) * wide, v = static_cast<float>(number / across) * high;
    to.push_back({x, y, 0xffffffff, u, v});
    to.push_back({x + kTile, y, 0xffffffff, u + wide, v});
    to.push_back({x + kTile, y + kTile, 0xffffffff, u + wide, v + high});
    to.push_back({x, y + kTile, 0xffffffff, u, v + high});
}

// Lays small pictures into a large one, side by side.
void put_cell(uint32_t* page, const uint32_t* from, int side, int number, int across) {
    for (int y = 0; y < side; y++) {
        std::memcpy(page + (number / across * side + y) * across * side + number % across * side, from + y * side, static_cast<size_t>(side) * sizeof(uint32_t));
    }
}

}  // namespace

bool SkinPages::make(Graphics& graphics, const RoomModel& room, const Reading (&readings)[kParts], const SkinStore& store) {
    switch (step_) {
        case kSort: sort_cells(readings, store); break;
        case kPages:
            add_page(graphics, room, readings, store);
            if (pages_.size() * kOnPage < used_.size()) return true;
            break;
        case kColours: fill(graphics, room, readings, &Reading::colours, colours_); break;
        default: fill(graphics, room, readings, &Reading::tones, tones_);
    }
    if (++step_ < kSteps) return true;
    used_ = {};
    places_ = {};
    return false;
}

float SkinPages::takes(const RoomModel& room, const SkinStore& store) const {
    const float fine = static_cast<float>(store.painter()->fine());
    if (step_ == kSort) return kSorts * static_cast<float>(store.count());
    if (step_ == kPages) return kFills * fine * fine * static_cast<float>(std::min(used_.size() - pages_.size() * kOnPage, size_t{kOnPage}));
    return kCovers * static_cast<float>(room.place.columns * room.place.rows);
}

void SkinPages::remove(Graphics& graphics, Overlay& overlay) {
    if (overlay.texture) graphics.remove_texture(overlay.texture);
    for (const int(&blocks)[RoomTiles::kMaps] : overlay.blocks) {
        for (const int block : blocks) {
            if (block) graphics.remove_block(block);
        }
    }
}

void SkinPages::remove(Graphics& graphics) {
    for (const Page& page : pages_) {
        graphics.remove_texture(page.texture);
        for (const int block : page.blocks) {
            if (block) graphics.remove_block(block);
        }
    }
    remove(graphics, colours_);
    remove(graphics, tones_);
    *this = {};
}

// Which ones it has, each of them once
void SkinPages::sort_cells(const Reading (&readings)[kParts], const SkinStore& store) {
    places_.assign(static_cast<size_t>(store.count()), kNothing);
    used_.clear();
    for (const Reading& reading : readings) {
        for (const int cell : reading.cells) {
            if (cell == kNothing) continue;
            const int shown = store.shown(cell);
            int& place = places_[static_cast<size_t>(shown)];
            if (place != kNothing) continue;
            place = static_cast<int>(used_.size());
            used_.push_back(shown);
        }
    }
}

void SkinPages::add_page(Graphics& graphics, const RoomModel& room, const Reading (&readings)[kParts], const SkinStore& store) {
    const int first = static_cast<int>(pages_.size()) * kOnPage, count = std::min(static_cast<int>(used_.size()) - first, kOnPage);
    const int side = store.painter()->side(), rows = std::max((count + kAcross - 1) / kAcross, 1);
    Page& page = pages_.emplace_back();
    std::vector<uint32_t> texels(static_cast<size_t>(kAcross * side * rows * side), SkinPainter::kLevel);
    for (int at = 0; at < count; at++) put_cell(texels.data(), store.texels(used_[static_cast<size_t>(first + at)]), side, at, kAcross);
    page.texture = add_skin(graphics, kAcross * side, rows * side, texels, store.is_small());
    bytes_ += texels.size() * (store.is_small() ? sizeof(uint16_t) : sizeof(uint32_t));

    std::vector<Vertex> corners;
    for (int part = 0; part < kParts; part++) {
        const std::vector<int>& cells = readings[part].cells;
        const int columns = RoomPicture::side_of(room, part).columns;
        const double left = part < Atlas::kPlaces ? room.left : 0, top = part < Atlas::kPlaces ? room.top : 0;
        corners.clear();
        for (int at = 0; at < static_cast<int>(cells.size()); at++) {
            const int cell = cells[static_cast<size_t>(at)];
            if (cell == kNothing) continue;
            const int place = places_[static_cast<size_t>(store.shown(cell))] - first;
            if (place >= 0 && place < count) add_tile(corners, left + at % columns * kTile, top + at / columns * kTile, place, kAcross, rows);
        }
        if (corners.empty()) continue;
        page.blocks[part] = graphics.add_block();
        graphics.fill_block(page.blocks[part], corners.data(), static_cast<int>(corners.size() / 4));
    }
}

void SkinPages::fill(Graphics& graphics, const RoomModel& room, const Reading (&readings)[kParts], Covers Reading::*which, Overlay& to) {
    constexpr int kPixels = static_cast<int>(Covers::kPixels);
    int count = 0;
    for (const Reading& reading : readings) count += static_cast<int>((reading.*which).pictures.size()) / kPixels;
    if (count == 0) return;
    const int rows = (count + kCoversAcross - 1) / kCoversAcross;
    std::vector<uint32_t> pixels(static_cast<size_t>(kCoversAcross * rows * kPixels));
    std::vector<Vertex> corners[RoomTiles::kMaps];
    int first = 0;  // of this place
    for (int place = 0; place < Atlas::kPlaces; place++) {
        const Covers& covers = readings[place].*which;
        for (const Cover& cover : covers.places) {
            add_tile(corners[cover.map], room.left + cover.column * kTile, room.top + cover.row * kTile, first + cover.number, kCoversAcross, rows);
        }
        const int own = static_cast<int>(covers.pictures.size()) / kPixels;
        for (int i = 0; i < own; i++) put_cell(pixels.data(), &covers.pictures[static_cast<size_t>(i * kPixels)], kTile, first + i, kCoversAcross);
        first += own;
        for (int map = 0; map < RoomTiles::kMaps; map++) {
            if (corners[map].empty()) continue;
            to.blocks[place][map] = graphics.add_block();
            graphics.fill_block(to.blocks[place][map], corners[map].data(), static_cast<int>(corners[map].size() / 4));
            corners[map].clear();
        }
    }
    Pixels page{kCoversAcross * kTile, rows * kTile, std::vector<uint8_t>(pixels.size() * sizeof pixels[0])};
    std::memcpy(page.rgba.data(), pixels.data(), page.rgba.size());
    to.texture = graphics.add_texture(page);
    bytes_ += page.rgba.size();
}

// --- Drawing ---------------------------------------------------------------------------------------------------------

bool SkinPages::has(int part) const {
    return std::any_of(pages_.begin(), pages_.end(), [&](const Page& page) { return page.blocks[part] != 0; });
}

void SkinPages::draw(Graphics& graphics, int part) const {
    for (const Page& page : pages_) {
        if (page.blocks[part]) graphics.draw_block(page.blocks[part], page.texture);
    }
}

void SkinPages::draw_over(Graphics& graphics, Atlas::Place place, int map) const {
    if (const int block = colours_.blocks[place][map]) graphics.draw_block(block, colours_.texture);
    const int block = tones_.blocks[place][map];
    if (!block) return;
    // What is one half there changes nothing.
    const int shader = graphics.shader();
    graphics.set_shader(-1);
    graphics.set_blend_factors(9, 3, 1, 2);
    graphics.draw_block(block, tones_.texture);
    graphics.set_blend_factors(5, 6, 2, 6);
    graphics.set_shader(shader);
}

}  // namespace beyond
