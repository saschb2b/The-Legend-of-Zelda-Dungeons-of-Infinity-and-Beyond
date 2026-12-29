// Tries the reader of the game file.
//
//   test_data_game REFERENCE            reads every game file and sound file of the reference folder (docs/TESTS.md), and
//                                       damaged copies of one. Build with -DBEYOND_CHECKS=ON to notice wrong memory
//   test_data_game damage GAME ROUNDS   the same with more damaged copies of one file. Says why each was refused
//   test_data_game base GAME TABLES PACK     compare both readers, also with additions and compiled scripts
//   test_data_game time GAME            how long the start takes
//
// These are for tests/data_compare.py, which compares them with what tools/gamefile.py reads:
//
//   test_data_game json GAME OUT [PACK]      everything as text, in the form of gamefile.py. With our additions if there is a pack
//   test_data_game pages GAME FOLDER [PACK]  the pixels of every texture page
//   test_data_game sounds FILE               where the sounds of an audiogroupN.dat lie
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <string>

#include "core/png.h"
#include "data/additions.h"
#include "data/base_tables.h"
#include "data/game.h"
#include "data/media.h"
#include "tests/files.h"
#ifdef BEYOND_SCRIPTS
#include "script/native_code.h"
#endif

using namespace beyond;

namespace {

class Json {
public:
    explicit Json(FILE* out) : out_(out) {}

    // A list or a struct with whatever `inside` writes.
    template <typename Inside>
    void list(const char* name, Inside inside) { group(name, '[', ']', inside); }
    template <typename Inside>
    void entry(const char* name, Inside inside) { group(name, '{', '}', inside); }

    void put(const char* name, bool value) { begin(name), fputs(value ? "1" : "0", out_); }
    void put(const char* name, int value) { begin(name), fprintf(out_, "%d", value); }
    void put(const char* name, uint32_t value) { begin(name), fprintf(out_, "%u", value); }
    void put(const char* name, int64_t value) { begin(name), fprintf(out_, "%lld", static_cast<long long>(value)); }
    void put(const char* name, float value) { begin(name), fprintf(out_, "%.17g", static_cast<double>(value)); }
    void put(const char* name, std::string_view value) {
        begin(name);
        if (value.data() == nullptr) {
            fputs("null", out_);
            return;
        }
        fputc('"', out_);
        for (const char character : value) {
            if (static_cast<uint8_t>(character) < 32 || character == '"' || character == '\\') fprintf(out_, "\\u%04x", character);
            else fputc(character, out_);
        }
        fputc('"', out_);
    }
    template <typename Values>
    void values(const char* name, const Values& values) {
        list(name, [&] {
            for (const auto& value : values) put(nullptr, value);
        });
    }

private:
    void begin(const char* name) {
        if (!first_) fputc(',', out_);
        first_ = false;
        if (name) fprintf(out_, "\"%s\":", name);
    }
    template <typename Inside>
    void group(const char* name, char open, char close, Inside inside) {
        begin(name);
        fputc(open, out_);
        first_ = true;
        inside();
        fputc(close, out_);
        first_ = false;
    }

    FILE* out_;
    bool first_ = true;
};

// The address of some bytes in the file.
uint32_t address(const Game& game, const uint8_t* data) { return data ? static_cast<uint32_t>(data - game.file.data()) : 0; }

void put_pictures(Json& json, const Game& game) {
    json.list("texture_items", [&] {
        for (const Game::TextureItem& t : game.texture_items) json.entry(nullptr, [&] {
            json.put("source_x", t.source_x), json.put("source_y", t.source_y);
            json.put("source_width", t.source_width), json.put("source_height", t.source_height);
            json.put("target_x", t.target_x), json.put("target_y", t.target_y);
            json.put("target_width", t.target_width), json.put("target_height", t.target_height);
            json.put("bound_width", t.bound_width), json.put("bound_height", t.bound_height), json.put("page", t.page);
            json.put("empty_left", t.empty_left), json.put("empty_top", t.empty_top);
            json.put("empty_right", t.empty_right), json.put("empty_bottom", t.empty_bottom);
        });
    });
    json.list("textures", [&] {
        for (const Game::Texture& t : game.textures) json.entry(nullptr, [&] {
            const uint32_t start = address(game, t.file.data);
            json.put("width", t.width), json.put("height", t.height), json.put("start", start);
            json.put("end", start + static_cast<uint32_t>(t.file.size));
        });
    });
    json.list("sprites", [&] {
        for (const Game::Sprite& s : game.sprites) json.entry(nullptr, [&] {
            json.put("name", s.name), json.put("width", s.width), json.put("height", s.height);
            json.put("left", s.left), json.put("right", s.right), json.put("bottom", s.bottom), json.put("top", s.top);
            json.put("transparent", s.transparent), json.put("smooth", s.smooth), json.put("preload", s.preload);
            json.put("box_mode", s.box_mode), json.put("separate_masks", s.separate_masks);
            json.put("origin_x", s.origin_x), json.put("origin_y", s.origin_y);
            json.put("speed", s.speed), json.put("speed_kind", s.speed_kind);
            if (s.has_nine_slice) json.entry("nine_slice", [&] {
                const Game::NineSlice& n = s.nine_slice;
                json.put("left", n.left), json.put("top", n.top), json.put("right", n.right), json.put("bottom", n.bottom);
                json.put("enabled", n.enabled), json.values("modes", n.modes);
            });
            json.values("pictures", s.pictures);
            json.put("masks", s.mask_count), json.put("masks_at", address(game, s.masks.data));
            json.put("masks_size", static_cast<uint32_t>(s.masks.size));
        });
    });
    json.list("tilesets", [&] {
        for (const Game::Tileset& t : game.tilesets) json.entry(nullptr, [&] {
            json.put("name", t.name), json.put("picture", t.picture), json.put("tile_width", t.tile_width), json.put("tile_height", t.tile_height);
            json.put("border_x", t.border_x), json.put("border_y", t.border_y), json.put("columns", t.columns), json.put("frames", t.frames);
            json.put("tiles", t.tiles), json.put("sprite", t.sprite), json.put("frame_length_us", t.frame_length_us);
            json.values("tile_ids", t.tile_ids);
        });
    });
    json.list("fonts", [&] {
        for (const Game::Font& f : game.fonts) json.entry(nullptr, [&] {
            json.put("name", f.name), json.put("face", f.face), json.put("size", f.size), json.put("bold", f.bold), json.put("italic", f.italic);
            json.put("first", f.first), json.put("last", f.last), json.put("picture", f.picture);
            json.put("scale_x", f.scale_x), json.put("scale_y", f.scale_y), json.put("ascender_offset", f.ascender_offset);
            json.put("ascender", f.ascender), json.put("sdf_spread", f.sdf_spread), json.put("line_height", f.line_height);
            json.list("glyphs", [&] {
                for (const Game::Glyph& g : f.glyphs) json.entry(nullptr, [&] {
                    json.put("character", g.character), json.put("x", g.x), json.put("y", g.y), json.put("width", g.width);
                    json.put("height", g.height), json.put("shift", g.shift), json.put("offset", g.offset);
                    json.list("kerning", [&] {
                        for (const Game::Kerning& k : g.kerning) json.values(nullptr, std::vector<int>{k.character, k.amount});
                    });
                });
            });
        });
    });
    json.list("shaders", [&] {
        for (const Game::Shader& s : game.shaders) json.entry(nullptr, [&] {
            json.put("name", s.name), json.put("kind", s.kind), json.put("vertex", s.vertex), json.put("fragment", s.fragment);
            json.values("attributes", s.attributes);
        });
    });
    json.list("filters", [&] {
        for (const Game::Filter& f : game.filters) json.entry(nullptr, [&] { json.put("name", f.name), json.put("definition", f.definition); });
    });
}

void put_layer(Json& json, const Game::Layer& l) {
    json.put("name", l.name), json.put("id", l.id), json.put("kind", static_cast<int>(l.kind)), json.put("depth", l.depth);
    json.put("x", l.x), json.put("y", l.y), json.put("speed_x", l.speed_x), json.put("speed_y", l.speed_y), json.put("visible", l.visible);
    json.put("effect_enabled", l.effect_enabled), json.put("effect", l.effect);
    json.list("properties", [&] {
        for (const Game::Property& p : l.properties) json.list(nullptr, [&] {
            json.put(nullptr, p.kind), json.put(nullptr, p.name), json.put(nullptr, p.value);
        });
    });
    if (l.kind == Game::Layer::kInstances) json.values("instances", l.instances);
    if (l.kind == Game::Layer::kTiles) {
        json.put("tileset", l.tileset), json.put("columns", l.columns), json.put("rows", l.rows), json.values("tiles", l.tiles);
    }
    if (l.kind == Game::Layer::kBackground) json.entry("background", [&] {
        const Game::Background& b = l.background;
        json.put("visible", b.visible), json.put("foreground", b.foreground), json.put("sprite", b.sprite), json.put("tile_x", b.tile_x);
        json.put("tile_y", b.tile_y), json.put("stretch", b.stretch), json.put("colour", b.colour), json.put("first", b.first);
        json.put("speed", b.speed), json.put("speed_kind", b.speed_kind);
    });
    if (l.kind == Game::Layer::kSprites) json.list("sprites", [&] {
        for (const Game::LayerSprite& s : l.sprites) json.entry(nullptr, [&] {
            json.put("name", s.name), json.put("sprite", s.sprite), json.put("x", s.x), json.put("y", s.y), json.put("scale_x", s.scale_x);
            json.put("scale_y", s.scale_y), json.put("colour", s.colour), json.put("speed", s.speed), json.put("speed_kind", s.speed_kind);
            json.put("picture", s.picture), json.put("angle", s.angle);
        });
    });
}

void put_track(Json& json, const Game::Track& t) {
    const char* const kinds[] = {"GMGraphicTrack", "GMSpriteFramesTrack", "GMInstanceTrack", "GMAudioTrack", "GMRealTrack", "GMColourTrack"};
    json.put("kind", std::string_view(kinds[t.kind])), json.put("name", t.name), json.put("own_name", t.own_name);
    json.put("traits", t.traits), json.put("creation", t.creation);
    json.list("tracks", [&] {
        for (const Game::Track& inner : t.tracks) json.entry(nullptr, [&] { put_track(json, inner); });
    });
    if (t.kind == Game::Track::kReal || t.kind == Game::Track::kColour) json.put("interpolation", t.interpolation);
    json.list("keys", [&] {
        for (const Game::Key& k : t.keys) json.entry(nullptr, [&] {
            json.put("time", k.time), json.put("length", k.length), json.put("stretch", k.stretch), json.put("disabled", k.disabled);
            json.entry("channels", [&] {
                for (const Game::Channel& c : k.channels) {
                    const std::string name = std::to_string(c.number);
                    if (t.kind == Game::Track::kReal) json.put(name.c_str(), c.real);
                    else if (t.kind == Game::Track::kColour) json.put(name.c_str(), c.colour);
                    else if (t.kind == Game::Track::kAudio) json.values(name.c_str(), std::vector<int>{c.asset, 0, c.mode});
                    else json.put(name.c_str(), c.asset);
                }
            });
        });
    });
}

void put_world(Json& json, const Game& game) {
    json.list("sounds", [&] {
        for (const Game::Sound& s : game.sounds) json.entry(nullptr, [&] {
            json.put("name", s.name), json.put("flags", s.flags), json.put("type", s.type), json.put("file", s.file), json.put("effects", s.effects);
            json.put("volume", s.volume), json.put("pitch", s.pitch), json.put("group", s.group), json.put("data", s.data);
            json.put("seconds", s.seconds);
            if (s.file_group != s.group) json.put("file_group", s.file_group);
        });
    });
    json.values("audio_groups", game.audio_groups);
    json.list("audio", [&] {
        for (const Bytes a : game.audio) {
            // One of the additions has its place in the pack, and a 1 behind it.
            const auto place = reinterpret_cast<uintptr_t>(a.data) - reinterpret_cast<uintptr_t>(game.pack.data());
            const uint32_t size = static_cast<uint32_t>(a.size);
            if (place < game.pack.size()) json.values(nullptr, std::vector<uint32_t>{static_cast<uint32_t>(place), size, 1});
            else json.values(nullptr, std::vector<uint32_t>{address(game, a.data), size});
        }
    });
    json.list("objects", [&] {
        for (const Game::Object& o : game.objects) json.entry(nullptr, [&] {
            json.put("name", o.name), json.put("sprite", o.sprite), json.put("visible", o.visible), json.put("managed", o.managed);
            json.put("solid", o.solid), json.put("depth", o.depth), json.put("persistent", o.persistent), json.put("parent", o.parent);
            json.put("mask", o.mask), json.put("physics", o.physics);
            json.list("events", [&] {
                for (const Game::Event& e : o.events) json.values(nullptr, std::vector<int>{e.kind, e.number, e.code});
            });
        });
    });
    json.list("rooms", [&] {
        for (const Game::Room& r : game.rooms) json.entry(nullptr, [&] {
            json.put("name", r.name), json.put("width", r.width), json.put("height", r.height), json.put("persistent", r.persistent);
            json.put("background", r.background), json.put("draw_background", r.draw_background), json.put("code", r.code), json.put("flags", r.flags);
            json.list("views", [&] {
                for (const Game::View& v : r.views) json.entry(nullptr, [&] {
                    json.put("enabled", v.enabled), json.put("x", v.x), json.put("y", v.y), json.put("width", v.width), json.put("height", v.height);
                    json.put("port_x", v.port_x), json.put("port_y", v.port_y), json.put("port_width", v.port_width);
                    json.put("port_height", v.port_height), json.put("border_x", v.border_x), json.put("border_y", v.border_y);
                    json.put("speed_x", v.speed_x), json.put("speed_y", v.speed_y), json.put("object", v.object);
                });
            });
            json.list("instances", [&] {
                for (const Game::Instance& i : r.instances) json.entry(nullptr, [&] {
                    json.put("x", i.x), json.put("y", i.y), json.put("object", i.object), json.put("id", i.id), json.put("code", i.code);
                    json.put("scale_x", i.scale_x), json.put("scale_y", i.scale_y), json.put("image_speed", i.image_speed);
                    json.put("image_index", i.image_index), json.put("colour", i.colour), json.put("angle", i.angle), json.put("pre_code", i.pre_code);
                });
            });
            json.list("layers", [&] {
                for (const Game::Layer& l : r.layers) json.entry(nullptr, [&] { put_layer(json, l); });
            });
        });
    });
    json.list("paths", [&] {
        for (const Game::Path& p : game.paths) json.entry(nullptr, [&] {
            json.put("name", p.name), json.put("smooth", p.smooth), json.put("closed", p.closed), json.put("precision", p.precision);
            json.list("points", [&] {
                for (const Game::Point& q : p.points) json.values(nullptr, std::vector<float>{q.x, q.y, q.speed});
            });
        });
    });
    json.list("sequences", [&] {
        for (const Game::Sequence& s : game.sequences) json.entry(nullptr, [&] {
            json.put("name", s.name), json.put("playback", s.playback), json.put("speed", s.speed), json.put("speed_kind", s.speed_kind);
            json.put("length", s.length), json.put("origin_x", s.origin_x), json.put("origin_y", s.origin_y), json.put("volume", s.volume);
            json.list("tracks", [&] {
                for (const Game::Track& t : s.tracks) json.entry(nullptr, [&] { put_track(json, t); });
            });
        });
    });
}

void put_scripts(Json& json, const Game& game) {
    json.values("strings", game.strings);
    json.list("codes", [&] {
        for (const Game::Code& c : game.codes) json.entry(nullptr, [&] {
            json.put("name", c.name), json.put("start", c.start), json.put("size", c.size), json.put("locals", c.locals);
            json.put("arguments", c.arguments), json.put("flag", c.flag), json.put("offset", c.offset);
            json.put("bytecode", address(game, c.bytecode.data));
        });
    });
    json.list("variables", [&] {
        for (const Game::Variable& v : game.variables) json.entry(nullptr, [&] {
            json.put("name", v.name), json.put("scope", v.scope), json.put("id", v.id), json.put("uses", v.uses), json.put("first", v.first);
        });
    });
    json.list("functions", [&] {
        for (const Game::Function& f : game.functions) json.entry(nullptr, [&] {
            json.put("name", f.name), json.put("uses", f.uses), json.put("first", f.first);
        });
    });
    json.list("scripts", [&] {
        for (const Game::Script& s : game.scripts) json.entry(nullptr, [&] {
            json.put("name", s.name), json.put("code", s.code), json.put("constructor", s.constructor);
        });
    });
    json.values("start_codes", game.start_codes);
    // Every address that names a variable or a function.
    json.list("references", [&] {
        for (size_t at = 0; at < game.file.size(); at += 4) {
            const int variable = game.variable_at(at), function = game.function_at(at);
            if (variable < 0 && function < 0) continue;
            json.values(nullptr, std::vector<int>{static_cast<int>(at), variable, function});
        }
    });
}

void put_game(const Game& game, FILE* out, bool complete) {
    Json json(out);
    json.entry(nullptr, [&] {
        json.entry("general", [&] {
            const Game::General& g = game.general;
            if (complete) json.put("last_instance", g.last_instance);
            json.put("bytecode", g.bytecode), json.put("name", g.name), json.values("version", g.version);
            json.values("window", std::vector<int>{g.window_width, g.window_height});
            json.put("display_name", g.display_name), json.values("room_order", g.room_order), json.put("steps_per_second", g.steps_per_second);
        });
        put_pictures(json, game);
        put_world(json, game);
        put_scripts(json, game);
    });
}

bool write_json(const Game& game, const char* path) {
    FILE* out = fopen(path, "wb");
    if (!out) return false;
    put_game(game, out, false);
    return fclose(out) == 0;
}

// Both games hold the same file and pack, so addresses relative to them compare the byte spans, too.
// Compare the text directly to catch negative zero as well as a changed number or order.
bool same_game(const char* stage, const Game& original, const Game& tables) {
    if (original.file != tables.file || original.pack != tables.pack || original.added_files != tables.added_files ||
        original.first_code != tables.first_code || original.references != tables.references || original.textures.size() != tables.textures.size()) return false;
    for (size_t i = 0; i < original.textures.size(); ++i) {
        const auto& left = original.textures[i];
        const auto& right = tables.textures[i];
        if (left.apart != right.apart || left.patches.size() != right.patches.size()) return false;
        for (size_t j = 0; j < left.patches.size(); ++j) {
            const auto& x = left.patches[j];
            const auto& y = right.patches[j];
            if (x.x != y.x || x.y != y.y || x.pixels.width != y.pixels.width || x.pixels.height != y.pixels.height || x.pixels.rgba != y.pixels.rgba) return false;
        }
    }
    FILE* a = tmpfile();
    FILE* b = tmpfile();
    if (!a || !b) {
        if (a) fclose(a);
        if (b) fclose(b);
        return false;
    }
    put_game(original, a, true);
    put_game(tables, b, true);
    bool same = fflush(a) == 0 && fflush(b) == 0 && !ferror(a) && !ferror(b);
    rewind(a);
    rewind(b);
    size_t at = 0;
    while (same) {
        char left[8192], right[8192];
        const size_t n = fread(left, 1, sizeof left, a), m = fread(right, 1, sizeof right, b);
        if (n != m || memcmp(left, right, n) != 0) {
            size_t i = 0;
            while (i < std::min(n, m) && left[i] == right[i]) ++i;
            printf("%s: first difference at byte %zu\n", stage, at + i);
            same = false;
        }
        if (!n) break;
        at += n;
    }
    same = same && !ferror(a) && !ferror(b);
    fclose(a);
    fclose(b);
    if (same) printf("%s: %zu bytes compared, 0 differences\n", stage, at);
    return same;
}

// Exercise the actual startup reader without giving it any code, rooms or other tables from the game file.
bool media_only(Bytes original, Bytes pack) {
    size_t count = 0, total = 0;
    bool damage = false;
    const auto read = [&](uint64_t at, uint8_t* to, size_t size) {
        if (at > original.size || !original.has(static_cast<size_t>(at), size)) return false;
        ++count;
        total += size;
        std::copy_n(original.data + at, size, to);
        if (damage && size) to[size - 1] ^= 1;
        return true;
    };
    Game game;
    std::string error;
    if (!load_tables(pack, read, original.size, game, error)) {
        puts(error.c_str());
        return false;
    }
    printf("Read %zu parts of game.droid, %zu bytes\n", count, total);
    if (count != 49 || total != 1409796 || !game.from_tables || !game.file.empty()) return false;
    damage = true;
    Game damaged;
    return !load_tables(pack, read, original.size, damaged, error) && error.find("different file or mask") != error.npos;
}

bool compare_base(const char* file, const char* folder, const char* pack) {
    Game original, tables;
    std::string error;
    if (!load_game(file, original, error) || !load_game(file, tables, error)) {
        puts(error.c_str());
        return false;
    }
    const auto read = [&](const std::string& path, std::vector<uint8_t>& data) {
        data = read_file(std::string(folder) + "/" + path);
        return !data.empty();
    };
    if (!BaseTables(tables, read).read(error)) {
        puts(error.c_str());
        return false;
    }
    if (!same_game("Original tables", original, tables)) return false;
    const auto packed = read_file(pack);
    if (!media_only(original.bytes(), {packed.data(), packed.size()})) return false;
    for (Game* game : {&original, &tables}) {
        if (!add_additions(read_file(pack), *game, error)) {
            puts(error.c_str());
            return false;
        }
    }
    if (!same_game("With additions", original, tables)) return false;
#ifdef BEYOND_SCRIPTS
    if (!join(game_scripts, original, error) || !join(game_scripts, tables, error)) {
        puts(error.c_str());
        return false;
    }
    return same_game("With compiled scripts", original, tables);
#else
    puts("No compiled scripts in this build");
    return true;
#endif
}

bool write_pages(const Game& game, const std::string& folder) {
    for (size_t i = 0; i < game.textures.size(); ++i) {
        Pixels pixels;
        if (!read_page(game.textures[i], pixels) || !write_file(folder + "/" + std::to_string(i) + ".rgba", pixels.rgba)) return false;
    }
    return true;
}

bool list_sounds(const char* path) {
    const std::vector<uint8_t> file = read_file(path);
    std::vector<Bytes> sounds;
    std::string error;
    if (!read_audio_group(view(file), sounds, error)) return printf("%s: %s\n", path, error.c_str()), false;
    for (const Bytes sound : sounds) printf("%zu %zu\n", static_cast<size_t>(sound.data - file.data()), sound.size);
    return true;
}

bool measure(const char* path) {
    double best_file = 1e9, best_pages = 1e9;
    size_t pixels = 0;
    for (int round = 0; round < 20; ++round) {
        const auto start = std::chrono::steady_clock::now();
        Game game;
        std::string error;
        if (!load_game(path, game, error)) return printf("%s\n", error.c_str()), false;
        const auto middle = std::chrono::steady_clock::now();
        std::vector<Pixels> pages(game.textures.size());
        pixels = 0;
        for (size_t i = 0; i < pages.size(); ++i) {
            if (!read_png(game.textures[i].file, pages[i])) return false;
            pixels += pages[i].rgba.size() / 4;
        }
        const auto end = std::chrono::steady_clock::now();
        best_file = std::min(best_file, std::chrono::duration<double, std::milli>(middle - start).count());
        best_pages = std::min(best_pages, std::chrono::duration<double, std::milli>(end - middle).count());
    }
    printf("%.1f ms for the file, %.1f ms for the %zu pixels of its texture pages (best of 20)\n", best_file, best_pages, pixels);
    return true;
}

// --- Damaged files ------------------------------------------------------------------------------------------------------
// Each must be refused with a reason, or read and then be complete. Nothing may touch memory that it should not touch.

// Changes one or a few places between `at` and `at + size`.
void damage(std::vector<uint8_t>& file, size_t at, size_t size, TestDice& dice) {
    for (size_t changes = dice.below(2) ? 1 : 1 + dice.below(20); changes > 0; --changes) {
        const size_t place = at + dice.below(size);
        const uint32_t values[] = {0, 1, 0xFFFFFFFF, 0x7FFFFFFF, 0x80000000, static_cast<uint32_t>(dice.below(file.size())), dice.roll()};
        if (dice.below(2)) memcpy(file.data() + std::min(place / 4 * 4, file.size() - 4), &values[dice.below(7)], 4);
        else file[place] = static_cast<uint8_t>(dice.roll());
    }
}

void read_damaged_games(const std::string& path, int rounds, bool say_why, Failures& failures) {
    const std::vector<uint8_t> whole = read_file(path);
    if (!failures.check(view(whole).has(0, 16), path + " is not there")) return;
    struct Part {
        size_t at, size;
    };
    std::vector<Part> parts;  // the contents of the chunks, so that small ones are hit as often as large ones
    for (size_t at = 8; view(whole).has(at, 8);) {
        const size_t size = view(whole).u32(at + 4);
        if (size > 0) parts.push_back({at + 8, size});
        at += 8 + size;
    }

    TestDice dice;
    int refused = 0;
    for (int round = 0; round < rounds; ++round) {
        std::vector<uint8_t> file = whole;
        if (round % 8 == 0) {  // cut off, half of the times with a size at the beginning that is right again
            file.resize(8 + dice.below(whole.size() - 8));
            const uint32_t size = static_cast<uint32_t>(file.size() - 8);
            if (round % 16 == 0) memcpy(file.data() + 4, &size, 4);
        } else {
            const Part part = parts[dice.below(parts.size())];
            if (round % 8 == 1) damage(file, part.at - 8, 8, dice);  // its name and size
            else damage(file, part.at, dice.below(2) ? std::min<size_t>(part.size, 4096) : part.size, dice);  // lists stand first
        }
        Game game;
        std::string error;
        if (load_game(std::move(file), game, error)) {
            failures.check(write_json(game, "/dev/null"), "round " + std::to_string(round) + " cannot be written");  // looks at everything
            continue;
        }
        ++refused;
        failures.check(!error.empty(), "round " + std::to_string(round) + " was refused without a reason");
        if (say_why) printf("%s\n", error.c_str());
    }
    printf("%d damaged games, %d of them refused\n", rounds, refused);
}

// Checksums guard everything that matters in a picture. So if a damaged one is read at all, it must look the same.
void read_damaged_pages(const Game& game, int rounds, Failures& failures) {
    TestDice dice;
    int refused = 0;
    for (int round = 0; round < rounds; ++round) {
        const Bytes page = game.textures[dice.below(game.textures.size())].file;
        std::vector<uint8_t> file(page.data, page.data + page.size);
        if (round % 4 == 0) file.resize(dice.below(file.size()));
        else damage(file, 0, dice.below(2) ? std::min<size_t>(file.size(), 1024) : file.size(), dice);
        Pixels damaged, right;
        if (!read_png(view(file), damaged)) ++refused;
        else failures.check(read_png(page, right) && right.rgba == damaged.rgba, "a damaged page looks different in round " + std::to_string(round));
    }
    printf("%d damaged pages, %d of them refused\n", rounds, refused);
}

void read_damaged_sounds(const std::vector<uint8_t>& whole, int rounds, Failures& failures) {
    TestDice dice;
    int refused = 0;
    for (int round = 0; round < rounds; ++round) {
        std::vector<uint8_t> file = whole;
        if (round % 4 == 0) file.resize(dice.below(file.size()));
        else damage(file, 0, 1024, dice);
        std::vector<Bytes> sounds;
        std::string error;
        if (!read_audio_group(view(file), sounds, error)) {
            ++refused;
            failures.check(!error.empty() && sounds.empty(), "sounds were refused without a reason in round " + std::to_string(round));
        }
        for (const Bytes sound : sounds) {
            const bool inside = sound.size == 0 || (sound.data >= file.data() && sound.data + sound.size <= file.data() + file.size());
            failures.check(inside, "a sound lies outside of its file in round " + std::to_string(round));
        }
    }
    printf("%d damaged files with sounds, %d of them refused\n", rounds, refused);
}

// --- Everything in the reference folder ---------------------------------------------------------------------------------
void read_reference(const std::string& reference, Failures& failures) {
    const std::string folder = reference + "/game/";
    if (!has_file(folder + "game.droid")) {
        printf("no game file in %s, nothing to read\n", folder.c_str());
        return;
    }
    for (const char* name : {"game", "oracle", "pictures", "runtime-tests", "stage", "trace"}) {
        const std::string path = folder + name + ".droid";
        if (!has_file(path)) continue;
        Game game;
        std::string error;
        if (!failures.check(load_game(path, game, error), error)) continue;
        for (const Game::Texture& texture : game.textures) {
            Pixels pixels;
            const bool good = read_png(texture.file, pixels) && pixels.width == texture.width && pixels.height == texture.height;
            failures.check(good, std::string("a texture page of ") + name);
        }
        // A sound of a group in another file must be there.
        std::vector<size_t> counts = {game.audio.size()};
        for (size_t group = 1; group < game.audio_groups.size(); ++group) {
            const std::vector<uint8_t> file = read_file(folder + "audiogroup" + std::to_string(group) + ".dat");
            std::vector<Bytes> sounds;
            failures.check(read_audio_group(view(file), sounds, error), "audiogroup" + std::to_string(group) + ".dat: " + error);
            counts.push_back(sounds.size());
        }
        for (const Game::Sound& sound : game.sounds) {
            const bool good = sound.data >= 0 && static_cast<size_t>(sound.data) < counts[static_cast<size_t>(sound.file_group)];
            failures.check(good, "the sound " + std::string(sound.name) + " of " + name + " has no file");
        }
        printf("%s: %zu objects, %zu sprites, %zu pages, %zu sounds, %zu scripts\n", name, game.objects.size(), game.sprites.size(),
               game.textures.size(), game.sounds.size(), game.codes.size());
    }

    Game game;
    std::string error;
    failures.check(!load_game(folder, game, error) && !error.empty(), "a folder was read as a game file");
    failures.check(!load_game(folder + "nothing.droid", game, error) && !error.empty(), "a missing file was read as a game file");
    read_damaged_games(folder + "game.droid", 100, false, failures);
    if (load_game(folder + "game.droid", game, error)) read_damaged_pages(game, 200, failures);
    read_damaged_sounds(read_file(folder + "audiogroup1.dat"), 200, failures);
}

}  // namespace

int main(int count, char** arguments) {
    Failures failures;
    const std::string mode = count > 1 ? arguments[1] : "";
    if (count == 2) {
        read_reference(mode, failures);
    } else if (count == 5 && mode == "base") {
        return compare_base(arguments[2], arguments[3], arguments[4]) ? 0 : 1;
    } else if (count == 3 && mode == "time") {
        failures.check(measure(arguments[2]), "time");
    } else if (count == 3 && mode == "sounds") {
        return list_sounds(arguments[2]) ? 0 : 1;
    } else if (count == 4 && mode == "damage") {
        read_damaged_games(arguments[2], atoi(arguments[3]), true, failures);
    } else if ((count == 4 || count == 5) && (mode == "json" || mode == "pages")) {
        Game game;
        std::string error;
        if (failures.check(load_game(arguments[2], game, error) && (count == 4 || add_additions(read_file(arguments[4]), game, error)), error)) {
            failures.check(mode == "json" ? write_json(game, arguments[3]) : write_pages(game, arguments[3]), "cannot write it");
        }
    }
    if (count == 2 || mode == "damage") printf("%d failures\n", failures.count);
    return failures.count ? 1 : 0;
}
