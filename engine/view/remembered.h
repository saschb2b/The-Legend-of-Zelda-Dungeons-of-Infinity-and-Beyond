// What the rooms of a floor of the game remember of all that happened in them. Whoever goes out and comes back finds the soot of his bomb, the pieces of a pot
// and the halves of an arrow where they were. It lasts as long as he is on that floor, and nothing of it gets into the game or into what it saves.
//
// The marks (kept_marks.h) lie in the pictures of the rooms' floors (ground_marks.h). A picture is changed where something is new, a portion at a time, and
// stays like that: marks that nobody touches cost nothing. A room that was let go and built again gets them back before anybody comes in.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/feet.h"
#include "view/ground_marks.h"
#include "view/happenings.h"
#include "view/kept_marks.h"
#include "view/quality.h"
#include "view/rooms.h"

namespace beyond {

class Structure;
class WallSoot;

class Remembered {
public:
    Remembered(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms), painter_(rooms.grit()) {}

    void open(Quality quality) { quality_ = quality; }  // The smallest one keeps soot, pieces and a little frost.
    void clear();                                       // All rooms are clean again.

    // After so many steps of the game, with what has happened in them.
    void step(const std::vector<Happening>& happenings, const std::vector<Feet>& feet, int passed);
    // A portion of what is new, before the floors are drawn. Tells the structure which part of its canvas is old now, and the walls what soot they have.
    void lay(Structure& structure, WallSoot& walls);

    // Each of several heroes has a view of his own (app/split.h), and what lies on a floor lies there for all of them. So each view looks after the room where
    // its hero is and the one that he goes to, and tells the others what was new there in the last step. The marks are finished: whoever hears of them may not
    // have that room.
    void look_after(int here, int next) { own_[0] = here, own_[1] = next; }  // Somebody alone looks after all: -1, -1
    struct News {
        int room = -1;
        bool is_upper = false;
        Happening::Kind kind = Happening::kBlast;
        GroundMark mark;                                // whose place counts from the corner of the room
    };
    const std::vector<News>& news() const { return news_; }
    void hear(const std::vector<News>& news, bool has_looked);  // `has_looked`: after its own rooms, in the same step
    void learn(const Remembered& other);                // all of it, for a view that begins

    int count() const;                                  // of all marks, for tests
    bool is_done() const { return !job_.is_there && !has_work_; }  // whether all of them lie where they should

private:
    struct Floor {
        KeptMarks marks;
        int texture = 0;                                // the skin that they lie in
    };
    struct Room {
        int index = -1;
        Floor floors[2];                                // the lower one and the upper one
    };
    struct Job {                                        // a part of a picture that is being painted
        bool is_there = false, is_upper = false;
        int index = -1, texture = 0, row = 0;
        MarkPainter::Result result;
    };

    Room& room_of(int index);
    void go_to_foot(float& x, float& y) const;
    bool is_own(int room) const { return own_[0] < 0 || room == own_[0] || room == own_[1]; }
    void add(const Happening& happening);
    void take(const News& news);
    bool lies_free(double x, double y, bool low) const;
    bool find_job();
    void find_soot(Structure& structure, WallSoot& walls);
    void show(Structure& structure, const RoomModel& model, bool upper, const GroundArea& area) const;
    void begin_job(Room& room, bool upper, const GroundModel& ground);

    Graphics& graphics_;
    const RoomModels& rooms_;
    MarkPainter painter_;
    Quality quality_ = Quality::kSmallest;
    int floor_ = -1;                                    // of the game, that all of this is about
    int steps_ = 0;
    std::vector<Room> kept_;
    std::vector<News> news_;                            // of the last step
    int own_[2] = {-1, -1};                             // the rooms that it looks after
    Job job_;
    bool has_work_ = false, has_soot_ = false;          // Something is to be painted, or some of the soot is another one.
    bool is_forgotten_ = false;                         // clear() was called, and the walls do not know it yet
    std::vector<GroundMark> marks_;                     // of the present job, in the order in which they lie
    uint8_t next_seed_ = 0;
};

}  // namespace beyond
