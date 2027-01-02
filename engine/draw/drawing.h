// The upper half of the drawing: sprites, text, shapes and surfaces, with the pixels of GameMaker's own player
// (docs/PICTURE.md). The functions have the names and arguments of GameMaker's, only without "draw_" in front.
//
// Numbers come as doubles, as scripts have them, and are cut to 32-bit floats here like GameMaker does it. A colour is
// GameMaker's number: blue, green and red from the highest byte to the lowest, bits above them do not count.
//
// Whatever does not exist (sprite, font, surface) is not drawn.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "data/game.h"
#include "draw/effects.h"
#include "draw/graphics.h"
#include "draw/letters.h"
#include "draw/tiles.h"

namespace beyond {

class Drawing {
public:
    // Views, surfaces, shaders, blending, matrices and texture filter: call these directly, they are GameMaker's too.
    Graphics graphics;

    // Needs a current OpenGL context. The game must stay where it is. False with a reason in `error` if something is missing.
    // `together` puts the many texture pages of the game on one large texture, which saves most of the calls to OpenGL. Where the
    // middle of a pixel lies exactly between two pixels of a texture, chance decides, and then it decides in another way than in
    // GameMaker's player. So leave the pages apart for comparing pictures with it. The colours of textures are finer then, too.
    // The pages take a while, so `meanwhile` is called after each of them.
    bool start(const Game& game, OpenGL::Find find, std::string& error, bool together = true, const std::function<void()>& meanwhile = {});
    void stop();
    // With a new context in place of one that was lost (see Graphics)
    bool renew(OpenGL::Find find, std::string& error);

    void clear(int colour, double alpha = 1) { graphics.clear(blend(colour, alpha)); }

    // --- State -------------------------------------------------------------------------------------------------------
    void set_colour(int colour) { colour_ = colour & 0xffffff; }
    int colour() const { return colour_; }
    void set_alpha(double alpha);  // kept in 256 steps
    double alpha() const { return alpha_ / 255.0; }
    void set_font(int font) { font_ = font; }  // -1 for none
    int font() const { return font_; }
    void set_horizontal_alignment(int side) { horizontal_ = side == 1 || side == 2 ? side : 0; }  // 0 left, 1 middle, 2 right
    void set_vertical_alignment(int side) { vertical_ = side == 1 || side == 2 ? side : 0; }      // 0 top, 1 middle, 2 bottom
    int horizontal_alignment() const { return horizontal_; }
    int vertical_alignment() const { return vertical_; }

    // --- Sprites -----------------------------------------------------------------------------------------------------
    // A picture ready to be drawn: where it lies in a texture, and which part of its full size that covers. The rest is empty.
    struct Picture {
        int texture = 0;                          // number in Graphics
        float u1 = 0, v1 = 0, u2 = 0, v2 = 0;     // its corners in the texture, 0 to 1
        float left = 0, top = 0, width = 0, height = 0;  // the part, in pixels of the full picture
        Rectangle empty = {};                     // how many empty pixels it has at each edge. Text does not count them
    };
    // A picture's number is cut to a whole one and starts again after the last.
    struct Sprite {
        int width = 0, height = 0;
        int origin_x = 0, origin_y = 0;
        std::vector<Picture> pictures = {};   // none: it does not exist any more
        bool made = false;                    // while the game runs, with textures of its own
        bool sliced = false;                  // whether nine_slice is active
        Game::NineSlice nine_slice = {};
    };
    // nullptr if it does not exist. Numbers are those of the game file, sprites made while the game runs come after them.
    // The pointer is only good until the next sprite is made.
    const Sprite* find_sprite(int sprite) const;
    static const Picture& picture_of(const Sprite& sprite, double picture);

    // A bank holds pictures for this display alone. While it is open new sprites go there. The game's
    // sprite numbers and pages stay untouched, even if a bank is emptied and filled many times.
    static constexpr int kLocalBanks = 4;
    static bool local_sprite(int number) { return number >= kLocal; }
    bool has_local(int bank) const {
        return static_cast<size_t>(bank) < banks_.size() && !banks_[static_cast<size_t>(bank)].sprites.empty();
    }
    void begin_local(int bank);
    void end_local();
    void clear_local(int bank);

    // Asked before sprite(), sprite_ext() and sprite_stretched() draw, as long as it is set. The place is that of the sprite's origin. True
    // leaves the sprite out.
    struct Filter {
        bool (*leaves_out)(void* self, int sprite, double x, double y) = nullptr;
        void* self = nullptr;
        int (*instead)(void* self, int sprite) = nullptr;  // and then this one is drawn in its place, or none for -1
    } filter;

    void sprite(int sprite, double picture, double x, double y);
    void sprite_ext(int sprite, double picture, double x, double y, double xscale, double yscale, double angle, int colour, double alpha,
                    int costume = -1);
    void sprite_part(int sprite, double picture, double left, double top, double width, double height, double x, double y);
    void sprite_part_ext(int sprite, double picture, double left, double top, double width, double height, double x, double y,
                         double xscale, double yscale, int colour, double alpha);
    void sprite_stretched(int sprite, double picture, double x, double y, double width, double height);
    void sprite_stretched_ext(int sprite, double picture, double x, double y, double width, double height, int colour, double alpha);
    // For background layers: the sprite again and again from x, y on, to both sides and up and down, as far as the view shows it.
    void sprite_tiled(int sprite, double picture, double x, double y, bool across, bool down, int colour, double alpha);
    // sprite_ext with another origin, for the pictures of sequences.
    void sprite_around(int sprite, double picture, double x, double y, double origin_x, double origin_y, double xscale, double yscale,
                       double angle, int colour, double alpha);

    // --- Sprites made while the game runs ----------------------------------------------------------------------------
    // These give the sprite's number, or -1 if it cannot be made. A number is not used again after its sprite was removed.
    int add_sprite(int surface, const Area& part, int origin_x, int origin_y);   // sprite_create_from_surface
    int add_sprite(const Pixels& strip, int count, int origin_x, int origin_y);  // sprite_add: so many pictures side by side
    int duplicate_sprite(int sprite);
    void add_picture(int sprite, int surface, const Area& part);                 // sprite_add_from_surface, only for made ones
    void remove_sprite(int sprite);
    // The pixels of a whole picture, to make a box or a mask of them. Waits for the graphics processor, so ask only when it matters.
    bool read_picture(int sprite, double picture, Pixels& pixels);

    // --- Surfaces ----------------------------------------------------------------------------------------------------
    // They are made, set as target and removed in `graphics`.
    void surface(int surface, double x, double y);
    void surface_ext(int surface, double x, double y, double xscale, double yscale, double angle, int colour, double alpha);
    void surface_part(int surface, double left, double top, double width, double height, double x, double y);
    void surface_part_ext(int surface, double left, double top, double width, double height, double x, double y,
                          double xscale, double yscale, int colour, double alpha);
    void surface_stretched(int surface, double x, double y, double width, double height);
    void surface_stretched_ext(int surface, double x, double y, double width, double height, int colour, double alpha);

    // --- Text --------------------------------------------------------------------------------------------------------
    // Fonts have the numbers of the game file, those made of sprites come after them.
    struct Glyph {
        uint32_t character = 0;                // Unicode
        Picture picture;
        float x = 0, y = 0;                    // from the pen to the picture
        float advance = 0;                     // from here to the next pen
        const std::vector<Game::Kerning>* kerning = nullptr;
        Picture mark;                          // drawn over it, if it has a texture
        float mark_x = 0, mark_y = 0;          // from the pen, too
    };
    struct Font {
        std::string_view name;                 // empty for a font made of a sprite
        float size = 0;
        int first = 0, last = 0;               // characters
        int sprite = -1;                       // that it is made of
        float height = 0;                      // of a line
        float space = 0;                       // for a font that has no picture for it
        std::string sheet;
        std::vector<int> pages;
        std::vector<Glyph> glyphs;             // sorted by character

        void sort();                           // sets the first and the last one, too
        const Glyph* find(uint32_t character) const;
        // What is drawn for a character. A font of the file shows a box for those it lacks. A sprite font has the plain letter for one with a mark,
        // and leaves all others out.
        const Glyph* show(uint32_t character) const;
        float advance(uint32_t character) const;
    };
    const Font* find_font(int font) const;     // nullptr if it does not exist. Only good until the next font is made

    // Makes a font of a sprite's pictures: one for each character of a text, or for each number from `first` on. In a proportional
    // font each character is as wide as its picture without the empty border. `separation` pixels are added to each.
    // Gives its number, or -1 if there is no such sprite.
    int add_sprite_font(int sprite, std::string_view characters, bool proportional, int separation);
    int add_sprite_font(int sprite, int first, bool proportional, int separation);
    // One of ours: a proportional font of the letters that `sheet` names, also of those that are put together from two pictures.
    int add_letters(int sprite, const LetterSheet& sheet, int separation, std::string_view name = {});
    void use_letters(const Archive& pack, const std::string& code);

    // Texts are UTF-8. `separation` is the way from line to line, -1 for the font's own. Lines break at spaces so that none is wider
    // than `width`, -1 for no limit. Both count before scaling. Set ordered only for a run already in screen order.
    void text(double x, double y, std::string_view text);
    void text_ext(double x, double y, std::string_view text, double separation, double width);
    void text_transformed(double x, double y, std::string_view text, double xscale, double yscale, double angle);
    void text_ext_transformed(double x, double y, std::string_view text, double separation, double width, double xscale, double yscale,
                              double angle, bool ordered = false);
    float text_width(std::string_view text);
    float text_height(std::string_view text);
    float text_width_ext(std::string_view text, double separation, double width);
    float text_height_ext(std::string_view text, double separation, double width);

    // A line as it was drawn, and the box around it in pixels of its target. All of them come into this list as long as there is one (--texts).
    struct SeenLine {
        std::string text;
        int target = 0;
        Rectangle box;
    };
    std::vector<SeenLine>* seen_lines = nullptr;

    // --- Tiles -------------------------------------------------------------------------------------------------------
    // For making a TileMap (tiles.h), which draws itself. nullptr if it does not exist.
    const TileSet* find_tile_set(int tile_set) const;

    // --- Effect layers -----------------------------------------------------------------------------------------------
    // The filter of this name, as fx_create wants it. `settings` are those of a layer in a room.
    Effect make_effect(std::string_view filter, const std::vector<Game::Property>& settings = {}) const;
    // Sends what the present view shows so far through the filter. `seconds` moves what moves by itself. Only on surfaces.
    void apply(const Effect& effect, double seconds);

    // --- Shapes ------------------------------------------------------------------------------------------------------
    // In the colour and alpha that are set. Outlines and lines are one pixel of the target wide, however large the view shows them.
    void rectangle(double x1, double y1, double x2, double y2, bool outlined);
    void circle(double x, double y, double radius, bool outlined);
    void ellipse(double x1, double y1, double x2, double y2, bool outlined);
    void triangle(double x1, double y1, double x2, double y2, double x3, double y3, bool outlined);
    void line(double x1, double y1, double x2, double y2);
    void set_circle_precision(int corners);  // 4 to 64, 24 at the start
    // Not GameMaker's: a line of this width through points, x and y of each, with soft edges. It is closed if it ends where it began. The points
    // are stretched, or mirrored, and moved to x, y first, and the line stays as wide as it is.
    void pen(const std::vector<float>& points, double x, double y, double xscale, double yscale, double width);

private:
    friend struct WholeState;
    // Where a picture comes to lie: this point stays, everything else turns around it.
    struct Place {
        float x = 0, y = 0;
        float cosine = 1, sine = 0;
        uint32_t colour = 0xffffffff;
    };
    // Which pixel of a picture comes where, along one side.
    struct Mapping {
        float from = 0, scale = 1, to = 0;
        float operator()(float pixel) const { return to + (pixel - from) * scale; }
    };

    struct Point {
        float x = 0, y = 0;
    };
    struct Line {
        size_t begin = 0, end = 0;  // bytes of the text
        float width = 0;
    };

    void add_pages(const Game& game, bool together);
    bool send_pages(const std::function<void()>& meanwhile);  // false if one is damaged
    void add_file_sprites(const Game& game);
    void add_file_fonts(const Game& game);
    void add_file_tile_sets(const Game& game);
    Picture make_picture(const Game::TextureItem& item) const;
    // A rectangle of a picture as a picture of its own, in pixels of the full picture.
    static Picture part_of(const Picture& picture, float x, float y, float width, float height);
    static Picture without_empty(const Picture& picture);
    Picture whole_texture(int texture) const;
    int add_canvas(int width, int height);  // for sprites
    Picture copy_part(int texture, const Area& part);
    void remove_copy(int texture);
    Area area_of(const Picture& picture) const;  // in its texture
    int add_sprite(Sprite sprite);

    static uint32_t blend(int colour, double alpha);
    static Place place_at(double x, double y, double angle, uint32_t colour);
    static void turn(Vertex* vertices, int count, const Place& place);  // from around the place to where it is
    // Gives its four corners, or nullptr if nothing of it could be seen. Not simply `quad`, which some C libraries make another word of.
    Vertex* one_quad(int texture, const Rectangle& where, const Rectangle& from, const Place& place);
    // Draws a part of a picture, in pixels of the full picture. Nothing comes from outside of what the picture has. Gives the four
    // corners, or nullptr if there is nothing to see.
    Vertex* put(const Picture& picture, Rectangle part, const Mapping& across, const Mapping& down, const Place& place);
    // Draws a whole picture in this size, with its nine-slice if it has one. A size below 0 mirrors it.
    void whole(const Sprite& sprite, const Picture& picture, float width, float height, const Mapping& across, const Mapping& down,
               const Place& place);
    void slices(const Sprite& sprite, const Picture& picture, float width, float height, float left, float top, const Place& place);

    void break_lines(const Font& font, std::string_view text, float most);  // into lines_
    void note_line(std::string_view text, const Place& begin, const Place& end, float height);

    float pixel_size() const;  // the side of a pixel of the target, in the units of the coordinates
    // From every first point to the second. `shift` moves them to the right and down.
    void lines(const Point* points, int count, float shift);
    void fill(const Point* corners, int count);
    void outline(const Point* corners, int count, float shift);
    void round(float x, float y, float x_radius, float y_radius, bool outlined);
    Point side_at(size_t point, bool closed) const;  // of path_

    static constexpr int kMostCorners = 64;
    const Game* game_ = nullptr;
    int colour_ = 0xffffff;
    int alpha_ = 255;
    int circle_corners_ = 24;
    int font_ = -1;
    int horizontal_ = 0, vertical_ = 0;
    struct Page {
        int texture = 0;
        int x = 0, y = 0;   // where it lies in there
        bool with_others = false;
    };
    std::vector<Page> pages_;
    Page white_;            // a place with one white pixel, beside pages that lie together
    // A texture that small pictures share which were made while the game runs. They come in rows.
    struct MadePage {
        int texture = 0;
        int x = 0, y = 0, row = 0;  // where the next one begins, and the height of its row
        int uses = 0;
        bool has_place(int width, int height);  // begins the next row if this one is full
    };
    static constexpr int kLocal = 1 << 28, kBankSize = 4096;
    struct Bank {
        std::vector<Sprite> sprites;
        std::vector<MadePage> pages;
    };
    std::array<Bank, kLocalBanks> banks_;
    int local_ = -1;
    std::vector<MadePage> made_pages_;
    bool shares_pages_ = false;
    std::vector<Sprite> sprites_;
    void extend(Font& font);
    std::string language_;
#if defined(BEYOND_SDL_FLAT) && defined(__3DS__)
    // Pending pictures can still request the old alphabet after a change of language.
    std::shared_ptr<LetterPages> letters_;
#else
    LetterPages letters_;
#endif
    std::vector<Font> fonts_;
    std::vector<TileSet> tile_sets_;
    std::vector<Line> lines_;
    std::vector<Point> path_;
};

}  // namespace beyond
