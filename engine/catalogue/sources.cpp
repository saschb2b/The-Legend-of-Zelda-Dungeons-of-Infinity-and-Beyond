#include "catalogue/sources.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include "core/archive.h"
#include "data/additions.h"
#include "draw/tiles.h"
#include "system/real_files.h"
#include "view/cells.h"
#include "view/chest.h"
#include "view/pot_paint.h"
#include "view/read.h"
#include "view/sculptures.h"
#include "view/model_files.h"
#include "view/sheet.h"
#include "view/tile_pictures.h"
#include "view/wall_beams.h"
#include "view/wall_stones.h"

namespace beyond {

namespace {

Pixels empty(int width, int height) { return {width, height, std::vector<uint8_t>(static_cast<size_t>(width) * static_cast<size_t>(height) * 4)}; }

// Copies a part of a picture, turned as the bits of a tile say, which has to be a square if it goes around. What lies beside either of them is left out, and
// where it is empty, one still sees what was there.
void copy(const Pixels& from, int left, int top, int width, int height, Pixels& to, int to_left, int to_top, uint32_t turned = 0) {
    const auto at = [](const Pixels& picture, int x, int y) { return (static_cast<size_t>(y) * static_cast<size_t>(picture.width) + static_cast<size_t>(x)) * 4; };
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            const int across = turned & kTileTurned ? y : x, down = turned & kTileTurned ? width - 1 - x : y;
            const int from_x = left + (turned & kTileMirrored ? width - 1 - across : across), from_y = top + (turned & kTileFlipped ? height - 1 - down : down), to_x = to_left + x, to_y = to_top + y;
            if (from_x < 0 || from_y < 0 || from_x >= from.width || from_y >= from.height || to_x < 0 || to_y < 0 || to_x >= to.width || to_y >= to.height) continue;
            const uint8_t* const pixel = &from.rgba[at(from, from_x, from_y)];
            if (pixel[3]) memcpy(&to.rgba[at(to, to_x, to_y)], pixel, 4);
        }
    }
}

// All pots of a floor, as they lie together on their texture (PotPictures)
Pixels paint_pots(int floor) {
    const PotPaint paint(floor, true);
    const int wide = paint.wide() * PotPaint::kColumns, tall = paint.tall() * PotPaint::kRows;
    std::vector<uint32_t> colours(static_cast<size_t>(wide * tall)), skin(colours.size());
    for (int number = 0; number < PotKind::kKinds; number++) {
        const size_t at = static_cast<size_t>(number / PotPaint::kColumns * paint.tall() * wide + number % PotPaint::kColumns * paint.wide());
        paint.paint(number, &colours[at], &skin[at], wide);
    }
    Pixels page = empty(wide, tall);
    std::memcpy(page.rgba.data(), colours.data(), page.rgba.size());
    return page;
}

// Makes it as large as the game stretches it: its borders stay as they are (Game::NineSlice).
Pixels stretched(const Pixels& from, const Game::NineSlice& slice, int wide, int tall) {
    const auto place = [&](int at, int size, int wanted, int first, int last) {
        const int inner = size - first - last, shown = wanted - first - last;
        if (at < first || inner <= 0 || shown <= 0) return std::min(at, size - 1);
        if (at >= wanted - last) return size - (wanted - at);
        constexpr int kMiddle = 4, kRepeats = 1;
        return first + (slice.modes[kMiddle] == kRepeats ? (at - first) % inner : (at - first) * inner / shown);
    };
    Pixels to = empty(wide, tall);
    for (int y = 0; y < tall; y++) {
        for (int x = 0; x < wide; x++) copy(from, place(x, from.width, wide, slice.left, slice.right), place(y, from.height, tall, slice.top, slice.bottom), 1, 1, to, x, y);
    }
    return to;
}

}  // namespace

bool Sources::open(const std::string& game_file, const std::string& pack_file, std::string& error) {
    std::vector<uint8_t> file, pack;
    if (!read_file(game_file, file) || !read_file(pack_file, pack)) return error = "cannot read " + game_file + " and " + pack_file, false;
    if (!load_game(std::move(file), game_, error) || !add_additions(std::move(pack), game_, error)) return false;
    Archive files;
    if (!files.open({game_.pack.data(), game_.pack.size()}, error)) return false;
    Sculpture::load([&](const std::string& path, std::vector<uint8_t>& to) {
        const ArchiveEntry* const entry = files.find(path);
        return entry && files.read(*entry, to, error);
    });
    ModelFiles::start([this](const std::string& path, std::vector<uint8_t>& to) {
        Archive models;
        std::string why;
        if (!models.open({game_.pack.data(), game_.pack.size()}, why)) return false;
        const auto* entry = models.find(path);
        return entry && models.read(*entry, to, why);
    });
    painted_ = paint_chests();
    const auto set = std::find_if(game_.tilesets.begin(), game_.tilesets.end(), [](const Game::Tileset& one) { return one.tiles == Sheet::kColumns * Sheet::kRows && one.tile_width == kTile; });
    if (set == game_.tilesets.end() || set->picture < 0) return error = "the game has no sheet of tiles as large as ours", false;
    sheet_ = empty(Sheet::kColumns * kTile, Sheet::kRows * kTile);
    const Game::TextureItem& item = game_.texture_items[static_cast<size_t>(set->picture)];
    const Pixels& from = page(item.page);
    const int wide = kTile + 2 * set->border_x, high = kTile + 2 * set->border_y;
    for (int tile = 0; tile < set->tiles; tile++) {
        copy(from, item.source_x - item.target_x + tile % set->columns * wide + set->border_x, item.source_y - item.target_y + tile / set->columns * high + set->border_y, kTile, kTile, sheet_,
             tile % Sheet::kColumns * kTile, tile / Sheet::kColumns * kTile);
    }
    return true;
}

Pixels Sources::paints(const GameDrawing& drawing) {
    if (drawing.kind == GameDrawing::kPainted) return painted_;
    if (drawing.kind == GameDrawing::kPots) return paint_pots(drawing.frame);
    Pixels shown = picture(drawing);
    if (drawing.stones < 0) return shown;
    Pixels stones = paint_wall_stones(drawing.stones, 0);
    if (!stones.width) {
        GameDrawing tops;
        tops.kind = GameDrawing::kTiles;
        tops.wide = WallStones::kWidth, tops.tall = WallStones::kHeight;
        tops.tiles.assign(static_cast<size_t>(tops.wide / kTile * (tops.tall / kTile)), drawing.ceiling);
        stones = picture(tops);
    }
    if (drawing.beam) {
        TilePictures tiles;
        tiles.read(sheet_, Sheet::kColumns);
        paint_beam(tiles, static_cast<uint32_t>(drawing.beam), stones);
    }
    Pixels all = empty(std::max(shown.width, stones.width), shown.height + stones.height);
    copy(shown, 0, 0, shown.width, shown.height, all, 0, 0);
    copy(stones, 0, 0, stones.width, stones.height, all, 0, shown.height);
    return all;
}

const Pixels& Sources::page(int number) {
    const auto [found, is_new] = pages_.try_emplace(number);
    if (is_new) read_page(game_.textures[static_cast<size_t>(number)], found->second);
    return found->second;
}

Pixels Sources::sprite(int number, int frame) {
    if (number < 0) return {};
    const Game::Sprite& sprite = game_.sprites[static_cast<size_t>(number)];
    const Game::TextureItem& item = game_.texture_items[static_cast<size_t>(sprite.pictures[static_cast<size_t>(frame) % sprite.pictures.size()])];
    Pixels picture = empty(sprite.width, sprite.height);
    copy(page(item.page), item.source_x, item.source_y, item.source_width, item.source_height, picture, item.target_x, item.target_y);
    return picture;
}

Pixels Sources::picture(const GameDrawing& drawing) {
    switch (drawing.kind) {
        case GameDrawing::kTiles: {
            Pixels picture = empty(drawing.wide, drawing.tall);
            const int columns = drawing.wide / kTile;
            for (const std::vector<int>* const layer : {&drawing.tiles, &drawing.over}) {
                for (int at = 0; at < static_cast<int>(layer->size()); at++) {
                    const uint32_t tile = static_cast<uint32_t>((*layer)[static_cast<size_t>(at)]);
                    const int number = static_cast<int>(tile & kTileNumber);
                    if (number) copy(sheet_, number % Sheet::kColumns * kTile, number / Sheet::kColumns * kTile, kTile, kTile, picture, at % columns * kTile, at / columns * kTile, tile);
                }
            }
            return picture;
        }
        case GameDrawing::kPots:
        case GameDrawing::kObject: {
            const int object = find_object(game_, drawing.name);
            return object < 0 ? Pixels() : sprite(game_.objects[static_cast<size_t>(object)].sprite, drawing.kind == GameDrawing::kPots ? 0 : drawing.frame);
        }
        case GameDrawing::kSprite:
        case GameDrawing::kPainted: {
            const int number = find_sprite(game_, drawing.name);
            Pixels whole = sprite(number, drawing.frame);
            const bool is_other = whole.width && drawing.wide && (whole.width != drawing.wide || whole.height != drawing.tall);
            return is_other ? stretched(whole, game_.sprites[static_cast<size_t>(number)].nine_slice, drawing.wide, drawing.tall) : whole;
        }
        default: return {};
    }
}

}  // namespace beyond
