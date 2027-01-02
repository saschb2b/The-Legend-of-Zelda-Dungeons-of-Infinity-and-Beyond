// Puts our additions into the original game and looks whether everything is right.
//
//   test_data_additions REFERENCE OLD NEW    REFERENCE is the folder of docs/TESTS.md. The packs that tools/additions.py makes of
//                                            REFERENCE/additions and of game/ are OLD and NEW. tests/data_compare.py makes both,
//                                            calls this and then compares every value of NEW by itself
//   test_data_additions damage REFERENCE NEW ROUNDS   only the wrong packs, with more random changes. Build with
//                                            -DBEYOND_CHECKS=ON to notice wrong memory
#include "data/additions.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <string>

#include "core/archive.h"
#include "core/png.h"
#include "tests/archives.h"
#include "tests/files.h"

using namespace beyond;

namespace {

bool load(const std::string& path, const std::vector<uint8_t>& pack, Game& game, std::string& error) {
    return load_game(path, game, error) && (pack.empty() || add_additions(pack, game, error));
}

// The pixels of all pages, and pictures out of them.
class Pages {
public:
    explicit Pages(const Game& game) : game_(game), pages_(game.textures.size()) {
        for (size_t i = 0; i < pages_.size(); ++i) good = read_page(game.textures[i], pages_[i]) && good;
    }
    // The full picture, with what was cut off. Pixels that nobody can see are 0.
    Pixels picture(int number) const {
        const Game::TextureItem& item = game_.texture_items[static_cast<size_t>(number)];
        const Pixels& page = pages_[static_cast<size_t>(item.page)];
        Pixels picture{item.bound_width, item.bound_height, std::vector<uint8_t>(static_cast<size_t>(4 * item.bound_width * item.bound_height))};
        for (int y = 0; y < item.source_height; ++y) {
            for (int x = 0; x < item.source_width; ++x) {
                const uint8_t* from = page.rgba.data() + 4 * ((item.source_y + y) * page.width + item.source_x + x);
                if (from[3] != 0) memcpy(picture.rgba.data() + 4 * ((item.target_y + y) * picture.width + item.target_x + x), from, 4);
            }
        }
        return picture;
    }
    bool good = true;

private:
    const Game& game_;
    std::vector<Pixels> pages_;
};

// How many samples each channel of a sound has.
uint64_t samples(Bytes sound) {
    uint64_t count = 0;
    for (size_t at = 0; sound.has(at, 14); ++at) {
        if (memcmp(sound.data + at, "OggS", 4) == 0) count = static_cast<uint64_t>(sound.i64(at + 6));  // the last page says it
        if (at > 0 && memcmp(sound.data, "RIFF", 4) == 0 && memcmp(sound.data + at, "data", 4) == 0) return sound.u32(at + 4) / 2;
    }
    return count;
}

// --- The same game as the one that was changed on a PC -----------------------------------------------------------------------------

template <typename Entries>
bool same_names(const Entries& a, const Entries& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const auto& x, const auto& y) { return x.name == y.name; });
}

bool same_slices(const Game::Sprite& a, const Game::Sprite& b) {
    const bool sliced = a.has_nine_slice && a.nine_slice.enabled;
    if (sliced != (b.has_nine_slice && b.nine_slice.enabled)) return false;
    const Game::NineSlice &x = a.nine_slice, &y = b.nine_slice;
    return !sliced || (x.left == y.left && x.top == y.top && x.right == y.right && x.bottom == y.bottom && std::equal(x.modes, x.modes + 5, y.modes));
}

void compare_sprites(const Game& ours, const Game& theirs, Failures& failures) {
    const Pages our_pages(ours), their_pages(theirs);
    failures.check(our_pages.good && their_pages.good, "a page cannot be read");
    if (!failures.check(same_names(ours.sprites, theirs.sprites), "names of the sprites")) return;
    size_t pictures = 0, pixels = 0, wider = 0, masks = 0;
    for (size_t i = 0; i < ours.sprites.size(); ++i) {
        const Game::Sprite &a = ours.sprites[i], &b = theirs.sprites[i];
        const std::string name(a.name);
        failures.check(a.width == b.width && a.height == b.height, name + ": size");
        failures.check(a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom, name + ": box");
        failures.check(a.transparent == b.transparent && a.smooth == b.smooth && a.preload == b.preload && a.box_mode == b.box_mode, name + ": marks");
        failures.check(a.origin_x == b.origin_x && a.origin_y == b.origin_y && a.speed == b.speed && a.speed_kind == b.speed_kind, name + ": origin or speed");
        failures.check(same_slices(a, b), name + ": slices");
        failures.check(a.separate_masks == b.separate_masks, name + ": kind of masks");
        if (a.mask_count != b.mask_count || a.masks.size != b.masks.size || (a.masks.size > 0 && memcmp(a.masks.data, b.masks.data, a.masks.size) != 0)) {
            masks++;
            failures.check(a.separate_masks == 0, name + ": masks");  // otherwise nobody looks at them
        }
        if (!failures.check(a.pictures.size() == b.pictures.size(), name + ": number of pictures")) continue;
        for (size_t n = 0; n < a.pictures.size(); ++n) {
            const Pixels x = our_pages.picture(a.pictures[n]), y = their_pages.picture(b.pictures[n]);
            failures.check(x.width == y.width && x.rgba == y.rgba, name + ": picture " + std::to_string(n));
            pictures++;
            pixels += x.rgba.size() / 4;
            const Game::TextureItem &p = ours.texture_items[static_cast<size_t>(a.pictures[n])], &q = theirs.texture_items[static_cast<size_t>(b.pictures[n])];
            wider += p.target_x != q.target_x || p.target_y != q.target_y || p.target_width != q.target_width || p.target_height != q.target_height;
        }
    }
    printf("%zu sprites, %zu pictures and %zu pixels are the same. %zu sprites have other masks that nobody uses, %zu pictures are cut in another way\n",
           ours.sprites.size(), pictures, pixels, masks, wider);

    failures.check(same_names(ours.tilesets, theirs.tilesets) && same_names(ours.fonts, theirs.fonts), "names of tile sets and fonts");
    for (size_t i = 0; i < ours.tilesets.size(); ++i) {
        const Game::Tileset &a = ours.tilesets[i], &b = theirs.tilesets[i];
        failures.check(a.tiles == b.tiles && a.columns == b.columns && a.tile_ids == b.tile_ids && a.sprite == b.sprite, "a tile set");
        failures.check(our_pages.picture(a.picture).rgba == their_pages.picture(b.picture).rgba, "the picture of a tile set");
    }
    for (size_t i = 0; i < ours.fonts.size(); ++i) {
        const Game::Font &a = ours.fonts[i], &b = theirs.fonts[i];
        failures.check(a.glyphs.size() == b.glyphs.size() && our_pages.picture(a.picture).rgba == their_pages.picture(b.picture).rgba, "a font");
    }
}

void compare_rest(const Game& ours, const Game& theirs, Failures& failures) {
    failures.check(same_names(ours.shaders, theirs.shaders), "names of the shaders");
    std::string others;
    for (size_t i = 0; i < ours.shaders.size(); ++i) {
        const Game::Shader &a = ours.shaders[i], &b = theirs.shaders[i];
        const bool same = a.vertex == b.vertex && a.fragment == b.fragment;
        failures.check(a.kind == b.kind && (!same || a.attributes == b.attributes), std::string(a.name) + ": kind or attributes");
        if (!same) others += " " + std::string(a.name);
    }
    printf("shaders with another text:%s\n", others.c_str());

    failures.check(ours.audio_groups == theirs.audio_groups && same_names(ours.sounds, theirs.sounds), "names of the sounds");
    size_t in_file = 0;
    for (size_t i = 0; i < ours.sounds.size(); ++i) {
        const Game::Sound &a = ours.sounds[i], &b = theirs.sounds[i];
        const std::string name(a.name);
        failures.check(a.volume == b.volume && a.group == b.group && a.file_group == b.file_group && a.effects == b.effects && a.seconds == b.seconds, name + ": a value");
        if (a.group != 0) {
            failures.check(a.data == b.data, name + ": place");
            continue;
        }
        const uint64_t count = samples(ours.audio[static_cast<size_t>(a.data)]);
        failures.check(count > 0 && count == samples(theirs.audio[static_cast<size_t>(b.data)]), name + ": " + std::to_string(count) + " samples");
        in_file++;
    }
    printf("%zu sounds, %zu of them in the game file or the pack have as many samples\n", ours.sounds.size(), in_file);

    failures.check(same_names(ours.objects, theirs.objects), "names of the objects");
    for (size_t i = 0; i < ours.objects.size(); ++i) {
        const Game::Object &a = ours.objects[i], &b = theirs.objects[i];
        failures.check(a.sprite == b.sprite && a.visible == b.visible && a.managed == b.managed && a.solid == b.solid && a.persistent == b.persistent &&
                           a.physics == b.physics && a.depth == b.depth && a.parent == b.parent && a.mask == b.mask,
                       std::string(a.name) + ": a value of an object");
    }

    failures.check(same_names(ours.rooms, theirs.rooms), "names of the rooms");
    for (size_t i = 0; i < ours.rooms.size(); ++i) {
        const Game::Room &a = ours.rooms[i], &b = theirs.rooms[i];
        const bool views = std::equal(a.views.begin(), a.views.end(), b.views.begin(), b.views.end(), [](const Game::View& x, const Game::View& y) {
            return x.enabled == y.enabled && x.x == y.x && x.y == y.y && x.width == y.width && x.height == y.height && x.port_x == y.port_x &&
                   x.port_y == y.port_y && x.port_width == y.port_width && x.port_height == y.port_height && x.object == y.object;
        });
        failures.check(a.width == b.width && a.height == b.height && a.persistent == b.persistent && a.background == b.background && a.flags == b.flags && views,
                       std::string(a.name) + ": a value of a room");
        failures.check(a.instances.size() == b.instances.size() && same_names(a.layers, b.layers), std::string(a.name) + ": what is in it");
    }
    failures.check(same_names(ours.paths, theirs.paths) && same_names(ours.sequences, theirs.sequences) && same_names(ours.filters, theirs.filters), "other names");
    failures.check(ours.general.room_order == theirs.general.room_order && ours.general.name == theirs.general.name, "the game itself");
}

// --- Packs that are wrong ----------------------------------------------------------------------------------------------------------

std::vector<uint8_t> repack(const std::vector<uint8_t>& pack, const std::string& list) {
    Archive archive;
    std::string error;
    archive.open(pack.size(), [&](uint64_t at, uint8_t* to, size_t count) { return count == 0 || memcpy(to, pack.data() + at, count) != nullptr; }, error);
    std::vector<ArchivedFile> files;
    for (const ArchiveEntry& entry : archive.entries()) {
        files.push_back({entry.name, {}, entry.packed});
        if (entry.name == "additions.txt") files.back().contents = bytes_of(list);
        else archive.read(entry, files.back().contents, error);
    }
    return make_archive(files);
}

// Whatever the pack says, the game has to be complete if it is accepted.
bool is_complete(const Game& game) {
    const auto in = [](int number, size_t size) { return number >= 0 && static_cast<size_t>(number) < size; };
    for (const Game::TextureItem& item : game.texture_items) {
        if (!in(item.page, game.textures.size())) return false;
        const Game::Texture& page = game.textures[static_cast<size_t>(item.page)];
        if (item.source_x < 0 || item.source_y < 0 || item.source_x + item.source_width > page.width || item.source_y + item.source_height > page.height) return false;
        if (item.source_width != item.target_width || item.target_x + item.target_width > item.bound_width || item.target_y + item.target_height > item.bound_height) return false;
    }
    for (const Game::Texture& texture : game.textures) {
        for (const Game::Patch& patch : texture.patches) {
            if (patch.x < 0 || patch.y < 0 || patch.x + patch.pixels.width > texture.width || patch.y + patch.pixels.height > texture.height) return false;
        }
    }
    for (const Game::Sprite& sprite : game.sprites) {
        if (sprite.width < 1 || sprite.height < 1 || sprite.right < sprite.left || sprite.bottom < sprite.top || sprite.pictures.empty()) return false;
        if (sprite.masks.size < static_cast<size_t>(sprite.mask_count) * sprite.mask_size()) return false;
        for (const int picture : sprite.pictures) {
            if (!in(picture, game.texture_items.size()) || game.texture_items[static_cast<size_t>(picture)].bound_width != sprite.width) return false;
        }
    }
    for (const Game::Sound& sound : game.sounds) {
        if (!in(sound.group, game.audio_groups.size()) || (sound.file_group == 0 && !in(sound.data, game.audio.size()))) return false;
    }
    for (const Game::Object& object : game.objects) {
        if (object.sprite >= 0 && !in(object.sprite, game.sprites.size())) return false;
        size_t steps = 0;
        for (int parent = object.parent; parent >= 0; parent = game.objects[static_cast<size_t>(parent)].parent) {
            if (!in(parent, game.objects.size()) || ++steps > game.objects.size()) return false;
        }
    }
    for (const Game::Shader& shader : game.shaders) {
        if (strlen(shader.vertex.data()) != shader.vertex.size() || strlen(shader.fragment.data()) != shader.fragment.size()) return false;
    }
    return true;
}

// Lines that are wrong in a way of their own, with what the message has to say.
void test_mistakes(const std::string& original, Failures& failures) {
    Pixels picture{8, 4, std::vector<uint8_t>(8 * 4 * 4, 200)}, tiles{16, 8, std::vector<uint8_t>(16 * 8 * 4, 100)}, tile{8, 8, std::vector<uint8_t>(8 * 8 * 4, 100)};
    const std::vector<uint8_t> png = write_png(picture), damaged(png.begin(), png.end() - 20);
    const auto pack = [&](const std::string& list) {
        return make_archive({{"additions.txt", bytes_of(list), true}, {"a.png", png}, {"tiles.png", write_png(tiles)}, {"tile.png", write_png(tile)}, {"damaged.png", damaged},
                             {"a.ogg", bytes_of("OggS and so on")}, {"text", bytes_of("void main() {}"), true}, {"zero", {'a', 0, 'b'}}});
    };
    const std::string sprite = "sprite sNew\n  size 4 4\n  origin 1 2\n  box 0 0 3 3\n  pictures 2 a.png\n";
    const struct {
        std::string list;
        const char* message;  // empty if it is right
    } kLists[] = {
        {"", ""},
        {"# nothing\n\n   # else\r\n", ""},
        {sprite, ""},
        {sprite + "object oNew\n  sprite sNew\n  parent oEnemy\n  depth -5\n  persistent\n  solid\n  invisible # of course\n", ""},
        {"sprite sNew # with a comment\r\n\tsize 4 4\r\n\torigin -1 2\r\n  box 0 0 3 3\r\n  picture 0 a.png\n", "additions.txt:5: a.png does not have 4 x 4 pixels"},
        {"  size 4 4\n", "additions.txt:1: a setting before the first entry"},
        {"\n\nsprite\n", "additions.txt:3: expected a kind and a name"},
        {"sprite a b\n", "additions.txt:1: expected a kind and a name"},
        {"spite sNew\n", "additions.txt:1: there is no kind of entry \"spite\""},
        {sprite + sprite, "additions.txt:6: sprite sNew stands here twice"},
        {"sprite sNew\n  origin 1 2\n  box 0 0 3 3\n  pictures 2 a.png\n", "additions.txt:1: a new sprite needs \"size\""},
        {"sprite sNew\n  size 4 4\n  box 0 0 3 3\n  pictures 2 a.png\n", "additions.txt:1: a new sprite needs \"origin\""},
        {"sprite sNew\n  size 4 4\n  origin 1 2\n  pictures 2 a.png\n", "additions.txt:1: a new sprite needs \"box\""},
        {"sprite sNew\n  size 4 4\n  origin 1 2\n  box 0 0 3 3\n", "additions.txt:1: a new sprite needs a picture"},
        {sprite + "  apart\n", ""},
        {sprite + "  apart 1\n", "additions.txt:6: apart needs 0 values"},
        {sprite + "  origin 1 2\n", "additions.txt:6: origin stands here twice"},
        {sprite + "  colour 1\n", "additions.txt:6: \"colour\" is no setting of a sprite"},
        {sprite + "  speed\n", "additions.txt:6: speed needs 1 value"},
        {sprite + "  speed 1 2\n", "additions.txt:6: speed needs 1 value"},
        {sprite + "  speed fast\n", "additions.txt:6: \"fast\" is not a number"},
        {sprite + "  speed 1.\n", "additions.txt:6: \"1.\" is not a number"},
        {sprite + "  speed .5\n", "additions.txt:6: \".5\" is not a number"},
        {sprite + "  speed --5\n", "additions.txt:6: \"--5\" is not a number"},
        {sprite + "  speed 1e5\n", "additions.txt:6: \"1e5\" is not a number"},
        {sprite + "  speed 0.5\n", ""},
        {sprite + "  slices 1 1 1 1 0 0 0 0 5\n", "additions.txt:6: 5 is not a whole number from 0 to 4"},
        {sprite + "  slices 1 1 1 1 0 0 0 0 4\n", ""},
        {"sprite sNew\n  size 4 4.5\n  origin 1 2\n  box 0 0 3 3\n", "additions.txt:2: 4.5 is not a whole number from 1 to 16384"},
        {"sprite sNew\n  size 0 4\n  origin 1 2\n  box 0 0 3 3\n", "additions.txt:2: 0 is not a whole number from 1"},
        {"sprite sNew\n  size 99999999999999999999 4\n  origin 1 2\n  box 0 0 3 3\n", "additions.txt:2: 99999999999999999999 is not a whole number"},
        {"sprite sNew\n  size 4 4\n  origin 1 2\n  box 3 0 0 3\n  pictures 2 a.png\n", "additions.txt:4: a box needs left, top, right and bottom"},
        {"sprite sNew\n  size 4 4\n  origin 1 2\n  box 0 0 3 3\n  pictures 3 a.png\n", "additions.txt:5: a.png does not hold 3 pictures of 4 x 4 pixels"},
        {"sprite sNew\n  size 4 4\n  origin 1 2\n  box 0 0 3 3\n  pictures 0 a.png\n", "additions.txt:5: 0 is not a whole number from 1"},
        {"sprite sNew\n  size 3 4\n  origin 1 2\n  box 0 0 3 3\n  pictures 2 a.png\n", "additions.txt:5: a.png does not hold 2 pictures of 3 x 4 pixels"},
        {"sprite sNew\n  size 4 3\n  origin 1 2\n  box 0 0 3 3\n  pictures 2 a.png\n", "additions.txt:5: a.png does not hold 2 pictures of 4 x 3 pixels"},
        {"sprite sNew\n  size 16 4\n  origin 1 2\n  box 0 0 3 3\n  pictures 2 a.png\n", "additions.txt:5: a.png does not hold 2 pictures of 16 x 4 pixels"},
        {"sprite sNew\n  size 8 4\n  origin 1 2\n  box 0 0 3 3\n  picture 1 a.png\n", "additions.txt:5: the next picture of sNew has the number 0"},
        {"sprite sNew\n  picture 0 a.png\n  picture 1 a.png\n  size 8 4\n  origin 1 2\n  box 0 0 3 3\n  picture 0 a.png\n", ""},
        {"sprite sNew\n  size 8 4\n  origin 1 2\n  box 0 0 3 3\n  picture 0 b.png\n", "additions.txt:5: there is no file b.png in the pack"},
        {"sprite sNew\n  size 8 4\n  origin 1 2\n  box 0 0 3 3\n  picture 0 text\n", "additions.txt:5: text is not a PNG picture"},
        {"sprite sNew\n  size 8 4\n  origin 1 2\n  box 0 0 3 3\n  picture 0 damaged.png\n", "additions.txt:5: damaged.png is not a PNG picture"},
        {"sprite sCheckbox\n  size 8 4\n  picture 0 a.png\n", "additions.txt:1: with another size it needs all 2 pictures"},
        {"sprite sCheckbox\n  size 8 4\n  picture 0 a.png\n  picture 1 a.png\n  picture 2 a.png\n", ""},
        {"tileset Tileset\n  tiles 321 322 tiles.png\n  tiles 477 tile.png\n", ""},
        {"tileset Tileset\n  tiles 321 tiles.png\n", "additions.txt:2: tiles.png does not hold 1 tiles of 8 x 8 pixels"},
        {"tileset Tileset\n  tiles 321 a.png\n", "additions.txt:2: a.png does not hold 1 tiles of 8 x 8 pixels"},
        {"tileset Tileset\n  tiles 321 999999 tiles.png\n", "additions.txt:2: 999999 is not a whole number from 0 to 15599"},
        {"tileset Tileset\n  tiles tile.png\n", "additions.txt:2: tiles needs numbers and a file"},
        {"tileset Tileset\n  tile 1 tile.png\n", "additions.txt:2: \"tile\" is no setting of a tileset"},
        {"tileset Other\n", "additions.txt:1: the original has no tile set Other"},
        {"sound Sound_New\n  file a.ogg\n  volume 0.5\n  group audiogroup_default\n", ""},
        {"sound Sound_New\n  volume 0.5\n", "additions.txt:1: a new sound needs \"file\""},
        {"sound Sound_New\n  file a.png\n", "additions.txt:2: a.png is neither Ogg Vorbis nor WAV"},
        {"sound Sound_New\n  file a.ogg\n  volume -1\n", "additions.txt:3: a volume cannot be negative"},
        {"sound Sound_New\n  file a.ogg\n  group none\n", "additions.txt:3: there is no group none"},
        {"shader shd_New\n  vertex text\n  fragment text\n", ""},
        {"shader shd_New\n  vertex text\n", "additions.txt:1: a new shader needs \"fragment\""},
        {"shader shd_New\n  vertex text\n  fragment zero\n", "additions.txt:3: zero is not a text"},
        {"object oNew\n", ""},
        {"object oNew\n  sprite sNew\n" + sprite, "additions.txt:2: there is no sprite sNew before this entry"},
        {"object oNew\n  parent oNew\n", "additions.txt:1: oNew is its own parent"},
        {"object oEnemy\n  parent oEnemy_Leever\n", "additions.txt:1: oEnemy is its own parent"},
        {"object oNew\n  depth 1.5\n", "additions.txt:2: 1.5 is not a whole number"},
        {"object oNew\n  solid 1\n", "additions.txt:2: solid needs 0 values"},
        {"room Room_Menu\n  width 5\n  height 6\n  view 7 1 2 3 4 5 6\n  view 0 1 2 3 4 5 6\n", ""},
        {"room Room_Menu\n  view 8 1 2 3 4 5 6\n", "additions.txt:2: 8 is not a whole number from 0 to 7"},
        {"room Room_Menu\n  view 0 1 2 3 4 5\n", "additions.txt:2: view needs 7 values"},
        {"room Room_Menu\n  height 0\n", "additions.txt:2: 0 is not a whole number from 1"},
        {"room Room_New\n  height 5\n", "additions.txt:1: the original has no room Room_New"},
        {"file a.png\nfile text\n", ""},
        {"file b.png\n", "additions.txt:1: there is no file b.png in the pack"},
        {"file a.png\n  size 1 1\n", "additions.txt:2: \"size\" is no setting of a file"},
    };
    for (const auto& [list, message] : kLists) {
        Game game;
        std::string error;
        const bool good = load(original, pack(list), game, error);
        if (*message) failures.check(!good && error.rfind(message, 0) == 0, "\"" + error + "\" instead of \"" + message + "\"");
        else failures.check(good && is_complete(game), "refused: " + error + "\n" + list);
    }

    // Both ways to give a sprite its pictures can leave them a texture of their own.
    for (const std::string way : {"picture 0 tile.png", "pictures 1 tile.png"}) {
        for (const bool apart : {true, false}) {
            Game game;
            std::string error;
            const std::string list = "sprite sNew\n  size 8 8\n  origin 0 0\n  box 0 0 7 7\n  " + way + (apart ? "\n  apart\n" : "\n");
            const bool good = load(original, pack(list), game, error);
            failures.check(good && game.textures.back().apart == apart, way + (apart ? " is not apart" : " is apart"));
        }
    }

    // What is not a pack.
    for (const std::vector<uint8_t>& nothing : {bytes_of("nothing"), make_archive({}), make_archive({{"a.png", png}})}) {
        Game game;
        std::string error;
        failures.check(!load(original, nothing, game, error) && !error.empty(), "this is no pack");
        printf("%s\n", error.c_str());
    }
    Game game;
    std::string error;
    failures.check(load(original, pack("file text\nfile a.png\n"), game, error) && game.added_files == std::vector<std::string>{"text", "a.png"}, "the files for scripts");
}

std::string list_of(const std::vector<uint8_t>& pack) {
    Archive archive;
    std::vector<uint8_t> list;
    std::string error;
    if (archive.open(view(pack), error) && archive.find("additions.txt")) archive.read(*archive.find("additions.txt"), list, error);
    return {list.begin(), list.end()};
}

std::vector<std::string> split(const std::string& text, char mark) {
    std::vector<std::string> parts(1);
    for (const char letter : text) {
        if (letter == mark) parts.emplace_back();
        else parts.back() += letter;
    }
    return parts;
}
std::string join(const std::vector<std::string>& parts, char mark) {
    std::string text;
    for (const std::string& part : parts) text += part + mark;
    return text.substr(0, text.size() - 1);
}

// Breaks each word of every line that the list really has. The message has to name this line, unless what comes out is right, too.
void test_every_line(const std::string& original, const std::vector<uint8_t>& pack, Failures& failures) {
    const std::vector<std::string> lines = split(list_of(pack), '\n');
    size_t refused = 0, accepted = 0, elsewhere = 0;
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string line = lines[i].substr(0, lines[i].find('#'));
        if (line.find_first_not_of(' ') == line.npos) continue;
        const bool begins = line[0] != ' ';
        std::vector<std::string> words = split(line.substr(line.find_first_not_of(' ')), ' ');
        words.erase(std::remove(words.begin(), words.end(), ""), words.end());
        for (size_t word = 0; word <= 2 * words.size(); ++word) {
            std::vector<std::string> changed = words;
            if (word < words.size()) changed[word] = "?";                                                  // something else
            else if (word < 2 * words.size()) changed.erase(changed.begin() + static_cast<std::ptrdiff_t>(word - words.size()));  // gone
            else changed.push_back("?");                                                                   // one too many
            std::vector<std::string> list = lines;
            list[i] = (begins ? "" : "  ") + join(changed, ' ');
            Game game;
            std::string error;
            if (load(original, repack(pack, join(list, '\n')), game, error)) {
                accepted++;
                // Removing one of several original frame numbers leaves a shorter animation.
                const bool shorter = words[0] == "original" && words.size() > 3 && word >= words.size() + 2 && word < 2 * words.size();
                const bool fine = is_complete(game) && ((begins && word == 1) || words.size() == 1 || shorter);
                failures.check(fine, "accepted: " + list[i]);
                continue;
            }
            refused++;
            const std::string here = "additions.txt:" + std::to_string(i + 1) + ": ";
            if (error.rfind(here, 0) == 0) continue;
            elsewhere++;
            failures.check(begins || words[0] == "size", "the message names another line for " + list[i] + ": " + error);
        }
    }
    printf("every word of the list broken: %zu refused, %zu of them because of another line, %zu are still right\n", refused, elsewhere, accepted);
}

void test_random_changes(const std::string& original, const std::vector<uint8_t>& pack, int rounds, Failures& failures) {
    TestDice dice;
    const std::string list = list_of(pack);
    const std::vector<std::string> lines = split(list, '\n');
    int refused = 0;
    for (int round = 0; round < rounds; ++round) {
        std::vector<uint8_t> changed;
        if (round % 4 == 0) {  // the file itself
            changed = pack;
            for (size_t changes = 1 + dice.below(5); changes > 0; --changes) changed[dice.below(dice.below(2) ? changed.size() : 9000)] = static_cast<uint8_t>(dice.roll());
        } else if (round % 4 == 1) {  // single letters
            std::string text = list;
            for (size_t changes = 1 + dice.below(5); changes > 0; --changes) text[dice.below(text.size())] = " \n#0123456789-.sabc\xFF"[dice.below(20)];
            changed = repack(pack, text);
        } else {  // whole lines and words
            std::vector<std::string> other = lines;
            for (size_t changes = 1 + dice.below(4); changes > 0; --changes) {
                const size_t a = dice.below(other.size()), b = dice.below(other.size());
                if (dice.below(3) == 0) std::swap(other[a], other[b]);
                else if (dice.below(2)) other.erase(other.begin() + static_cast<std::ptrdiff_t>(a));
                else other.insert(other.begin() + static_cast<std::ptrdiff_t>(a), other[b]);
            }
            changed = repack(pack, join(other, '\n'));
        }
        Game game;
        std::string error;
        if (load(original, changed, game, error)) {
            bool good = is_complete(game);
            Pixels page;
            for (const Game::Texture& texture : game.textures) good = good && (texture.patches.empty() || read_page(texture, page));
            failures.check(good, "round " + std::to_string(round) + " gives a game that is not complete");
        } else {
            refused++;
            failures.check(!error.empty(), "round " + std::to_string(round) + " was refused without a reason");
        }
    }
    printf("%d packs with random changes, %d of them refused\n", rounds, refused);
}

void measure(const std::string& original, const char* name, const std::vector<uint8_t>& pack) {
    double best = 1e9;
    size_t pages = 0, pixels = 0;
    for (int round = 0; round < 20; ++round) {
        Game game;
        std::string error;
        if (!load_game(original, game, error)) return;
        const size_t before = game.textures.size();
        std::vector<uint8_t> copy = pack;
        const auto start = std::chrono::steady_clock::now();
        if (!add_additions(std::move(copy), game, error)) return;
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        pages = game.textures.size() - before;
        pixels = 0;
        for (size_t i = before; i < game.textures.size(); ++i) pixels += static_cast<size_t>(game.textures[i].width) * static_cast<size_t>(game.textures[i].height);
    }
    printf("%s: %.1f ms (best of 20) for %zu bytes, %zu new pages with %zu pixels\n", name, best, pack.size(), pages, pixels);
}

}  // namespace

int main(int count, char** arguments) {
    Failures failures;
    if (count == 5 && std::string(arguments[1]) == "damage") {
        const std::string original = std::string(arguments[2]) + "/original/game.droid";
        test_mistakes(original, failures);
        test_random_changes(original, read_file(arguments[3]), atoi(arguments[4]), failures);
    } else if (count == 4) {
        const std::string reference = arguments[1], original = reference + "/original/game.droid";
        const std::vector<uint8_t> old_pack = read_file(arguments[2]), new_pack = read_file(arguments[3]);
        Game ours, theirs, now;
        std::string error;
        if (failures.check(load(original, old_pack, ours, error) && load(reference + "/game/game.droid", {}, theirs, error), error)) {
            compare_sprites(ours, theirs, failures);
            compare_rest(ours, theirs, failures);
        }
        failures.check(has_additions(ours) && has_additions(theirs) && !has_additions(now), "has_additions");
        failures.check(load(original, new_pack, now, error) && is_complete(now) && has_additions(now), "the additions of today: " + error);
        failures.check(load_game(original, now, error) && !has_additions(now), "the original");
        const size_t before = now.sprites.size() + now.audio.size() + now.objects.size() + now.shaders.size();
        size_t calls = 0;
        failures.check(add_additions({new_pack.data(), new_pack.size()}, now, error, [&] { calls++; }) &&
                       calls >= now.sprites.size() + now.audio.size() + now.objects.size() + now.shaders.size() - before, "somebody can go on after each addition");
        test_mistakes(original, failures);
        test_every_line(original, new_pack, failures);
        test_random_changes(original, new_pack, 1000, failures);
        measure(original, "the old additions", old_pack);
        measure(original, "the additions of today", new_pack);
    } else {
        printf("test_data_additions REFERENCE OLD NEW\n");
        return 1;
    }
    printf("%d failures\n", failures.count);
    return failures.count ? 1 : 0;
}
