// The skins of all rooms (skin_painter.h): how every surface in the flat pictures of a room looks from close by. And what these pictures
// themselves get before anybody looks at them: the black lines of their drawings go away, and every stone and board has a tone of its own.
//
// Each picture of a room is cut into cells as large as a tile. Cells that show the same are painted once and kept (skin_store.h), so a room
// needs some hundred. All of this takes many small steps, and the workshop says for which room and when (workshop.h). The graphics processor
// gets a skin as soon as every drawing in it is painted once, and a better one when all are. Of a large room that is suddenly there it gets that
// of what one sees first.
#pragma once

#include <cstdint>
#include <memory>
#include <utility>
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
    // Takes over all cells that somebody else has painted.
    void learn(const Skins& other) { store_.learn(other.store_); }

    // Before a picture, once its rooms are known: some are new, some are gone, and in some there are other tiles.
    void look_at_rooms();
    // What a room still needs: a skin, as soon as its floors are painted, and after that a better one
    enum class Need { kSkin, kBetter, kNothing };
    // One that is `near` gets the better one even if all of it has to be read once more.
    Need need_of(const RoomModel& room, bool is_near = false) const;
    // The rooms of this floor in the order in which the player needs them. The store has no place for the cells of all, so it keeps those of the first
    // ones. Where something changes in another one, all of it is painted once more.
    void set_order(std::vector<int> rooms) { order_ = std::move(rooms); }
    // Goes on with it, for so long, but at least one step. It is counted in what that takes on a PC, in thousandths of a millisecond (spare_time.h).
    // The picture shows no more than this part of the engine's room. Gives what it took.
    float work_on(const RoomModel& room, const Rectangle& seen, float time);
    float next_takes(const RoomModel& room) const;     // the next step
    // For rooms that nobody sees yet, and that nobody chooses among: goes on with any of them. False if all have the best that they can have.
    bool prepare(const Rectangle& seen);
    void let_go(const RoomModel& room);                // the skin of one that nobody keeps any longer
    size_t bytes_of(const RoomModel& room) const;      // about so many does its skin take

    // Another one whenever a room has a new skin, and 0 if it has none.
    uint32_t number_of(const RoomModel& room) const;
    // On which of the flat pictures it has anything at all, a bit for each of them
    uint32_t places_of(const RoomModel& room) const;

    // Draws those of all rooms in the picture, with the view in the coordinates of the room, on a target that has as many pixels for one. It
    // shows no more than this part. Where a room has no skin yet everything stays as it is drawn.
    void draw(Atlas::Place place, const Rectangle& seen) const;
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
        uint32_t looked = 0;                     // RoomModels::changes() when somebody last looked at its tiles,
        uint64_t tiles = 0;                      // what they are,
        uint32_t maps = 0;                       // and which maps have any there, a bit for each
        // Its pictures are read, then each drawing in them is painted once, and after that for all places of the pattern.
        enum Stage : uint8_t { kUnread, kUnpainted, kAlike, kDone } stage = kUnread;
        Reading readings[kParts];
        bool is_forgotten = false;               // the store has none of its cells any more, and the readings are empty
        SkinPages pages;
        uint32_t number = 0;                     // of these, 0 if there are none,
        bool is_whole = false;                   // and whether they show all of the room
        Rectangle shown;                         // or else for this part of the engine's room
        bool is_right = false;                   // and all that is there now. A better skin may still be missing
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
        int part = 0, step = 0, row = 0;         // the next ones. Only finding the cells takes a few rows at a time
        uint64_t sum = 0;                        // of the part
        std::vector<int> cells;                  // all that it needs, each of them once,
        size_t painted = 0;                      // and how many of these are done
        SkinPages pages;                         // for the graphics processor
    };

    Skin& look_at(const RoomModel& room);
    uint64_t tiles_of(const RoomModel& room, uint32_t& maps) const;
    Skin* skin_of(const RoomModel& room) const;
    bool needs_part(const RoomModel& room, const Skin& skin, const Rectangle& seen) const;
    void take(Skin* skin);
    void remove(Skin& skin);
    void forget();
    float go_on(const RoomModel& room, float time);
    RoomPicture::Side side_of(const RoomModel& room) const;
    void read(const RoomModel& room);
    bool read_step(const RoomModel& room, int step, Reading& reading);
    void find_covers(Reading& reading) const;
    uint8_t crack_at(int column, int row, int number) const;
    void sum_blocks();
    void find_cells(const RoomModel& room, int which, std::vector<int>& cells);
    bool has_ground(const RoomModel& room, int part) const;
    bool take_ground(const RoomModel& room, int part, int column, int row);
    bool shows_ground(int column, int row) const;
    void take_cells(const Pixels& skin, int serial, std::vector<int>& cells);
    float paint(float time);
    void finish();

    Graphics& graphics_;
    const RoomModels& rooms_;
    SkinStore store_;
    RoomPicture picture_;
    std::vector<std::unique_ptr<Skin>> skins_;
    std::vector<int> order_;                     // the game's numbers of rooms
    Work work_;
    std::vector<uint32_t> own_;                  // what the cell in hand shows of the ground, which has a skin of its own (ground_painter.h)
    std::vector<uint64_t> blocks_;               // a number for each four times four pixels of the picture in hand, 0 where nothing is there
    int squares_ = 0;                            // the texture of the cell that changes nothing
    uint32_t count_ = 0;                         // of all skins that were ever shown
    uint32_t changes_ = 0, models_ = 0;          // what the rooms were like before the last picture
};

}  // namespace beyond
