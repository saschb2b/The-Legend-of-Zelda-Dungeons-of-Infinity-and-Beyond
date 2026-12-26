// The last part of load_game: every number that means an entry of another list must be a place in that list. The rest of
// the engine relies on it and does not look again.
#include <algorithm>

#include "data/loader.h"

namespace beyond {
namespace {

// Whether every sprite, object or sound that a track shows is there.
bool fits(const Game& game, const Game::Track& track) {
    size_t size = game.sprites.size();
    if (track.kind == Game::Track::kInstance) size = game.objects.size();
    if (track.kind == Game::Track::kAudio) size = game.sounds.size();
    if (track.kind != Game::Track::kReal && track.kind != Game::Track::kColour) {
        for (const Game::Key& key : track.keys) {
            for (const Game::Channel& channel : key.channels) {
                if (channel.asset < 0 || static_cast<size_t>(channel.asset) >= size) return false;
            }
        }
    }
    for (const Game::Track& inner : track.tracks) {
        if (!fits(game, inner)) return false;
    }
    return true;
}

}  // namespace

void Loader::check_references() {
    chunk_ = {};
    std::string where;  // the list being checked
    size_t number = 0;  // and the place in it
    auto fail = [&](const char* what) {
        if (good()) problem_ = "the game file is damaged: " + where + " " + std::to_string(number) + " has a wrong " + what;
    };
    auto needs = [&](int value, size_t size, const char* what) {
        if (value < 0 || static_cast<size_t>(value) >= size) fail(what);
    };
    auto may_have = [&](int value, size_t size, const char* what) {
        if (value >= 0) needs(value, size, what);
    };
    // Calls `check` for every entry of a list.
    auto each = [&](const char* name, const auto& entries, auto check) {
        where = name;
        number = 0;
        for (const auto& entry : entries) {
            check(entry);
            ++number;
        }
    };

    const Game& game = game_;
    each("start code", game.start_codes, [&](int code) { needs(code, game.codes.size(), "number"); });
    each("room in the order", game.general.room_order, [&](int room) { needs(room, game.rooms.size(), "number"); });

    each("texture item", game.texture_items, [&](const Game::TextureItem& item) {
        needs(item.page, game.textures.size(), "page");
        if (!good()) return;
        const Game::Texture& page = game.textures[static_cast<size_t>(item.page)];
        if (item.source_x + item.source_width > page.width || item.source_y + item.source_height > page.height) fail("place on its page");
    });
    each("tile set", game.tilesets, [&](const Game::Tileset& tileset) {
        may_have(tileset.sprite, game.sprites.size(), "sprite");
        for (const uint32_t id : tileset.tile_ids) {
            if (id >= static_cast<uint32_t>(tileset.tiles)) fail("tile");
        }
    });

    each("sound", game.sounds, [&](const Game::Sound& sound) {
        needs(sound.group, game.audio_groups.size(), "group");
        if (sound.file_group == 0) may_have(sound.data, game.audio.size(), "file");
    });

    each("object", game.objects, [&](const Game::Object& object) {
        may_have(object.sprite, game.sprites.size(), "sprite");
        may_have(object.mask, game.sprites.size(), "mask");
        for (const Game::Event& event : object.events) may_have(event.code, game.codes.size(), "event");
        // The way up through the parents must end. In the game it has two steps.
        constexpr int kMostSteps = 100;
        int steps = 0;
        for (int parent = object.parent; parent >= 0; parent = game.objects[static_cast<size_t>(parent)].parent) {
            if (static_cast<size_t>(parent) >= game.objects.size() || ++steps > kMostSteps) return fail("parent");
        }
    });

    each("room", game.rooms, [&](const Game::Room& room) {
        may_have(room.code, game.codes.size(), "code");
        for (const Game::View& view : room.views) may_have(view.object, game.objects.size(), "view");
        std::vector<int32_t> ids;
        for (const Game::Instance& instance : room.instances) {
            ids.push_back(instance.id);
            needs(instance.object, game.objects.size(), "instance");
            may_have(instance.code, game.codes.size(), "code of an instance");
            may_have(instance.pre_code, game.codes.size(), "code of an instance");
        }
        std::sort(ids.begin(), ids.end());
        for (const Game::Layer& layer : room.layers) {
            may_have(layer.background.sprite, game.sprites.size(), "background");
            for (const Game::LayerSprite& sprite : layer.sprites) may_have(sprite.sprite, game.sprites.size(), "sprite on a layer");
            for (const int32_t id : layer.instances) {
                if (!std::binary_search(ids.begin(), ids.end(), id)) fail("instance on a layer");
            }
            may_have(layer.tileset, game.tilesets.size(), "tile set");
            if (!good()) return;
            // Without a tile set only the empty tile 0 is there.
            const int tiles = layer.tileset < 0 ? 1 : game.tilesets[static_cast<size_t>(layer.tileset)].tiles;
            int highest = 0;
            for (const uint32_t tile : layer.tiles) highest = std::max(highest, static_cast<int>(tile & 0x7FFFF));
            if (highest >= tiles) fail("tile on a layer");
        }
    });

    each("sequence", game.sequences, [&](const Game::Sequence& sequence) {
        for (const Game::Track& track : sequence.tracks) {
            if (!fits(game, track)) fail("track");
        }
    });

    each("script", game.scripts, [&](const Game::Script& script) { needs(script.code, game.codes.size(), "code"); });
}

}  // namespace beyond
