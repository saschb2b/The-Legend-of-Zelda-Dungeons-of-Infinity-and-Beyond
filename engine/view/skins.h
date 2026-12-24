// The skins of all rooms (skin_painter.h): how every surface in the flat pictures of a room looks from close by. And what these pictures
// themselves get before anybody looks at them: the black lines of their drawings go away, and every stone and board has a tone of its own.
//
// Each picture of a room is cut into cells as large as a tile. Cells that show the same are painted once and kept (skin_store.h), so a room
// needs some hundred. All of this takes many small steps, a few before every picture: first for rooms in the picture that have nothing yet, and
// then for those nearby. The graphics processor gets a skin as soon as every drawing in it is painted once, and a better one when all are. Of a
// large room that is suddenly there it gets that of what one sees first.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/room_picture.h"
#include "view/rooms.h"
#include "view/skin_pages.h"
#include "view/skin_store.h"

namespace beyond {

class Skins {
public:
    Skins(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms) {}

    // So many texels lie side by side in a pixel of the game. The small ones have only two bytes (skin_texture.h).
    void open(int fine, bool is_small);
    void close();

    // Before a picture, which shows no more than this part of the engine's room: paints some more.
    void update(const Rectangle& seen);
    // Another one whenever there is something new to draw.
    uint32_t version() const { return version_; }
    // Whether all rooms in the picture have one, and all of it.
    bool has_all() const;

    // Draws those of all rooms in the picture, with the view in the coordinates of the room, on a target that has as many pixels for one.
    void draw(Atlas::Place place) const;
    // That of the stones on the tops of a room's walls or of the castle's outer wall, whose picture begins at 0, 0. False if it has none.
    bool draw(const RoomModel& room, RoomPicture::Part part) const;
    // Changes what the game has just drawn there from one of its maps: the lines of the drawings get the colour of what they belong to
    // (outlines.h), and its parts their tones (own_tones.h). The view shows the coordinates of the room, and the shader is still the game's.
    void draw_over(Atlas::Place place, int map) const;
    // Everything there stays as it is drawn, a square for each pixel. The first one begins at the corner.
    void leave(const Rectangle& part) const;

private:
    static constexpr int kParts = RoomPicture::kParts, kNothing = SkinPages::kNothing;
    using Reading = SkinPages::Reading;
    using Covers = SkinPages::Covers;

    struct Skin {
        int floor = -1, index = -1, serial = 0;  // of the room
        uint64_t tiles = 0;                      // what they are
        // Its pictures are read, then each drawing in them is painted once, and after that for all places of the pattern.
        enum Stage : uint8_t { kUnread, kUnpainted, kAlike, kDone } stage = kUnread;
        Reading readings[kParts];
        SkinPages pages;
        bool is_shown = false, is_whole = false;  // whether there are any, and for all of the room
        Rectangle shown;                         // or else for this part of the engine's room
    };
    // What there is to do for each part of a room's picture when that is made (room_picture.h)
    enum Step { kSum = RoomPicture::kSteps, kCovers, kCells };
    struct TimedStep {
        int step;
        float time;                              // for a tile
    };
    static const TimedStep kReads[];
    static const int kSteps;
    // The one in hand
    struct Work {
        Skin* skin = nullptr;
        bool is_seen = false;                    // only what one sees of the room at first,
        Rectangle seen;                          // which is this, and is read here
        Reading readings[kParts];
        int part = 0, step = 0;                  // the next ones
        uint64_t sum = 0;                        // of the part
        std::vector<int> cells;                  // all that it needs, each of them once,
        size_t painted = 0;                      // and how many of these are done
        SkinPages pages;                         // for the graphics processor
    };

    void look_at_rooms();
    uint64_t tiles_of(const RoomModel& room) const;
    const RoomModel* model_of(const Skin& skin) const;
    Skin* skin_of(const RoomModel& room) const;
    const RoomModel* choose_room() const;
    bool needs_part(const RoomModel& room, const Skin& skin, const Rectangle& seen) const;
    void take(Skin* skin);
    void forget();
    float next_takes(const RoomModel& room) const;
    float go_on(const RoomModel& room, float time);
    RoomPicture::Side side_of(const RoomModel& room) const;
    void read(const RoomModel& room);
    bool read_step(const RoomModel& room, int step, Reading& reading);
    void find_covers(Reading& reading) const;
    uint8_t crack_at(int column, int row, int number) const;
    void sum_blocks();
    void find_cells(int columns, int number, std::vector<int>& cells);
    void take_cells(const Pixels& skin, int serial, std::vector<int>& cells);
    float paint(float time);
    void finish();

    Graphics& graphics_;
    const RoomModels& rooms_;
    SkinStore store_;
    RoomPicture picture_;
    std::vector<std::unique_ptr<Skin>> skins_;
    Work work_;
    std::vector<uint64_t> blocks_;               // a number for each four times four pixels of the picture in hand, 0 where nothing is there
    int squares_ = 0;                            // the texture of the cell that changes nothing
    uint32_t version_ = 0;
    uint32_t changes_ = 0, models_ = 0;          // what the rooms were like before the last picture,
    bool is_done_ = false;                       // and whether all of them have their skins
};

}  // namespace beyond
