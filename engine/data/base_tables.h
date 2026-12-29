// Read the packed tables of game/base. Texts point into the lines kept by the Game.
#pragma once

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string_view>

#include "core/sha256.h"
#include "data/game.h"
#include "data/loader.h"

namespace beyond {

class BaseTables {
public:
    using Read = std::function<bool(const std::string&, std::vector<uint8_t>&)>;
    BaseTables(Game& game, Read read) : game_(game), read_(std::move(read)) {}

    bool read(std::string& error) {
        settings();
        rectangles();
        sprites();
        tilesets();
        fonts();
        sounds();
        objects();
        rooms();
        paths();
        sequences();
        end_table();
        if (problem_.empty()) return Loader(game_).validate(error);
        error = problem_;
        return false;
    }

private:
    void fail(const std::string& reason) const {
        if (problem_.empty()) problem_ = path_ + ":" + std::to_string(line_) + ": " + reason;
    }
    void finish() const {
        if (at_ != words_.size()) fail("unexpected " + std::string(words_[at_]));
    }
    void end_table() {
        finish();
        if (source_) next();
        finish();
    }
    void open(const char* table) {
        end_table();
        if (!problem_.empty()) return;
        path_ = std::string(table) + ".txt";
        line_ = 0;
        auto& data = game_.made.emplace_back();
        if (!read_(path_, data) || data.empty()) return fail("missing or empty table");
        data.push_back(0);
        source_ = reinterpret_cast<char*>(data.data());
        next();
    }
    void next() {
        words_.clear();
        at_ = 0;
        while (words_.empty() && source_ && *source_) {
            ++line_;
            char* text = source_;
            source_ += std::strcspn(source_, "\n");
            if (*source_) *source_++ = 0;
            if (char* comment = std::strchr(text, '#')) *comment = 0;
            while (*text) {
                text += std::strspn(text, " \t\r");
                if (!*text) break;
                char* begin = text;
                text += std::strcspn(text, " \t\r");
                if (*text) *text++ = 0;
                words_.emplace_back(begin);
            }
        }
    }
    bool more() const { return problem_.empty() && at_ < words_.size(); }
    bool take(std::string_view label) {
        if (!problem_.empty()) return false;
        if (more() && at_ != 0) finish();
        if (!more()) next();
        if (!more() || words_[at_] != label) return false;
        ++at_;
        return true;
    }
    void expect(std::string_view label) {
        if (!take(label)) fail("expected " + std::string(label));
    }
    std::string_view word() {
        if (!more()) {
            fail("missing value");
            return "0";
        }
        return words_[at_++];
    }
    std::string_view text() {
        const auto value = word();
        return value == "-" ? std::string_view() : value;
    }
    template <class T>
    void get(T& value) {
        const auto s = word();
        const auto end = s.data() + s.size();
        value = {};
        const auto read = std::from_chars(s.data(), end, value);
        if (read.ec != std::errc() || read.ptr != end) fail("expected a whole number");
    }
    void get(std::string_view& value) { value = text(); }
    void get(bool& value) {
        const auto s = word();
        if (s != "0" && s != "1") fail("expected 0 or 1");
        value = s == "1";
    }
    void get(float& value) {
        const auto s = word();
        char* end = nullptr;
        value = std::strtof(s.data(), &end);
        if (end != s.data() + s.size() || !std::isfinite(value)) fail("expected a finite number");
    }
    template <class... T>
    void values(T&... fields) { (get(fields), ...); }
    template <class... T>
    void row(std::string_view label, T&... fields) {
        expect(label);
        values(fields...);
        finish();
    }
    int number() {
        int value;
        get(value);
        return value;
    }
    void index(size_t wanted) {
        if (static_cast<size_t>(number()) != wanted) fail("wrong entry number");
    }
    template <class Entries>
    int named(const Entries& entries) {
        const auto name = word();
        for (size_t i = 0; i < entries.size(); ++i) if (entries[i].name == name) return static_cast<int>(i);
        fail("unknown name " + std::string(name));
        return -1;
    }
    int code() {
        const auto name = word();
        for (size_t i = 0; i < game_.codes.size(); ++i) {
            if (game_.codes[i].name == name) return static_cast<int>(i);
        }
        game_.codes.emplace_back().name = name;
        return static_cast<int>(game_.codes.size() - 1);
    }
    void check_sum(Bytes data) {
        Sha256 sum;
        sum.add(data);
        if (sum.finish() != word()) fail("different file or mask");
        finish();
    }

    void settings() {
        open("settings");
        auto& g = game_.general;
        g = {};
        row("game", g.name);
        expect("title");
        std::string title;
        while (more()) {
            if (!title.empty()) title += ' ';
            title += word();
        }
        auto& kept = game_.made.emplace_back(title.begin(), title.end());
        kept.push_back(0);
        g.display_name = {reinterpret_cast<char*>(kept.data()), title.size()};
        expect("version");
        for (auto& part : g.version) get(part);
        finish();
        row("window", g.window_width, g.window_height);
        row("steps", g.steps_per_second);
        expect("rooms");
        while (more()) g.room_order.push_back(number());
        row("last_instance", g.last_instance);
        row("bytecode", g.bytecode);
        for (auto& shader : game_.shaders) row("shader", shader.name);
        for (auto& filter : game_.filters) row("filter", filter.name);
    }

    void rectangles() {
        open("rectangles");
        size_t i = 0;
        for (const auto& page : game_.textures) {
            expect("sheet");
            index(i++);
            const size_t length = static_cast<size_t>(number());
            if (length > page.file.size) return fail("short sheet");
            check_sum(page.file.part(0, length));
        }
        game_.texture_items.clear();
        while (take("rect")) {
            index(game_.texture_items.size());
            auto& t = game_.texture_items.emplace_back();
            values(t.page, t.source_x, t.source_y, t.source_width, t.source_height, t.target_x, t.target_y,
                   t.target_width, t.target_height, t.bound_width, t.bound_height);
            finish();
        }
    }

    void sprites() {
        open("sprites");
        for (auto& s : game_.sprites) {
            const Bytes masks = s.masks;
            s = {};
            row("sprite", s.name);
            row("size", s.width, s.height);
            row("origin", s.origin_x, s.origin_y);
            row("box", s.left, s.top, s.right, s.bottom);
            row("speed", s.speed, s.speed_kind);
            row("flags", s.transparent, s.smooth, s.preload, s.box_mode, s.separate_masks);
            if (take("slices")) {
                s.has_nine_slice = true;
                auto& n = s.nine_slice;
                values(n.left, n.top, n.right, n.bottom);
                for (int& mode : n.modes) get(mode);
                get(n.enabled);
                finish();
            }
            while (take("frames")) while (more()) s.pictures.push_back(number());
            if (take("masks")) {
                get(s.mask_count);
                if (s.mask_count <= 0 || s.mask_size() == 0 || masks.size / s.mask_size() != static_cast<size_t>(s.mask_count) ||
                    masks.size % s.mask_size() != 0) return fail("wrong mask size");
                s.masks = masks;
                check_sum(masks);
            }
        }
    }

    void tilesets() {
        open("tilesets");
        game_.tilesets.clear();
        while (take("tileset")) {
            auto& t = game_.tilesets.emplace_back();
            t.name = word();
            row("picture", t.picture, t.sprite);
            row("size", t.tile_width, t.tile_height, t.border_x, t.border_y, t.columns, t.tiles);
            row("timing", t.frames, t.frame_length_us);
            if (t.frames <= 0 || t.tiles <= 0 || t.tiles > (1 << 20) / t.frames) return fail("invalid tile count");
            const auto frames = static_cast<size_t>(t.frames);
            for (int i = 0; i < t.tiles; ++i) t.tile_ids.insert(t.tile_ids.end(), frames, static_cast<uint32_t>(i));
            while (take("animate")) {
                const int tile = number();
                if (tile < 0 || tile >= t.tiles) return fail("unknown tile");
                for (size_t n = 0; n < frames; ++n) get(t.tile_ids[static_cast<size_t>(tile) * frames + n]);
                finish();
            }
        }
    }

    void fonts() {
        open("fonts");
        game_.fonts.clear();
        while (take("font")) {
            auto& f = game_.fonts.emplace_back();
            f.name = word();
            row("face", f.face, f.size, f.bold, f.italic);
            row("range", f.first, f.last);
            row("picture", f.picture, f.scale_x, f.scale_y);
            row("metrics", f.ascender_offset, f.ascender, f.sdf_spread, f.line_height);
            while (take("glyph")) {
                auto& g = f.glyphs.emplace_back();
                values(g.character, g.x, g.y, g.width, g.height, g.shift, g.offset);
                while (take("kern")) {
                    auto& pair = g.kerning.emplace_back();
                    values(pair.character, pair.amount);
                }
            }
        }
    }

    void sounds() {
        open("sounds");
        game_.audio_groups.clear();
        while (take("group")) game_.audio_groups.push_back(word());
        size_t i = 0;
        for (Bytes audio : game_.audio) {
            expect("audio");
            index(i++);
            index(audio.size);
            check_sum(audio);
        }
        game_.sounds.clear();
        while (take("sound")) {
            auto& s = game_.sounds.emplace_back();
            s.name = word();
            row("file", s.file, s.type, s.flags, s.effects);
            expect("group");
            const auto& groups = game_.audio_groups;
            const auto group = std::find(groups.begin(), groups.end(), word());
            if (group == groups.end()) fail("unknown sound group");
            s.file_group = s.group = static_cast<int>(group - groups.begin());
            get(s.data);
            row("volume", s.volume);
            row("pitch", s.pitch);
            row("seconds", s.seconds);
        }
    }

    void objects() {
        open("objects");
        game_.objects.clear();
        std::vector<std::string_view> parents;
        while (take("object")) {
            auto& o = game_.objects.emplace_back();
            o.name = word();
            o.managed = true;
            if (take("sprite")) o.sprite = named(game_.sprites);
            parents.push_back(take("parent") ? word() : std::string_view());
            o.visible = !take("invisible");
            o.persistent = take("persistent");
            while (take("event")) {
                auto& event = o.events.emplace_back();
                values(event.kind, event.number);
                if (!more()) return fail("missing event code");
                if (words_[at_] == "-") ++at_;
                else event.code = code();
            }
        }
        for (size_t i = 0; i < parents.size(); ++i) {
            if (parents[i].empty()) continue;
            const auto& objects = game_.objects;
            const auto found = std::find_if(objects.begin(), objects.end(), [&](const auto& o) { return o.name == parents[i]; });
            if (found == objects.end()) fail("unknown parent " + std::string(parents[i]));
            game_.objects[i].parent = static_cast<int>(found - objects.begin());
        }
    }

    void layer(Game::Layer& l) {
        int kind;
        values(l.name, l.id, kind, l.depth, l.x, l.y, l.speed_x, l.speed_y, l.visible, l.effect_enabled, l.effect);
        if (kind < 1 || kind > 6 || kind == 5) return fail("unknown layer kind");
        l.kind = static_cast<Game::Layer::Kind>(kind);
        while (take("property")) {
            auto& property = l.properties.emplace_back();
            values(property.kind, property.name, property.value);
        }
        if (l.kind == Game::Layer::kBackground) {
            auto& b = l.background;
            row("background", b.visible, b.foreground, b.sprite, b.tile_x, b.tile_y, b.stretch, b.colour, b.first, b.speed, b.speed_kind);
        } else if (l.kind == Game::Layer::kInstances && take("instances")) {
            while (more()) l.instances.push_back(number());
        } else if (l.kind == Game::Layer::kSprites) {
            while (take("sprite")) {
                auto& s = l.sprites.emplace_back();
                values(s.name, s.sprite, s.x, s.y, s.scale_x, s.scale_y, s.colour, s.speed, s.speed_kind, s.picture, s.angle);
            }
        } else if (l.kind == Game::Layer::kTiles) {
            uint32_t fill;
            row("grid", l.tileset, l.columns, l.rows, fill);
            if (l.columns <= 0 || l.rows <= 0 || l.rows > (1 << 20) / l.columns) return fail("invalid grid");
            l.tiles.assign(static_cast<size_t>(l.rows * l.columns), fill);
        }
    }

    void rooms() {
        open("rooms");
        game_.rooms.clear();
        while (take("room")) {
            auto& r = game_.rooms.emplace_back();
            r.name = word();
            row("width", r.width);
            row("height", r.height);
            row("flags", r.flags, r.persistent, r.background, r.draw_background);
            if (take("create")) r.code = code();
            while (take("view")) {
                index(r.views.size());
                auto& v = r.views.emplace_back();
                values(v.x, v.y, v.width, v.height, v.port_width, v.port_height, v.enabled, v.port_x, v.port_y,
                       v.border_x, v.border_y, v.speed_x, v.speed_y, v.object);
            }
            while (take("instance")) {
                auto& i = r.instances.emplace_back();
                get(i.id);
                i.object = named(game_.objects);
                values(i.x, i.y, i.code, i.scale_x, i.scale_y, i.image_speed, i.image_index, i.colour, i.angle, i.pre_code);
            }
            while (take("layer")) layer(r.layers.emplace_back());
        }
    }

    void paths() {
        open("paths");
        game_.paths.clear();
        while (take("path")) {
            auto& p = game_.paths.emplace_back();
            p.name = word();
            row("shape", p.smooth, p.closed, p.precision);
            while (take("point")) {
                auto& point = p.points.emplace_back();
                values(point.x, point.y, point.speed);
            }
        }
    }

    void track(Game::Track& t, int depth) {
        if (depth > 8) return fail("too many tracks inside one another");
        const auto kind = word();
        if (kind == "GMGraphicTrack") t.kind = Game::Track::kGraphic;
        else if (kind == "GMColourTrack") t.kind = Game::Track::kColour;
        else if (kind == "GMRealTrack") t.kind = Game::Track::kReal;
        else return fail("unknown track");
        values(t.name, t.own_name, t.traits, t.creation);
        if (t.kind != Game::Track::kGraphic) row("interpolation", t.interpolation);
        while (take("track")) track(t.tracks.emplace_back(), depth + 1);
        while (take("key")) {
            auto& k = t.keys.emplace_back();
            values(k.time, k.length, k.stretch, k.disabled);
            while (more()) {
                auto& channel = k.channels.emplace_back();
                get(channel.number);
                if (t.kind == Game::Track::kReal) get(channel.real);
                else if (t.kind == Game::Track::kColour) get(channel.colour);
                else get(channel.asset);
            }
        }
        row("end");
    }

    void sequences() {
        open("sequences");
        game_.sequences.clear();
        while (take("sequence")) {
            auto& q = game_.sequences.emplace_back();
            q.name = word();
            row("playback", q.playback, q.speed, q.speed_kind, q.length);
            row("origin", q.origin_x, q.origin_y);
            row("volume", q.volume);
            while (take("track")) track(q.tracks.emplace_back(), 0);
        }
    }

    Game& game_;
    Read read_;
    std::string path_;
    mutable std::string problem_;
    char* source_ = nullptr;
    std::vector<std::string_view> words_;
    size_t at_ = 0;
    int line_ = 0;
};

}  // namespace beyond
