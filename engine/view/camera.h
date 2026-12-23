// The tilted camera: it looks at the floor from the south, 34 degrees off the vertical, away from the middle of the picture.
//
// Its matrices are for a surface that shows the whole view. What stands on the floor keeps the shape that it has in the flat picture.
// Everything that asks where the picture shows something asks here.
#pragma once

#include "draw/matrix.h"
#include "view/props.h"

namespace beyond {

class TiltedCamera {
public:
    static constexpr double kWidth = 256, kHeight = 224;  // what the flat picture shows of the room
    static constexpr double kCosine = 0.82903757255504162, kSine = 0.55919290347074683;

    double x = 0, y = 0;  // the upper left corner of that

    // The floor meets the bottom edge of the picture. The top edge meets the raised rim at the end of a room (1), and the floor where
    // the room goes on (0).
    void aim(double rim);
    double rim() const { return rim_; }
    double upright() const { return upright_; }  // how much what stands is stretched to keep its shape

    // The eye moves a little against the player's place in the picture, from -1 to 1 in both directions. The upper floor stays where
    // it is, and everything moves against it that is higher or lower. So walking shows how deep a room is, and aiming stays the same.
    // `part` is how much of the way it goes in this picture.
    void follow(double across, double down, double part);
    void look_straight() { eye_x_ = eye_y_ = 0; }

    Matrix projection() const;
    Matrix ground(double height = 0) const;        // for what is drawn flat, spread over the floor at a height
    Matrix standing(const Spot& spot) const;       // for what is drawn flat, upright at a place
    Matrix mirrored(const Spot& spot, double below) const;  // the same upside down under its feet, which are `below` its spot
    Matrix flat() const;                           // for what covers the whole picture

    // Where the picture shows a point of the room, in pixels of the flat one, and how large. For a camera at another place.
    struct Point {
        double x, y, size;
    };
    Point project(double camera_x, double camera_y, double at_x, double at_y, double height) const;
    Point project(double at_x, double at_y, double height) const { return project(x, y, at_x, at_y, height); }

private:
    double rim_ = 1;
    double shift_ = 0, across_ = 1, down_ = 1, upright_ = 1;  // of the lens, from the camera's distance and tilt
    double eye_x_ = 0, eye_y_ = 0;                            // how far a point moves for every pixel of its height
};

}  // namespace beyond
