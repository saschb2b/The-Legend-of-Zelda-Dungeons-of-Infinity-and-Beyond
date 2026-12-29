// The player's game file as plain structs. load_game fills them once at the start, then add_additions (data/additions.h) puts in
// what our version adds. Nothing changes them afterwards.
//
// Lists and fields have the names of tools/gamefile.py, which describes the file exactly. An entry's place in its list is
// the number that the scripts know it by: sprite 5 is game.sprites[5]. The structs stand inside of Game, so that other
// folders can have a Sprite, Layer, Instance or Function of their own.
//
// The Game owns the bytes of the file and of the additions. Every text and every Bytes in it points into them and lives as long as
// the Game. It can be moved, not copied. A text that the file leaves out has data() == nullptr and is empty. After every other
// text stands a 0, so its data() is also a C string.
//
// load_game checks every number that means an entry of another list, also the ids and tiles of layers: it is there, or the
// number is negative for none. Only for the sounds of other files that is left to the caller, see Sound::data. Sizes that
// others divide by are not 0. So a damaged file ends with an error at the start and not with a crash later on.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/bytes.h"
#include "core/png.h"

namespace beyond {

struct Game {
    bool from_tables = false;  // the packed game uses checked external sound groups
    // --- The game ----------------------------------------------------------------------------------------------------
    struct General {
        int bytecode = 0;                    // version of the bytecode, always 17
        int last_instance = 0;               // the first one that a script makes gets the number after it
        std::string_view name;               // short name
        std::string_view display_name;       // for the window's title
        uint32_t version[4] = {};
        int window_width = 0, window_height = 0;
        std::vector<int32_t> room_order;     // numbers of the rooms, at least one, and the first one starts the game
        float steps_per_second = 0;
    };

    // --- Pictures ----------------------------------------------------------------------------------------------------
    // Where a picture lies on its texture page. The page holds it without its empty border. All in pixels.
    struct TextureItem {
        int source_x = 0, source_y = 0, source_width = 0, source_height = 0;  // the part on the page
        int target_x = 0, target_y = 0, target_width = 0, target_height = 0;  // where that part lies in the full picture
        int bound_width = 0, bound_height = 0;                                // size of the full picture
        int page = 0;                                                         // number in `textures`
        // How many empty pixels the part still has at its edges. Text does not count them. Only pictures of the additions have any.
        int empty_left = 0, empty_top = 0, empty_right = 0, empty_bottom = 0;
    };

    // Pixels of the additions that take the place of what is on a page.
    struct Patch {
        int x = 0, y = 0;
        Pixels pixels;
    };

    // A texture page. read_page gives its pixels.
    struct Texture {
        int width = 0, height = 0;           // as the PNG file says
        Bytes file;                          // PNG, or nothing for a page that only has patches
        std::vector<Patch> patches;
        bool apart = false;                  // it shall not lie on one large texture with others
    };

    struct NineSlice {
        int left = 0, top = 0, right = 0, bottom = 0;  // width of the borders in pixels
        bool enabled = false;
        int modes[5] = {};                   // left, top, right, bottom, middle: 0 stretch, 1 repeat, 2 mirror, 3 blank repeat, 4 hide
    };

    struct Sprite {
        std::string_view name;
        int width = 0, height = 0;
        int left = 0, top = 0, right = 0, bottom = 0;  // its box, right and bottom are the last pixels inside
        bool transparent = false, smooth = false, preload = false;
        int box_mode = 0;                    // how the box was made: 0 automatic, 1 the full picture, 2 by hand
        int separate_masks = 0;              // 0: collides as a box, whatever `masks` holds. 1: with its masks
        int origin_x = 0, origin_y = 0;
        float speed = 30;                    // of its pictures
        int speed_kind = 0;                  // 0: `speed` is pictures a second, 1: pictures a step
        std::vector<int32_t> pictures;       // numbers in `texture_items`, at least one
        bool has_nine_slice = false;
        NineSlice nine_slice;

        // Masks for collisions: none, one for all pictures, or one for each picture. A mask covers the sprite's box, not
        // the sprite, and the box may be larger than the sprite. It holds one bit for each pixel, row by row from the top.
        // Every row begins with a new byte, and the leftmost pixel is the highest bit.
        int mask_count = 0;
        Bytes masks;                         // all of them, one after the other
        size_t mask_row_size() const { return static_cast<size_t>(right - left + 8) / 8; }
        size_t mask_size() const { return mask_row_size() * static_cast<size_t>(bottom - top + 1); }
        Bytes mask(int number) const { return masks.part(static_cast<size_t>(number) * mask_size(), mask_size()); }
    };

    struct Tileset {
        std::string_view name;
        int picture = -1;                    // number in `texture_items`
        int tile_width = 0, tile_height = 0;
        int border_x = 0, border_y = 0;      // empty pixels on each side of every tile in the picture
        int columns = 0;                     // tiles in a row of the picture
        int frames = 0;                      // pictures of a tile's animation
        int tiles = 0;
        int sprite = -1;
        int64_t frame_length_us = 0;         // microseconds for each frame
        std::vector<uint32_t> tile_ids;      // tile_ids[tile * frames + frame] is the tile in the picture
    };

    struct Kerning {
        int character = 0;                   // the character before
        int amount = 0;                      // pixels
    };

    struct Glyph {
        int character = 0;                   // Unicode
        int x = 0, y = 0, width = 0, height = 0;  // in the font's picture
        int shift = 0;                       // pixels to the next character
        int offset = 0;                      // pixels from the text's position to the picture
        std::vector<Kerning> kerning;
    };

    struct Font {
        std::string_view name, face;
        float size = 0;
        bool bold = false, italic = false;
        int first = 0, last = 0;             // the lowest and the highest character
        int picture = -1;                    // number in `texture_items`
        float scale_x = 1, scale_y = 1;
        int ascender_offset = 0, ascender = 0, sdf_spread = 0, line_height = 0;
        std::vector<Glyph> glyphs;           // sorted by character
    };

    struct Shader {
        std::string_view name;
        int kind = 0;                        // 1: GLSL ES
        std::string_view vertex, fragment;   // the complete texts
        std::vector<std::string_view> attributes;
    };

    // --- Sounds ------------------------------------------------------------------------------------------------------
    struct Sound {
        std::string_view name, type, file;
        uint32_t flags = 0, effects = 0;
        float volume = 1;
        float pitch = 1;                     // 0 in most of this game's sounds, although they play as they are
        int group = 0;                       // number in `audio_groups`. All sounds of a group get louder and softer together
        int file_group = 0;                  // the group whose file holds the sound. The same, if the additions change nothing
        int data = -1;                       // place in that file: `audio` for group 0, else the list from read_audio_group,
                                             // which load_game does not know and cannot check
        float seconds = 0;                   // 0 if the file does not know
    };

    // --- Objects -----------------------------------------------------------------------------------------------------
    struct Event {
        int kind = 0;                        // 0 create, 1 destroy, 2 alarm, 3 step, 7 other, 8 draw, 12 clean up …
        int number = 0;                      // the alarm, the kind of step, the kind of drawing …
        int code = -1;                       // number in `codes`, or -1 for an event that does nothing
    };

    struct Object {
        std::string_view name;
        int sprite = -1;
        bool visible = false, managed = false, solid = false, persistent = false, physics = false;
        int depth = 0;
        int parent = -100;                   // number in `objects`, -100 for none
        int mask = -1;                       // number in `sprites`
        std::vector<Event> events;           // sorted by kind, then as in the file
    };

    // --- Rooms -------------------------------------------------------------------------------------------------------
    struct View {
        bool enabled = false;
        int x = 0, y = 0, width = 0, height = 0;                      // the part of the room
        int port_x = 0, port_y = 0, port_width = 0, port_height = 0;  // where it is shown
        int border_x = 0, border_y = 0, speed_x = 0, speed_y = 0;
        int object = -1;                     // that the view follows
    };

    struct Instance {
        int x = 0, y = 0;
        int object = -1;
        int id = 0;
        int code = -1, pre_code = -1;        // numbers in `codes`: after and before its Create event
        float scale_x = 1, scale_y = 1, angle = 0;
        float image_speed = 1, image_index = 0;
        uint32_t colour = 0;                 // alpha, blue, green, red from the highest byte to the lowest
    };

    // A setting of a layer's effect.
    struct Property {
        int kind = 0;                        // 0 a number, 2 the name of a sprite
        std::string_view name, value;        // numbers are texts, too
    };

    struct Background {
        bool visible = false, foreground = false;
        int sprite = -1;                     // none: the layer is filled with the colour
        bool tile_x = false, tile_y = false, stretch = false;
        uint32_t colour = 0;                 // alpha, blue, green, red
        float first = 0;                     // picture
        float speed = 0;
        int speed_kind = 0;                  // as in Sprite
    };

    struct LayerSprite {
        std::string_view name;
        int sprite = -1;
        int x = 0, y = 0;
        float scale_x = 1, scale_y = 1, angle = 0;
        uint32_t colour = 0;                 // alpha, blue, green, red
        float speed = 1;
        int speed_kind = 0;                  // as in Sprite
        float picture = 0;                   // the one shown first
    };

    struct Layer {
        enum Kind { kBackground = 1, kInstances = 2, kSprites = 3, kTiles = 4, kEffect = 6 };
        std::string_view name;
        int id = 0;
        Kind kind = kInstances;
        int depth = 0;
        float x = 0, y = 0, speed_x = 0, speed_y = 0;
        bool visible = false;
        bool effect_enabled = false;
        std::string_view effect;             // name of its entry in `filters`, or empty
        std::vector<Property> properties;

        // Only one of these is filled, as the kind says.
        Background background;
        std::vector<int32_t> instances;      // the `id` of some of the room's `instances`
        std::vector<LayerSprite> sprites;
        int tileset = -1, columns = 0, rows = 0;
        std::vector<uint32_t> tiles;         // row by row. The low 19 bits are the tile's number, bits 28 to 30 turn it
    };

    struct Room {
        std::string_view name;
        int width = 0, height = 0;
        bool persistent = false;
        uint32_t background = 0;             // colour
        bool draw_background = false;
        int code = -1;                       // number in `codes`
        uint32_t flags = 0;
        std::vector<View> views;             // 8
        std::vector<Instance> instances;     // in the order of creation
        std::vector<Layer> layers;           // from the nearest to the farthest
    };

    // --- Paths, sequences, effects -----------------------------------------------------------------------------------
    struct Point {
        float x = 0, y = 0;
        float speed = 0;                     // percent
    };

    struct Path {
        std::string_view name;
        bool smooth = false, closed = false;
        int precision = 0;
        std::vector<Point> points;
    };

    struct Channel {
        int number = 0;                      // of a position 0 is x and 1 is y
        float real = 0;                      // the value in a kReal track
        uint32_t colour = 0;                 // the value in a kColour track: alpha, blue, green, red
        int asset = -1;                      // in the other tracks the number of the sprite, object or sound
        int mode = 0;                        // in a kAudio track: whether the sound repeats
    };

    // Times and lengths count in the sequence's own frames.
    struct Key {
        float time = 0, length = 0;
        bool stretch = false, disabled = false;
        std::vector<Channel> channels;
    };

    struct Track {
        enum Kind { kGraphic, kSpriteFrames, kInstance, kAudio, kReal, kColour };
        Kind kind = kGraphic;
        std::string_view name;               // of a kReal or kColour track: position, scale, rotation, origin, blend_multiply …
        int own_name = 0;                    // number of a name that GameMaker knows
        int traits = 0;
        bool creation = false;
        int interpolation = 0;               // 0 steps, 1 straight lines between the keys
        std::vector<Track> tracks;           // the values of a picture that change
        std::vector<Key> keys;
    };

    struct Sequence {
        std::string_view name;
        int playback = 0;                    // 0: plays once, as both in this game do
        float speed = 0;
        int speed_kind = 0;                  // as in Sprite
        float length = 0;
        int origin_x = 0, origin_y = 0;
        float volume = 1;
        std::vector<Track> tracks;
    };

    struct Filter {
        std::string_view name;
        std::string_view definition;         // JSON: its shader, its settings and their defaults
    };

    // --- Scripts -----------------------------------------------------------------------------------------------------
    // A piece of bytecode. A function inside of another one is an entry of its own that begins later in the same bytes.
    struct Code {
        std::string_view name;
        uint32_t start = 0;                  // address of `bytecode` in the file
        uint32_t size = 0;                   // of `bytecode`
        uint32_t offset = 0;                 // where this entry begins in it
        Bytes bytecode;                      // all of it, also what lies before `offset`
        int locals = 0, arguments = 0;
        bool flag = false;                   // of unknown meaning. Not set for functions and code from our patch
    };

    struct Variable {
        std::string_view name;
        int scope = 0;                       // -1 self, -5 global, -6 built in, -7 local, -16 static
        int id = 0;
        uint32_t uses = 0;
        int32_t first = -1;                  // address of the first instruction that uses it
    };

    struct Function {
        std::string_view name;
        uint32_t uses = 0;
        int32_t first = -1;                  // address of the operand of the first instruction that uses it
    };

    struct Script {
        std::string_view name;
        int code = -1;                       // number in `codes`
        bool constructor = false;
    };

    // The variable or function that the instruction at an address of the file names, as its number in `variables` or
    // `functions`. -1 if it names none. Every address may be asked, and it costs one look into a table.
    int variable_at(size_t address) const { return reference(address) > 0 ? reference(address) - 1 : -1; }
    int function_at(size_t address) const { return reference(address) < 0 ? -1 - reference(address) : -1; }

    // --- Everything --------------------------------------------------------------------------------------------------
    General general;
    std::vector<TextureItem> texture_items;
    std::vector<Texture> textures;
    std::vector<Sprite> sprites;
    std::vector<Tileset> tilesets;
    std::vector<Font> fonts;
    std::vector<Shader> shaders;
    std::vector<Sound> sounds;
    std::vector<std::string_view> audio_groups;
    std::vector<Bytes> audio;                // the sound files (WAV or Ogg Vorbis) of group 0 and of the additions
    std::vector<Object> objects;
    std::vector<Room> rooms;
    std::vector<Path> paths;
    std::vector<Sequence> sequences;
    std::vector<Filter> filters;
    std::vector<std::string_view> strings;
    std::vector<Code> codes;
    std::vector<Variable> variables;
    std::vector<Function> functions;
    std::vector<Script> scripts;
    std::vector<int32_t> start_codes;        // numbers in `codes` that run once before the first room, in this order

    std::vector<uint8_t> file;               // all bytes of the file. Addresses count from its beginning
    Bytes bytes() const { return {file.data(), file.size()}; }
    std::vector<uint8_t> pack;               // all bytes of the additions, if they belong to the game
    std::vector<std::string> added_files;    // files in it that scripts and the program read like all others (system/files.h)
    std::vector<std::vector<uint8_t>> made;  // texts that were put together from both

    // One number for every 4 bytes from first_code on: 0, a variable's number + 1, or a function's as -1 - number.
    std::vector<int32_t> references;
    size_t first_code = 0;

    Game() = default;
    Game(Game&&) = default;
    Game& operator=(Game&&) = default;

private:
    int32_t reference(size_t address) const {
        const size_t place = (address - first_code) / 4;
        return place < references.size() ? references[place] : 0;
    }
};

// Reads a game file. False if it cannot be read or is damaged, then `error` says why and `game` is not to be used.
// The second form is for files that fopen cannot open, as on Android or with some names on Windows.
bool load_game(const std::string& path, Game& game, std::string& error);
bool load_game(std::vector<uint8_t> file, Game& game, std::string& error);

// Finds the sound files in the bytes of an audiogroupN.dat, N being the number in `audio_groups`. They point into `file`.
bool read_audio_group(Bytes file, std::vector<Bytes>& sounds, std::string& error);

// The pixels of a texture page with everything that lies on it. False if its file is damaged.
bool read_page(const Game::Texture& texture, Pixels& page);

}  // namespace beyond
