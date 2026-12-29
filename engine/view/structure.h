// How the surfaces in the flat pictures look from close by: the skins of all rooms in the picture (skins.h) on one canvas, which is laid out
// like the one with the flat pictures but has a few pixels for each one of them: three across and three down in the best qualities, and in the
// lighter ones two, which only have two bytes (skin_texture.h).
//
// It shows more of the room than the picture, so it stays as it is until the camera has gone some way, and only what has changed is drawn again
// before that. The first pictures of a room that is suddenly there show it as it is drawn, but in the best qualities the ground has its skin as
// soon as it is painted. For all others no canvas is needed until then.
//
// All of it would be six textures for every pixel of a small screen, in a single picture. So the lighter qualities paint one flat picture after the
// other, each of them early enough: it has a place of its own in the room. Where the camera jumps, one that is not there yet shows its drawings as
// they are, for a few pictures.
//
// The smallest quality has no picture of its own for what stands still keeps from the floors (room_shade.h). It lies in the brightness of the skins,
// where it costs nothing, and until a room has its skin it lies with the shadows of what moves.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/floor_pieces.h"
#include "view/look.h"
#include "view/roofs.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/sheet_way.h"
#include "view/skins.h"
#include "view/thing_skins.h"
#include "view/tile_soot.h"

namespace beyond {

class Structure {
public:
    Structure(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms), skins_(graphics, rooms), soot_(graphics, rooms), bodies_(graphics, shaders), pieces_(graphics, rooms.grit()) {}

    void open(Quality quality, const Atlas& atlas);
    static Size size_for(Quality quality, const Atlas& atlas);  // of its canvas, the largest of all
    void resize(const Atlas& atlas);               // whose pictures have another size now. All that is painted stays
    void close();
    Skins& skins() { return skins_; }              // which the workshop paints (workshop.h)
    TileSoot& soot() { return soot_; }             // and what lies on those of the game's own tiles
    void learn(const Structure& other) { skins_.learn(other.skins_); }  // what that has painted, right after open()

    // Before there is a picture: paints a portion of the skins. False if all rooms have theirs.
    bool prepare(const Atlas& atlas);
    void begin() { left_.clear(); }                // a picture
    // Takes the black lines out of what one of the game's maps has just drawn on one of the flat pictures (skins.h).
    void take_lines(Atlas::Place place, int map) const { skins_.draw_over(place, map); }
    // What the game draws over the floors and walls in this picture stays as it is drawn there: this part of the room, on one of the flat
    // pictures. It has the skin of that kind of piece (ground_pieces.h), or shows its pixels.
    void leave(Atlas::Place place, const Rectangle& part, uint8_t kind = 0);
    // But a piece of the floor has a picture of ours there, which this draws, and a skin.
    void lay(Atlas::Place place, const FloorPiece& piece);
    // The skin of this part of a floor is another one from now on (remembered.h).
    void renew(Atlas::Place place, const Rectangle& part) { renewed_.push_back({place, part}); }
    // Draws the pictures of all solid things on the canvas with the flat ones, without their black lines.
    void lay(std::vector<Stand>& stands, SolidThings& bodies, const TiltedCamera& camera, bool flat_kept = false) { bodies_.lay(stands, bodies, camera, flat_kept); }
    void draw(const Frame& frame, const Roofs& roofs);  // these say which stones of walls are there
    bool has_painted() const { return has_painted_; }   // a whole sheet, in this picture
    bool keeps_shade(const RoomModel& room, bool upper) const;  // whether the skin of this room is dark where this floor of it is in the shade

    // For the present shader (skin_shaders.h): the skins of one of the flat pictures, or those of things, which have their pictures below the others
    // (solid_things.h).
    void put(const Atlas& atlas, Atlas::Place place) const;
    void put_things() const;

private:
    void draw_fine(const Frame& frame);  // of drawings that are finer than those of the game
    // Where the skins of a flat picture are. A tall one (Atlas::high) lies in the place of two that such a floor does not need.
    static bool leaves_out(const Atlas& atlas, Atlas::Place place) { return atlas.is_tall() && (place == Atlas::kLower || place == Atlas::kRoof); }
    static Area area_of(const Atlas& atlas, Atlas::Place place);
    // The stones of walls lie in the same rows as among the flat pictures. But of those of an eye that goes around the player none fits above them, so
    // there they come first (skin_shaders.h).
    static int top_of_stones(const Atlas& atlas) { return atlas.is_around ? 0 : static_cast<int>(Atlas::kRoofsTop); }
    int fine_for(const Atlas& atlas) const;
    int add(int width, int height) const;
    void add_canvas(const Atlas& atlas);
    static float rows_of(const Atlas& atlas) { return static_cast<float>(atlas.is_tall() ? atlas.high : atlas.part.height); }  // that any of them shows
    void enter();                                 // the canvas, before the first of these in a picture
    void paint(const Frame& frame, Atlas::Place place, const Rectangle& there);  // a part of the room
    void darken(const Frame& frame, bool upper);  // what is painted now
    bool paint_stones(const Atlas& atlas, const Roofs& roofs);  // of rooms that have others than before. False if none has
    uint32_t shade_of(const Frame& frame, const RoomModel& room) const;

    // How far a sheet may begin before or after the flat pictures, left and right and up and down, until it is drawn anew: the camera never shows
    // so much of their edges. Another view than the game's shows more of them.
    static constexpr SheetWay::Slack kSlackAcross{20, 20}, kSlackDown{8, 12}, kSlackLow{8, 8};
    static constexpr float kBeside = 16;          // rooms that are further away than this don't matter
    struct Left {
        Atlas::Place place;
        Rectangle part;
        int piece = 0;                        // the kind of it (FloorPiece), or 0
        bool operator==(const Left& other) const {
            return place == other.place && piece == other.piece && part.left == other.part.left && part.top == other.part.top && part.right == other.part.right &&
                part.bottom == other.part.bottom;
        }
    };
    struct Shown {                                // of a room
        int floor = 0, index = 0;                 // which one it is,
        uint32_t skin = 0, places = 0;            // the number of its skin, on which of the flat pictures it has anything,
        uint64_t floors = 0;                      // what is painted on both of its floors,
        float roof = 0;                           // where the stones of its walls lie,
        bool has_rampart = false;                 // whether those of the castle's outer wall are there,
        uint32_t shade = 0;                       // and which shade it has (darken). 0: none
        bool operator==(const Shown& other) const {
            return is_of(other) && skin == other.skin && places == other.places && floors == other.floors && roof == other.roof && has_rampart == other.has_rampart &&
                shade == other.shade;
        }
        bool is_of(const Shown& other) const { return floor == other.floor && index == other.index; }  // the same room
        bool has_stones_of(const Shown& other) const { return is_of(other) && skin == other.skin && roof == other.roof && has_rampart == other.has_rampart; }
        // On which of the flat pictures it looks different now, a bit for each of them
        uint32_t changed_since(const Shown& before) const {
            constexpr uint32_t kFloors = 1u << Atlas::kLower | 1u << Atlas::kUpper;
            const uint32_t both = floors != before.floors || shade != before.shade ? kFloors : 0;
            return both | (skin != before.skin ? places | before.places : places ^ before.places);
        }
    };
    struct Sheet {                                // what one of the flat pictures has on the canvas
        bool is_there = false;                    // or else every pixel stays the square that it is
        bool is_empty = false;                    // nothing changes there, wherever it is
        float x = 0, y = 0;                       // the corner of the part of the room
        std::vector<Shown> rooms;                 // as they were painted last,
        std::vector<Left> left;
        uint32_t painted = 0;                     // in this picture
    };
    bool is_past(const Sheet& sheet) const { return across_.is_past(sheet.x) || down_.is_past(sheet.y); }
    float lasts(const Sheet& sheet) const { return std::min(across_.lasts(sheet.x), down_.lasts(sheet.y)); }
    bool is_nothing(Atlas::Place place) const;    // no room in the picture has anything there
    bool has_changed(Atlas::Place place, const Shown& room) const;  // since the sheet was painted
    void paint_sheet(const Frame& frame, Atlas::Place place);
    void paint_pieces(const Frame& frame, Atlas::Place place);
    void paint_rooms(const Frame& frame, Atlas::Place place);
    int count_due() const;                        // sheets that have to be painted in this picture (sheet_way.h)
    // The one that ends first, one that is not there, and one on which a room has changed. -1: none
    int find_ending() const;
    int find_missing(const Atlas& atlas) const;
    int find_changed() const;
    void forget();                                // everything on the canvas

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    Skins skins_;
    TileSoot soot_;
    ThingSkins bodies_;
    FloorPieces pieces_;
    float moved_ = 0;                             // how far floors that move have gone
    Quality quality_ = Quality::kSmallest;
    int fine_ = 0;                                // texels side by side in a pixel of the game
    bool is_small_ = false, has_shade_ = false;
    int canvas_ = 0, things_ = 0;
    int width_ = 0, height_ = 0;                  // of what is not things, in pixels of the game
    int square_ = 0;                              // a texture as large as a pixel of the game, which stays a square
    bool is_bare_ = false;                        // no room in the picture has a skin yet
    bool is_fine_ = false;                        // draw_fine() was the last one, and nothing on the canvas is as draw() needs it
    bool is_entered_ = false, has_painted_ = false;
    SheetWay across_, down_;
    uint32_t pictures_ = 0;
    Sheet sheets_[Atlas::kPlaces];
    std::vector<Shown> stones_;                   // those rooms whose stones are there
    std::vector<Shown> shown_;                    // the rooms in this picture
    std::vector<Left> left_;
    std::vector<Left> renewed_;                   // since the last picture
};

}  // namespace beyond
