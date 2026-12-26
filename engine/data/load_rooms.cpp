// Rooms with their layers, and sequences.
#include <algorithm>

#include "data/loader.h"

namespace beyond {

void Loader::rooms() {
    for (const size_t at : list(enter("ROOM").at, 92)) {
        Cursor in = cursor(at);
        Game::Room room;
        room.name = text(in);
        in.skip(4);
        room.width = in.whole();
        room.height = in.whole();
        in.skip(4);
        room.persistent = in.yes();
        room.background = in.bits();
        room.draw_background = in.yes();
        room.code = in.whole();
        room.flags = in.bits();
        in.skip(4);
        const size_t views = in.bits(), instances = in.bits();
        in.at = at + 88;
        const size_t layers = in.bits();

        for (const size_t start : list(views, 56)) {
            Cursor from = cursor(start);
            Game::View view;
            view.enabled = from.yes();
            for (int* number : {&view.x, &view.y, &view.width, &view.height, &view.port_x, &view.port_y, &view.port_width,
                                &view.port_height, &view.border_x, &view.border_y, &view.speed_x, &view.speed_y, &view.object}) {
                *number = from.whole();
            }
            room.views.push_back(view);
        }
        if (room.views.size() != 8) wrong("a room has not 8 views", at);
        for (const size_t start : list(instances, 48)) {
            Cursor from = cursor(start);
            Game::Instance instance;
            instance.x = from.whole();
            instance.y = from.whole();
            instance.object = from.whole();
            instance.id = from.whole();
            instance.code = from.whole();
            instance.scale_x = from.real();
            instance.scale_y = from.real();
            instance.image_speed = from.real();
            instance.image_index = from.real();
            instance.colour = from.bits();
            instance.angle = from.real();
            instance.pre_code = from.whole();
            room.instances.push_back(instance);
        }
        for (const size_t start : list(layers, 48)) room.layers.push_back(layer(start));
        game_.rooms.push_back(std::move(room));
    }
}

Game::Layer Loader::layer(size_t at) {
    Cursor in = cursor(at);
    Game::Layer layer;
    layer.name = text(in);
    layer.id = in.whole();
    const int kind = in.whole();
    layer.depth = in.whole();
    layer.x = in.real();
    layer.y = in.real();
    layer.speed_x = in.real();
    layer.speed_y = in.real();
    layer.visible = in.yes();
    layer.effect_enabled = in.yes();
    layer.effect = text(in);
    layer.properties.resize(count(in, 12));
    for (Game::Property& property : layer.properties) {
        property.kind = in.whole();
        property.name = text(in);
        property.value = text(in);
    }

    if (kind == Game::Layer::kInstances) {
        layer.instances = numbers(in.at);
    } else if (kind == Game::Layer::kTiles) {
        layer.tileset = in.whole();
        layer.columns = in.whole();
        layer.rows = in.whole();
        // Five bytes make 128 tiles, so a changed file could ask for all memory. The game has a million of them.
        constexpr uint64_t kMostTiles = 16 << 20;
        const uint64_t size = uint64_t{static_cast<uint32_t>(layer.columns)} * static_cast<uint32_t>(layer.rows);
        if (layer.columns < 0 || layer.rows < 0 || size > kMostTiles - tiles_) wrong("a layer of tiles has a wrong size", at);
        else layer.tiles = tiles(in, static_cast<size_t>(size));
        tiles_ += layer.tiles.size();
    } else if (kind == Game::Layer::kBackground) {
        Game::Background& background = layer.background;
        background.visible = in.yes();
        background.foreground = in.yes();
        background.sprite = in.whole();
        background.tile_x = in.yes();
        background.tile_y = in.yes();
        background.stretch = in.yes();
        background.colour = in.bits();
        background.first = in.real();
        background.speed = in.real();
        background.speed_kind = in.whole();
    } else if (kind == Game::Layer::kSprites) {
        // Five lists: tiles of older versions, sprites, sequences and two newer kinds. This game only has sprites.
        for (int i = 0; i < 5; ++i) {
            const size_t start = in.bits();
            const std::vector<uint32_t> entries = list(start, i == 1 ? 44 : 4);
            if (i != 1 && !entries.empty()) wrong("a layer holds something else than sprites", start);
            for (size_t n = 0; i == 1 && n < entries.size(); ++n) {
                Cursor from = cursor(entries[n]);
                Game::LayerSprite sprite;
                sprite.name = text(from);
                sprite.sprite = from.whole();
                sprite.x = from.whole();
                sprite.y = from.whole();
                sprite.scale_x = from.real();
                sprite.scale_y = from.real();
                sprite.colour = from.bits();
                sprite.speed = from.real();
                sprite.speed_kind = from.whole();
                sprite.picture = from.real();
                sprite.angle = from.real();
                layer.sprites.push_back(sprite);
            }
        }
    } else if (kind != Game::Layer::kEffect) {
        wrong("an unknown kind of layer", at);
        return layer;
    }
    layer.kind = static_cast<Game::Layer::Kind>(kind);
    return layer;
}

// A byte says how many tiles follow: from 128 on the same tile (byte & 127) + 1 times, else that many different ones.
std::vector<uint32_t> Loader::tiles(Cursor& in, size_t wanted) {
    std::vector<uint32_t> found;
    const size_t start = in.at;
    while (found.size() < wanted && in.at < chunk_.end) {
        const uint8_t step = in.in.u8(in.next(1));
        if (step >= 128) found.insert(found.end(), size_t{step} - 127, in.bits());
        else for (int i = 0; i < step; ++i) found.push_back(in.bits());
    }
    if (found.size() != wanted || in.at > chunk_.end) wrong("tiles do not fill their layer", start);
    return found;
}

void Loader::sequences() {
    Cursor chunk = enter("SEQN");
    if (chunk.whole() != 1) wrong("an unknown version", chunk_.begin);
    const std::vector<uint32_t> starts = list(chunk.at, 48);
    for (size_t i = 0; i < starts.size(); ++i) {
        Cursor in = cursor(starts[i]);
        Game::Sequence sequence;
        sequence.name = text(in);
        sequence.playback = in.whole();
        sequence.speed = in.real();
        sequence.speed_kind = in.whole();
        sequence.length = in.real();
        sequence.origin_x = in.whole();
        sequence.origin_y = in.whole();
        sequence.volume = in.real();
        if (in.bits() != 0) wrong("a sequence sends messages", starts[i]);
        for (size_t left = count(in, 32); left > 0 && good(); --left) sequence.tracks.push_back(track(in, 0));
        if (in.bits() != 0 || in.bits() != 0) wrong("a sequence has functions or moments", starts[i]);
        if (in.at != (i + 1 < starts.size() ? starts[i + 1] : chunk_.end)) wrong("a sequence has another length", starts[i]);
        game_.sequences.push_back(std::move(sequence));
    }
}

Game::Track Loader::track(Cursor& in, int depth) {
    Game::Track track;
    const size_t begin = in.at;
    const std::string_view kind = text(in);
    if (kind == "GMRealTrack") track.kind = Game::Track::kReal;
    else if (kind == "GMColourTrack") track.kind = Game::Track::kColour;
    else if (kind == "GMAudioTrack") track.kind = Game::Track::kAudio;
    else if (kind == "GMInstanceTrack") track.kind = Game::Track::kInstance;
    else if (kind == "GMSpriteFramesTrack") track.kind = Game::Track::kSpriteFrames;
    else if (kind != "GMGraphicTrack") wrong("an unknown kind of track", begin);
    track.name = text(in);
    track.own_name = in.whole();
    track.traits = in.whole();
    track.creation = in.yes();
    const uint32_t tags = in.bits(), resources = in.bits();
    if (tags != 0 || resources != 0) wrong("a track has tags or resources", begin);
    const size_t inner = count(in, 32);
    if (inner > 0 && depth == 8) wrong("tracks lie too deep in each other", begin);
    for (size_t left = inner; left > 0 && good(); --left) track.tracks.push_back(this->track(in, depth + 1));

    const bool changes = track.kind == Game::Track::kReal || track.kind == Game::Track::kColour;
    if (changes) track.interpolation = in.whole();
    track.keys.resize(count(in, 20));
    for (Game::Key& key : track.keys) {
        key.time = in.real();
        key.length = in.real();
        key.stretch = in.yes();
        key.disabled = in.yes();
        key.channels.resize(count(in, 8));
        for (Game::Channel& channel : key.channels) {
            channel.number = in.whole();
            if (track.kind == Game::Track::kReal) channel.real = in.real();
            else if (track.kind == Game::Track::kColour) channel.colour = in.bits();
            else channel.asset = in.whole();
            if (changes && (in.bits() != 0 || in.whole() != -1)) wrong("a track follows a curve", begin);
            if (track.kind == Game::Track::kAudio) {
                in.skip(4);
                channel.mode = in.whole();
            }
        }
    }
    return track;
}

}  // namespace beyond
