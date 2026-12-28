// The rooms as the eye behind the player needs them (follower.h): where it can be, how high what stands in its way is, and the doors. The view asks its
// models, and a test has rooms of its own.
#pragma once

#include <vector>

#include "view/door.h"

namespace beyond {

class RoomModels;

class EyeRooms {
public:
    static constexpr int kNone = -1;
    struct Edges {
        double left = 0, top = 0, right = 0, bottom = 0;
    };

    virtual ~EyeRooms() = default;
    virtual int room_at(double x, double y) const = 0;             // its number, or kNone
    virtual bool is_closed(int room) const = 0;                    // it has walls all around and no sky over it,
    virtual double foot_of(int room) const = 0;                    // which stand on this floor
    virtual bool is_free(int room, double x, double y) const = 0;  // a place in it that is no wall, and no way through one, which is too narrow to go around him
    virtual double top_at(double x, double y) const = 0;           // under the open sky: how high what one cannot look through stands there
    virtual double floor_at(double x, double y) const = 0;         // on which somebody stands there
    virtual bool has_house(double, double) const { return false; }  // under the eaves of one, too
    virtual const std::vector<Door>& doors() const = 0;
    virtual Edges edges() const = 0;                               // around all that is in the picture
};

class ModelRooms : public EyeRooms {
public:
    // `is_below`: he is on the lower floor, and what leads over it is a bridge over his head.
    ModelRooms(const RoomModels& rooms, bool is_below) : rooms_(rooms), is_below_(is_below) {}

    int room_at(double x, double y) const override;
    bool is_closed(int room) const override;
    double foot_of(int room) const override;
    bool is_free(int room, double x, double y) const override;
    double top_at(double x, double y) const override;
    double floor_at(double x, double y) const override;
    bool has_house(double x, double y) const override;
    const std::vector<Door>& doors() const override;
    Edges edges() const override;

private:
    const RoomModels& rooms_;
    const bool is_below_;
};

}  // namespace beyond
