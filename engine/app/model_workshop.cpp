#include "app/model_workshop.h"

#include <algorithm>
#include <utility>

#include "core/log.h"
#include "library/engine.h"
#include "script/struct.h"
#include "system/files.h"
#include "system/real_files.h"
#include "view/chest.h"
#include "view/read.h"
#include "view/sheet.h"

namespace beyond {

namespace {

using namespace ModelFiles;

bool extract(Files& files, const std::string& source, const std::string& path, std::string& error) {
    FileReader existing;
    if (existing.open(path)) return true;
    std::vector<uint8_t> file;
    if (!files.read(source, file)) return error = "Missing " + source, false;
    return write_file(path, {file.data(), file.size()}, error);
}

// The drawing is private. It goes beside the working copy, never into it.
Pixels drawing(const Game& game, ModelFiles::Name model) {
    int index = -1, width = 32, height = 32, x = 0, y = 0;
    struct Drawing {
        ModelFiles::Name name;
        int column, row, width, height;
    };
    constexpr Drawing kFurniture[] = {{kPegged, 62, 76, 32, 32}, {kWaved, 50, 76, 32, 32}, {kSlabTable, 54, 76, 32, 32},
                                      {kDarkTable, 58, 76, 32, 32}, {kRoundStool, 50, 88, 16, 16}, {kCrate, 48, 91, 16, 16},
                                      {kBlueBed, 50, 80, 32, 48}, {kOpenBed, 54, 80, 32, 48}, {kLowBed, 58, 80, 32, 40},
                                      {kWardrobe, 66, 85, 24, 40}, {kCabinet, 72, 85, 24, 40}, {kDrawers, 69, 85, 24, 40},
                                      {kLongDrawers, 58, 90, 32, 24}, {kShortDrawers, 68, 90, 16, 24}, {kTill, 52, 86, 16, 16},
                                      {kBookcase, 74, 81, 48, 32}, {kGlassCase, 58, 85, 32, 40}, {kJarShelf, 62, 80, 48, 40},
                                      {kJugShelf, 68, 81, 48, 32},
                                      {kRedBarrel, 74, 90, 16, 24}, {kOldBarrel, 76, 90, 16, 24}, {kLightBarrel, 78, 90, 16, 24},
                                      {kTrunkTable, 66, 76, 24, 32}, {kLaidTrunkTable, 69, 76, 24, 32}, {kSquareStool, 50, 86, 16, 16}};
    for (const Drawing& piece : kFurniture) {
        if (piece.name != model) continue;
        for (const auto& tiles : game.tilesets) {
            if (tiles.tiles != Sheet::kColumns * Sheet::kRows || tiles.tile_width != 8 || tiles.tile_height != 8) continue;
            index = tiles.picture;
            x = piece.column * 8;
            y = piece.row * 8;
            width = piece.width;
            height = piece.height;
            break;
        }
    }
    if (model < kPegged || model == kSign) {
        const auto* drawing = drawing_of(model);
        const int sprite = find_sprite(game, model == kSign ? "sStoreSign" : drawing ? drawing->sprite : kChestTable[model].sprite);
        if (sprite < 0) return {};
        const auto& picture = game.sprites[static_cast<size_t>(sprite)];
        if (picture.pictures.empty()) return {};
        index = picture.pictures[0];
        width = picture.width;
        height = picture.height;
    }
    if (index < 0 || static_cast<size_t>(index) >= game.texture_items.size() || width <= 0 || height <= 0 || width > 128 || height > 128) return {};
    const auto& item = game.texture_items[static_cast<size_t>(index)];
    Pixels page;
    if (item.page < 0 || static_cast<size_t>(item.page) >= game.textures.size() || !read_page(game.textures[static_cast<size_t>(item.page)], page)) return {};
    Pixels result{width, height, std::vector<uint8_t>(static_cast<size_t>(width * height * 4))};
    for (int j = 0; j < height; j++) {
        for (int i = 0; i < width; i++) {
            const int column = x + i - item.target_x, row = y + j - item.target_y;
            if (column < 0 || row < 0 || column >= item.source_width || row >= item.source_height) continue;
            const size_t at = (static_cast<size_t>(item.source_y + row) * static_cast<size_t>(page.width) + static_cast<size_t>(item.source_x + column)) * 4;
            if (at + 4 <= page.rgba.size()) std::copy_n(page.rgba.data() + at, 4, result.rgba.data() + (j * width + i) * 4);
        }
    }
    return result;
}

}  // namespace

bool ModelWorkshop::open(const Options& options, Files& files, const Game& game, std::string& error) {
    if (find_object(game, "oNovaStage") < 0) return error = "The model workshop needs the workshop build of the game.", false;
    const auto folder = options.workshop + "/";
    for (int i = 0; i < ModelFiles::kNames; i++) {
        const auto which = static_cast<ModelFiles::Name>(i);
        const auto file = path(which);
        const auto title = file.substr(file.rfind('/') + 1);
        if (options.model != title.substr(0, title.size() - 4) && "models/" + options.model + ".glb" != file) continue;
        name_ = which;
        title_ = title;
        path_ = folder + title_;
        if (!make_folder(options.workshop, error) || !extract(files, file, path_, error) ||
            !extract(files, "models/palette.json", folder + "palette.json", error)) return false;
        const auto picture = folder + title.substr(0, title.size() - 4) + ".png";
        FileReader existing;
        if (name_ != kPot && !existing.open(picture)) {
            const Pixels pixels = drawing(game, name_);
            if (pixels.width > 0) {
                const auto png = write_png(pixels);
                if (!write_file(picture, {png.data(), png.size()}, error)) return false;
            }
        }
        // Give these pieces the vacant place of the waved table in this preview only.
        if (which >= kStool && which <= kSquareStool) name_ = kWaved;
        // Keep the preview independent of the last adventure. Nothing in
        // this room should write a save that changes the next visit.
        files.seal(true);
        // A stage run can bring its own camera moves and shutter times.
        if (!files.exists("nova-stage.txt")) {
            const bool village = name_ >= kPegged, large = name_ == kLarge;
            const std::string room = name_ == kSpikes ? "7\n200 room 16" : (name_ == kTorch || name_ == kPot || name_ == kBlock) ? "1\n200 room 6" : large ? "10\n200 room 36" : name_ == kSign ? "6\n200 room 1" : village ? "6\n200 room 15" : "1\n200 room 7";
            const std::string position = name_ == kSpikes ? "beside oEnemy_MovingSpikeBlock 52 24" : large ? "beside oTreasureLarge 8 32" : name_ == kSign ? "near 104 212" :
                                         name_ == kBlock ? "near 128 256\n241 spawn oPushBlock -24 -20" :
                                         name_ == kPot ? "near 128 280\n241 spawn oPot -16 -18" : name_ == kTorch ? "beside oTorch 32 24" : name_ == kPegged ? "near 128 84" : name_ == kWaved ? "near 72 198" : "beside oItem_Treasure -8 34";
            files.set_stand_in("nova-stage.txt", "1 day 5 10\n1 bare\n1 safe\n2 play 0\n16 floor " + room +
                               (name_ == kSpikes ? "\n220 " : "\n204 clear\n240 ") + position + "\n242 face up\n");
        }
        if (which == kGolden || which == kGreen || which == kRed || which == kRibbon)
            sprite_ = find_sprite(game, kChestTable[which].sprite);
        original_ = get(which);
        // Keep the room on the same mesh as the inspection view even on a
        // machine that chooses low detail for the rest of the room.
        preview_detail(name_, fine_);
        read(line_);
        return true;
    }
    return error = "Choose a model such as everywhere/chest, village/pegged-table or village/shop-sign.", false;
}

bool ModelWorkshop::read(std::string& line) {
    FileReader file;
    if (!file.open(path_) || !file.size() || file.size() > kMaxBytes) {
        last_.clear();
        dirty_ = true;
        line = "Please save a GLB up to 4 MiB.";
        return false;
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(file.size()));
    if (!file.read(0, bytes.data(), bytes.size())) return false;
    if (bytes == last_) return false;
    last_ = std::move(bytes);
    dirty_ = true;
    if (!replace(name_, {last_.data(), last_.size()}, line)) {
        log_line("%s: %s", title_.c_str(), line.c_str());
        return false;
    }
    log_line("Workshop loaded %s with %zu triangles", title_.c_str(), get(name_).triangles());
    return true;
}

void ModelWorkshop::step(Engine& engine, Keyboard& keys, double now, int64_t frame) {
    active_ = frame >= 242;
    if (active_) for (int key : {37,39}) if (keys.pressed(key)) {
        angle_ += key == 37 ? -.261799388 : .261799388;
        keys.release(key);
        dirty_ = true;
    }
    auto& globals = engine.scripts.globals();
    // A designer works in Blender while watching this room. The normal
    // pause on switching windows would cover the model on every edit.
    globals.set("AltTabPause", 0);
    globals.set("AltTab", 0);
    if (sprite_ >= 0) globals.set("NovaWorkshopSprite", sprite_);
    if (keys.pressed(116)) globals.set("NovaWorkshopMove", (far_ = !far_) ? 1 : -1);
    if (keys.pressed(117)) globals.set("NovaCamera", (behind_ = !behind_) ? 1 : 0);
    if (keys.pressed(118)) {
        fine_ = !fine_;
        preview_detail(name_, fine_);
        engine.hd_view.reload_models();
        globals.set("NovaHDQuality", fine_ ? 3 : 1);
        dirty_ = true;
    }
    if (keys.pressed(119)) globals.set("NovaHourSet", (day_ = !day_) ? 12 : 21);
    if (now < next_) return;
    next_ = now + 1;
    if (read(line_)) engine.hd_view.reload_models();
    globals.set("NovaWorkshop", 1);
}

}  // namespace beyond
