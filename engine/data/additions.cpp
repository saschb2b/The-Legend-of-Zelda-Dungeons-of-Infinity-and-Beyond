#include "data/additions.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>
#include <utility>

#include "core/archive.h"
#include "core/format.h"
#include "core/zip.h"
#include "data/page_maker.h"

namespace beyond {

const std::string_view kBeforeVertexShader =
    "uniform mat4 gm_Matrices[5];\n"
    "#define MATRIX_VIEW 0\n"
    "#define MATRIX_PROJECTION 1\n"
    "#define MATRIX_WORLD 2\n"
    "#define MATRIX_WORLD_VIEW 3\n"
    "#define MATRIX_WORLD_VIEW_PROJECTION 4\n";
const std::string_view kBeforeFragmentShader =
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
    "precision highp float;\n"
    "#else\n"
    "precision mediump float;\n"
    "#endif\n"
    "uniform sampler2D gm_BaseTexture;\n";

namespace {

// Only the SDL flat renderer reloads a sheet from its PNG after dropping a texture.
#ifdef BEYOND_SDL_FLAT
constexpr bool kReadAgain = true;
#else
constexpr bool kReadAgain = false;
#endif

constexpr const char* kList = "additions.txt";
constexpr int kLargest = 16384;    // pixels of a side
constexpr int kFarthest = 1000000;  // of every other number

std::string quoted(std::string_view text) { return "\"" + std::string(text) + "\""; }

// A line of additions.txt without its comment.
struct Line {
    int number = 0;
    std::vector<std::string_view> words;
    std::vector<int32_t> frames{};  // original rectangles, resolved before any sprite changes
};

struct Addition {
    Line head;  // kind and name
    std::vector<Line> settings;
};

// Goes through additions.txt and changes the game. After the first problem it only keeps that. Numbers and names that are wrong
// or missing then read as 0 or as nothing, so that the rest of the line can go on.
class Adder {
public:
    Adder(Game& game, Bytes pack) : game_(game), pack_(pack) {}
    Adder(Game& game, uint64_t pack_size, Archive::Read pack_read) : game_(game), pack_size_(pack_size), pack_read_(std::move(pack_read)) {}

    bool run(std::string& error, const std::function<void()>& meanwhile);

private:
    std::vector<Addition> read_list(std::vector<uint8_t>& text);
    void read_original(Line& line);

    // Each looks at the settings of an entry, then puts it in.
    void sprite(const Addition& addition);
    void original(const Line& line, Game::Sprite& sprite);
    void picture(const Line& line, Game::Sprite& sprite, bool apart);
    void pictures(const Line& line, Game::Sprite& sprite, bool apart);
    void tileset(const Addition& addition);
    void tiles(const Line& line, const Game::Tileset& tileset);
    void sound(const Addition& addition);
    void sound_file(const Line& line, Game::Sound& sound);
    void shader(const Addition& addition);
    void object(const Addition& addition);
    void room(const Addition& addition);
    void loose_file(const Addition& addition);

    void wrong(const Line& line, const std::string& what) {
        if (problem_.empty()) problem_ = std::string(kList) + ":" + std::to_string(line.number) + ": " + what;
    }
    bool good() const { return problem_.empty(); }

    // A setting that a kind of entry can have.
    struct Setting {
        std::string_view name;
        size_t values = 0;
        bool needed = false;  // by a new entry
        bool many = false;    // whether it may stand there more than once
    };
    static constexpr size_t kAnyNumber = SIZE_MAX;
    void check(const Addition& addition, bool fresh, std::initializer_list<Setting> settings);

    // The values of a line: words[1] is the first one.
    double number(const Line& line, size_t place);
    int whole(const Line& line, size_t place, int lowest = -kFarthest, int highest = kFarthest);
    Bytes file(const Line& line, size_t place, bool keep = true);
    const Pixels& png(const Line& line);
    void keep_sheet(bool apart) {
        Game::Texture& sheet = game_.textures.back();
        sheet.apart = apart;
        if (kReadAgain) {
            sheet.file = png_file_;
            sheet.patches.clear();  // the empty margins of all its frames are known by now
        }
    }
    std::string_view shader_text(const Line& line, std::string_view before);

    // The number of an entry in a list, or -1.
    template <typename Entries>
    static int find(const Entries& entries, std::string_view name) {
        const auto is_it = [name](const auto& entry) { return entry.name == name; };
        const auto found = std::find_if(entries.begin(), entries.end(), is_it);
        return found == entries.end() ? -1 : static_cast<int>(found - entries.begin());
    }
    // The number of the entry that a line names. It is a mistake if there is none.
    template <typename Entries>
    int named(const Line& line, const Entries& entries) {
        const int number = find(entries, line.words[1]);
        if (number < 0) wrong(line, "there is no " + std::string(line.words[0]) + " " + std::string(line.words[1]) + " before this entry");
        return number;
    }
    // The entry that an addition changes, or a new one at the end of the list.
    template <typename Entry>
    Entry& entry(std::vector<Entry>& entries, const Addition& addition, bool& fresh) {
        const int number = find(entries, addition.head.words[1]);
        fresh = number < 0;
        if (!fresh) return entries[static_cast<size_t>(number)];
        entries.emplace_back();
        entries.back().name = addition.head.words[1];
        return entries.back();
    }

    struct Sheet {
        size_t left = 0;
        Pixels pixels;
    };
    Game& game_;
    std::vector<Sheet> sheets_;  // decode a borrowed sheet once, up to its last use
    Bytes pack_;
    uint64_t pack_size_ = 0;
    Archive::Read pack_read_;
    Archive archive_;
    Bytes png_file_;
    Pixels pixels_;  // of the last file that png has read
    std::string problem_;
};

// --- additions.txt ---------------------------------------------------------------------------------------------------------------

// Every word gets a 0 behind it, in the place of what separated it. So names can stay where they are.
std::vector<Addition> Adder::read_list(std::vector<uint8_t>& text) {
    std::vector<Addition> additions;
    text.push_back('\n');
    char* at = reinterpret_cast<char*>(text.data());
    char* const end = at + text.size();
    const auto is_space = [](char letter) { return letter == ' ' || letter == '\t' || letter == '\r'; };
    for (int number = 1; at < end; ++number) {
        char* const line_end = std::find(at, end, '\n');
        char* const words_end = std::find(at, line_end, '#');
        const bool begins = !is_space(*at);
        Line line{number, {}};
        while (true) {
            at = std::find_if_not(at, words_end, is_space);
            if (at == words_end) break;
            char* const word_end = std::find_if(at, words_end, is_space);
            line.words.emplace_back(at, static_cast<size_t>(word_end - at));
            at = word_end;
        }
        for (const std::string_view word : line.words) text[static_cast<size_t>(word.data() - reinterpret_cast<char*>(text.data())) + word.size()] = 0;
        at = line_end + 1;
        if (line.words.empty()) continue;
        if (begins && line.words.size() != 2) wrong(line, "expected a kind and a name");
        if (!begins && additions.empty()) wrong(line, "a setting before the first entry");
        if (!good()) return additions;
        if (begins) additions.push_back({std::move(line), {}});
        else {
            if (line.words[0] == "original" && additions.back().head.words[0] == "sprite") read_original(line);
            additions.back().settings.push_back(std::move(line));
        }
    }
    return additions;
}

// A sprite may borrow its own old pictures or those of one that the pack replaces first.
void Adder::read_original(Line& line) {
    if (line.words.size() < 3) return wrong(line, "original needs a sprite and frame numbers");
    const int source = find(game_.sprites, line.words[1]);
    if (source < 0) return wrong(line, "the original has no sprite " + std::string(line.words[1]));
    if (sheets_.empty()) sheets_.resize(game_.textures.size());
    const auto& pictures = game_.sprites[static_cast<size_t>(source)].pictures;
    for (size_t i = 2; i < line.words.size(); ++i) {
        const int frame = whole(line, i, 0, static_cast<int>(pictures.size()) - 1);
        if (!good()) return;
        const int32_t number = pictures[static_cast<size_t>(frame)];
        if (static_cast<size_t>(number) >= game_.texture_items.size()) return wrong(line, "missing original picture");
        const auto& item = game_.texture_items[static_cast<size_t>(number)];
        if (static_cast<size_t>(item.page) >= sheets_.size()) return wrong(line, "missing original sheet");
        ++sheets_[static_cast<size_t>(item.page)].left;
        line.frames.push_back(number);
    }
}

bool Adder::run(std::string& error, const std::function<void()>& meanwhile) {
    struct Kind {
        std::string_view name;
        void (Adder::*add)(const Addition& addition);
    };
    constexpr Kind kKinds[] = {{"sprite", &Adder::sprite}, {"tileset", &Adder::tileset}, {"sound", &Adder::sound}, {"shader", &Adder::shader},
                               {"object", &Adder::object}, {"room", &Adder::room},       {"file", &Adder::loose_file}};
    std::vector<uint8_t> text;
    const bool opened = pack_read_ ? archive_.open(pack_size_, pack_read_, error) : archive_.open(pack_, error);
    if (!opened) return false;
    const ArchiveEntry* const list = archive_.find(kList);
    if (!list) {
        error = std::string("it has no ") + kList;
        return false;
    }
    if (!archive_.read(*list, text, error)) return false;
    game_.made.push_back(std::move(text));
    const std::vector<Addition> additions = read_list(game_.made.back());
    for (size_t i = 0; i < additions.size() && good(); ++i) {
        const Line& head = additions[i].head;
        for (size_t before = 0; before < i; ++before) {
            if (additions[before].head.words == head.words) wrong(head, std::string(head.words[0]) + " " + std::string(head.words[1]) + " stands here twice");
        }
        const auto is_it = [&head](const Kind& kind) { return kind.name == head.words[0]; };
        const Kind* const kind = std::find_if(std::begin(kKinds), std::end(kKinds), is_it);
        if (kind == std::end(kKinds)) wrong(head, "there is no kind of entry " + quoted(head.words[0]));
        else if (good()) (this->*kind->add)(additions[i]);
        if (meanwhile) meanwhile();
    }
    if (!good()) error = problem_;
    return good();
}

// Finds settings that the kind does not have, that have a wrong number of values, stand there twice or are missing.
void Adder::check(const Addition& addition, bool fresh, std::initializer_list<Setting> settings) {
    std::vector<std::string_view> seen;
    for (const Line& line : addition.settings) {
        const std::string_view name = line.words[0];
        const auto is_it = [name](const Setting& setting) { return setting.name == name; };
        const Setting* const setting = std::find_if(settings.begin(), settings.end(), is_it);
        if (setting == settings.end()) return wrong(line, quoted(name) + " is no setting of a " + std::string(addition.head.words[0]));
        const size_t values = line.words.size() - 1;
        if (setting->values != values && setting->values != kAnyNumber) {
            return wrong(line, std::string(name) + " needs " + std::to_string(setting->values) + (setting->values == 1 ? " value" : " values"));
        }
        if (!setting->many && std::find(seen.begin(), seen.end(), name) != seen.end()) return wrong(line, std::string(name) + " stands here twice");
        seen.push_back(name);
    }
    for (const Setting& setting : settings) {
        if (!fresh || !setting.needed || std::find(seen.begin(), seen.end(), setting.name) != seen.end()) continue;
        wrong(addition.head, "a new " + std::string(addition.head.words[0]) + " needs " + quoted(setting.name));
    }
}

// Digits with a - in front and a point between them, if at all.
double Adder::number(const Line& line, size_t place) {
    const std::string_view word = line.words[place];
    const std::string_view digits = word.substr(word[0] == '-' ? 1 : 0);
    const size_t point = std::min(digits.find('.'), digits.size());
    const auto are_digits = [](std::string_view text) { return !text.empty() && text.find_first_not_of("0123456789") == text.npos; };
    bool found = are_digits(digits.substr(0, point)) && (point == digits.size() || are_digits(digits.substr(point + 1)));
    const double value = found ? whole_text_number(word, found) : 0;
    if (!found) wrong(line, quoted(word) + " is not a number");
    return found ? value : 0;
}

int Adder::whole(const Line& line, size_t place, int lowest, int highest) {
    const double value = number(line, place);
    if (!good()) return 0;
    if (value >= lowest && value <= highest && value == static_cast<int>(value)) return static_cast<int>(value);
    wrong(line, std::string(line.words[place]) + " is not a whole number from " + std::to_string(lowest) + " to " + std::to_string(highest));
    return 0;
}

// Check a file in the pack. Keep its bytes only if something in the game refers to them.
Bytes Adder::file(const Line& line, size_t place, bool keep) {
    const std::string_view name = line.words[place];
    const ArchiveEntry* const entry = archive_.find(name);
    std::string error;
    if (!entry) {
        wrong(line, "there is no file " + std::string(name) + " in the pack");
        return {};
    }
    if (entry->packed || pack_read_) {
        std::vector<uint8_t> contents;
        if (!archive_.read(*entry, contents, error)) wrong(line, error);
        if (!keep) return {};
        game_.made.push_back(std::move(contents));
        return {game_.made.back().data(), game_.made.back().size()};
    }
    // Pictures and sounds are not packed, so they can stay where they are.
    uint64_t at = 0;
    if (!archive_.find_contents(*entry, at, error)) {
        wrong(line, error);
        return {};
    }
    const Bytes contents = pack_.part(static_cast<size_t>(at), entry->size);
    if (crc32(contents) != entry->checksum) wrong(line, quoted(name) + " is damaged");
    return contents;
}

// The picture whose file is the last value of a line. An empty one if something is wrong with it.
const Pixels& Adder::png(const Line& line) {
    pixels_ = {};
    png_file_ = file(line, line.words.size() - 1);
    if (good() && !read_png(png_file_, pixels_)) wrong(line, std::string(line.words.back()) + " is not a PNG picture with 8 bits for each value");
    return pixels_;
}

// The complete text of a shader, out of its file and what stands before it.
std::string_view Adder::shader_text(const Line& line, std::string_view before) {
    const Bytes contents = file(line, 1);
    std::vector<uint8_t> text(before.begin(), before.end());
    if (contents.size > 0) text.insert(text.end(), contents.data, contents.data + contents.size);
    if (std::find(text.begin(), text.end(), 0) != text.end()) wrong(line, std::string(line.words[1]) + " is not a text");
    text.push_back(0);
    game_.made.push_back(std::move(text));
    return {reinterpret_cast<const char*>(game_.made.back().data()), game_.made.back().size() - 1};
}

// --- The kinds of entries --------------------------------------------------------------------------------------------------------

void Adder::sprite(const Addition& addition) {
    bool fresh = false, resized = false, boxed = false, apart = false, reuse = false;
    Game::Sprite& sprite = entry(game_.sprites, addition, fresh);
    check(addition, fresh, {{"size", 2, true}, {"origin", 2, true}, {"box", 4, true}, {"speed", 1}, {"slices", 9},
                            {"picture", 2, false, true}, {"pictures", 2}, {"original", kAnyNumber, false, true}, {"apart"}});
    for (const Line& line : addition.settings) {  // these first, because the pictures need them
        apart = apart || line.words[0] == "apart";
        reuse = reuse || line.words[0] == "original";
        if (!good() || line.words[0] != "size") continue;
        sprite.width = whole(line, 1, 1, kLargest);
        sprite.height = whole(line, 2, 1, kLargest);
        resized = true;
    }
    if (reuse) sprite.pictures.clear();
    const std::vector<int32_t> old = sprite.pictures;
    for (const Line& line : addition.settings) {
        if (!good()) return;
        const std::string_view setting = line.words[0];
        if (setting == "origin") {
            sprite.origin_x = whole(line, 1);
            sprite.origin_y = whole(line, 2);
        } else if (setting == "box") {
            sprite.left = whole(line, 1);
            sprite.top = whole(line, 2);
            sprite.right = whole(line, 3);
            sprite.bottom = whole(line, 4);
            boxed = true;
            if (sprite.right < sprite.left || sprite.bottom < sprite.top) wrong(line, "a box needs left, top, right and bottom, in this order");
        } else if (setting == "speed") {
            sprite.speed = static_cast<float>(number(line, 1));
            sprite.speed_kind = 0;
        } else if (setting == "slices") {
            Game::NineSlice& slices = sprite.nine_slice;
            int* const widths[] = {&slices.left, &slices.top, &slices.right, &slices.bottom};
            for (size_t i = 0; i < 4; ++i) *widths[i] = whole(line, 1 + i, 0, kLargest);
            for (size_t i = 0; i < 5; ++i) slices.modes[i] = whole(line, 5 + i, 0, 4);
            sprite.has_nine_slice = slices.enabled = true;
        } else if (setting == "original") {
            if (apart) return wrong(line, "original cannot use a texture apart");
            original(line, sprite);
        } else if (setting == "picture") {
            picture(line, sprite, apart);
        } else if (setting == "pictures") {
            if (reuse) return wrong(line, "pictures and original both set the whole animation");
            pictures(line, sprite, apart);
        }
    }
    if (sprite.pictures.empty()) wrong(addition.head, "a new sprite needs a picture");
    for (size_t i = 0; resized && i < old.size() && i < sprite.pictures.size(); ++i) {
        if (sprite.pictures[i] == old[i]) wrong(addition.head, "with another size it needs all " + std::to_string(old.size()) + " pictures");
    }
    if (!resized && !boxed) return;
    // The original's masks belong to its own pictures and box.
    sprite.separate_masks = sprite.mask_count = 0;
    sprite.masks = {};
}

// The original sheets are cropped. A replacement needs the same transparent edges as a PNG,
// both for rounding when stretched and for the light that the menu shader puts on its edges.
void Adder::original(const Line& line, Game::Sprite& sprite) {
    for (const int32_t number : line.frames) {
        const auto& item = game_.texture_items[static_cast<size_t>(number)];
        if (item.bound_width != sprite.width || item.bound_height != sprite.height) {
            return wrong(line, "the original picture has a different size from " + std::string(sprite.name));
        }
        const size_t page = static_cast<size_t>(item.page);
        Sheet& sheet = sheets_[page];
        if (sheet.pixels.rgba.empty() && !read_page(game_.textures[page], sheet.pixels)) return wrong(line, "cannot read the original sheet");
        const int frame = add_frame(game_, sheet.pixels, item);
        if (frame < 0) return wrong(line, "the original picture lies outside its frame or sheet");
        sprite.pictures.push_back(frame);
        if (--sheet.left == 0) sheet.pixels = {};
    }
}

void Adder::picture(const Line& line, Game::Sprite& sprite, bool apart) {
    const size_t count = sprite.pictures.size(), place = static_cast<size_t>(whole(line, 1, 0));
    if (place > count) wrong(line, "the next picture of " + std::string(sprite.name) + " has the number " + std::to_string(count));
    const Pixels& pixels = png(line);
    if (good() && (pixels.width != sprite.width || pixels.height != sprite.height)) {
        wrong(line, std::string(line.words[2]) + " does not have " + std::to_string(sprite.width) + " x " + std::to_string(sprite.height) + " pixels");
    }
    if (!good()) return;
    if (place == count) sprite.pictures.push_back(-1);
    const int page = add_sheet(game_, std::move(pixels_));
    sprite.pictures[place] = add_part(game_, page, 0, 0, sprite.width, sprite.height);
    keep_sheet(apart);
}

void Adder::pictures(const Line& line, Game::Sprite& sprite, bool apart) {
    const int count = whole(line, 1, 1), width = sprite.width, height = sprite.height;
    const Pixels& pixels = png(line);
    const int columns = pixels.width / width, rows = columns > 0 ? (count + columns - 1) / columns : 0;
    if (good() && (rows == 0 || pixels.width % width != 0 || pixels.height % height != 0 || pixels.height / height != rows)) {
        wrong(line, std::string(line.words[2]) + " does not hold " + std::to_string(count) + " pictures of " + std::to_string(width) + " x " +
                        std::to_string(height) + " pixels");
    }
    if (!good()) return;
    sprite.pictures.clear();
    const int page = apart || kReadAgain ? add_sheet(game_, std::move(pixels_)) : -1;
    for (int i = 0; i < count; ++i) {
        const int x = i % columns * width, y = i / columns * height;
        sprite.pictures.push_back(page >= 0 ? add_part(game_, page, x, y, width, height) : add_picture(game_, pixels, x, y, width, height));
    }
    if (page >= 0) keep_sheet(apart);
}

void Adder::tileset(const Addition& addition) {
    const int number = find(game_.tilesets, addition.head.words[1]);
    if (number < 0) return wrong(addition.head, "the original has no tile set " + std::string(addition.head.words[1]));
    check(addition, false, {{"tiles", kAnyNumber, false, true}});
    for (const Line& line : addition.settings) {
        if (good()) tiles(line, game_.tilesets[static_cast<size_t>(number)]);
    }
}

// The tiles stay on the page of their tile set, because one call draws many of them. There every tile has a border.
void Adder::tiles(const Line& line, const Game::Tileset& tileset) {
    if (line.words.size() < 3) return wrong(line, "tiles needs numbers and a file");
    const size_t count = line.words.size() - 2;
    const int width = tileset.tile_width, height = tileset.tile_height;
    const Pixels& pixels = png(line);
    const int columns = pixels.width / width, rows = pixels.height / height;
    if (good() && (pixels.width % width != 0 || pixels.height % height != 0 || static_cast<size_t>(columns) * static_cast<size_t>(rows) != count)) {
        wrong(line, std::string(line.words.back()) + " does not hold " + std::to_string(count) + " tiles of " + std::to_string(width) + " x " +
                        std::to_string(height) + " pixels");
    }
    const Game::TextureItem& item = game_.texture_items[static_cast<size_t>(tileset.picture)];
    const int full_width = width + 2 * tileset.border_x, full_height = height + 2 * tileset.border_y;
    for (int i = 0; i < static_cast<int>(count) && good(); ++i) {
        const int tile = whole(line, 1 + static_cast<size_t>(i), 0, tileset.tiles - 1);
        const int x = tile % tileset.columns * full_width - item.target_x, y = tile / tileset.columns * full_height - item.target_y;
        if (x < 0 || y < 0 || x + full_width > item.source_width || y + full_height > item.source_height) {
            wrong(line, "there is no place for tile " + std::to_string(tile) + " in the picture of " + std::string(tileset.name));
        }
        if (!good()) return;
        game_.textures[static_cast<size_t>(item.page)].patches.push_back(
            {item.source_x + x, item.source_y + y, with_border(pixels, i % columns * width, i / columns * height, width, height, tileset.border_x, tileset.border_y)});
    }
}

void Adder::sound(const Addition& addition) {
    bool fresh = false;
    Game::Sound& sound = entry(game_.sounds, addition, fresh);
    check(addition, fresh, {{"file", 1, true}, {"volume", 1}, {"group", 1}});
    for (const Line& line : addition.settings) {
        if (!good()) return;
        const std::string_view setting = line.words[0];
        if (setting == "file") {
            sound_file(line, sound);
        } else if (setting == "volume") {
            sound.volume = static_cast<float>(number(line, 1));
            if (sound.volume < 0) wrong(line, "a volume cannot be negative");
        } else if (setting == "group") {
            const auto found = std::find(game_.audio_groups.begin(), game_.audio_groups.end(), line.words[1]);
            if (found == game_.audio_groups.end()) wrong(line, "there is no group " + std::string(line.words[1]));
            sound.group = static_cast<int>(found - game_.audio_groups.begin());
        }
    }
}

void Adder::sound_file(const Line& line, Game::Sound& sound) {
    const Bytes contents = file(line, 1);
    const auto begins = [contents](const char* mark) { return contents.size > 4 && memcmp(contents.data, mark, 4) == 0; };
    const bool is_ogg = begins("OggS");
    if (!is_ogg && !begins("RIFF")) wrong(line, std::string(line.words[1]) + " is neither Ogg Vorbis nor WAV");
    // Everything else as GameMaker fills it for such files.
    sound.file = line.words[1].substr(line.words[1].rfind('/') + 1);
    sound.type = is_ogg ? std::string_view() : ".wav";
    sound.flags = is_ogg ? 102 : 101;
    sound.effects = 0;
    sound.pitch = 1;
    sound.seconds = 0;
    sound.file_group = 0;
    sound.data = static_cast<int>(game_.audio.size());
    game_.audio.push_back(contents);
}

void Adder::shader(const Addition& addition) {
    bool fresh = false;
    Game::Shader& shader = entry(game_.shaders, addition, fresh);
    check(addition, fresh, {{"vertex", 1, true}, {"fragment", 1, true}});
    shader.kind = 1;
    for (const Line& line : addition.settings) {
        if (!good()) return;
        if (line.words[0] == "fragment") {
            shader.fragment = shader_text(line, kBeforeFragmentShader);
            continue;
        }
        shader.vertex = shader_text(line, kBeforeVertexShader);
        shader.attributes.clear();
        for (const std::string_view attribute : {"in_Position", "in_Normal", "in_Colour", "in_TextureCoord"}) {
            if (shader.vertex.find(attribute) != shader.vertex.npos) shader.attributes.push_back(attribute);
        }
    }
}

void Adder::object(const Addition& addition) {
    bool fresh = false;
    Game::Object& object = entry(game_.objects, addition, fresh);
    check(addition, fresh, {{"sprite", 1}, {"parent", 1}, {"depth", 1}, {"persistent"}, {"solid"}, {"invisible"}});
    if (fresh) object.visible = true;
    for (const Line& line : addition.settings) {
        if (!good()) return;
        const std::string_view setting = line.words[0];
        if (setting == "sprite") object.sprite = named(line, game_.sprites);
        else if (setting == "parent") object.parent = named(line, game_.objects);
        else if (setting == "depth") object.depth = whole(line, 1);
        else if (setting == "persistent") object.persistent = true;
        else if (setting == "solid") object.solid = true;
        else if (setting == "invisible") object.visible = false;
    }
    // The way up through the parents must end.
    size_t steps = 0;
    for (int parent = object.parent; parent >= 0 && good(); parent = game_.objects[static_cast<size_t>(parent)].parent) {
        if (++steps > game_.objects.size()) wrong(addition.head, std::string(object.name) + " is its own parent");
    }
}

void Adder::room(const Addition& addition) {
    const int number = find(game_.rooms, addition.head.words[1]);
    if (number < 0) return wrong(addition.head, "the original has no room " + std::string(addition.head.words[1]));
    check(addition, false, {{"width", 1}, {"height", 1}, {"view", 7, false, true}});
    Game::Room& room = game_.rooms[static_cast<size_t>(number)];
    for (const Line& line : addition.settings) {
        if (!good()) return;
        if (line.words[0] == "width") {
            room.width = whole(line, 1, 1);
        } else if (line.words[0] == "height") {
            room.height = whole(line, 1, 1);
        } else {
            const int view = whole(line, 1, 0, static_cast<int>(room.views.size()) - 1);
            if (!good()) return;
            Game::View& changed = room.views[static_cast<size_t>(view)];
            changed.x = whole(line, 2);
            changed.y = whole(line, 3);
            changed.width = whole(line, 4, 1);
            changed.height = whole(line, 5, 1);
            changed.port_width = whole(line, 6, 1);
            changed.port_height = whole(line, 7, 1);
        }
    }
}

// Scripts and the program read it later, from Files.
void Adder::loose_file(const Addition& addition) {
    check(addition, false, {});
    // Files reads these by name from the archive. Discard the temporary inflation after checking it.
    file(addition.head, 1, false);
    if (good()) game_.added_files.emplace_back(addition.head.words[1]);
}

}  // namespace

bool add_additions(Bytes pack, Game& game, std::string& error, const std::function<void()>& meanwhile) { return Adder(game, pack).run(error, meanwhile); }

bool add_additions(uint64_t pack_size, Archive::Read pack_read, Game& game, std::string& error, const std::function<void()>& meanwhile) {
    return Adder(game, pack_size, std::move(pack_read)).run(error, meanwhile);
}

bool add_additions(std::vector<uint8_t> pack, Game& game, std::string& error) {
    game.pack = std::move(pack);
    return add_additions(Bytes{game.pack.data(), game.pack.size()}, game, error);
}

bool has_additions(const Game& game) {
    return std::any_of(game.objects.begin(), game.objects.end(), [](const Game::Object& object) { return object.name == "oNovaScreen"; });
}

}  // namespace beyond
