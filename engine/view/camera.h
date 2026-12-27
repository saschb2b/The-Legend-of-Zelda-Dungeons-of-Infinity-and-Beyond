// The tilted camera: it looks at the floor from the south, 34 degrees off the vertical, away from the middle of the picture. In a room it
// stands still, whatever the player does: walls that lean when somebody walks look like trees in the wind.
//
// Its matrices are for a surface that shows the whole view. What stands on the floor keeps the shape that it has in the flat picture.
// Everything that asks where the picture shows something asks here.
#pragma once

#include <algorithm>

#include "draw/matrix.h"
#include "view/props.h"

namespace beyond {

class TiltedCamera {
public:
    static constexpr double kWidth = 256, kHeight = 224;  // what the flat picture shows of the room
    static constexpr double kCosine = 0.82903757255504162, kSine = 0.55919290347074683;

    double x = 0, y = 0;  // the upper left corner of that

    struct Point {        // in the picture, in pixels of the flat one, and how large something is there
        double x, y, size;
    };

    // Another view than the game's, which has to be taken before anything else is asked. What stands keeps its shape in it, too.
    struct Shot {
        double x = 0, y = 0, z = 0;    // the point in the middle of the picture
        double away = 460, tilt = 34;  // from the eye to it, and off the vertical in degrees
        double width = 256, height = 224;  // of the picture there, in pixels of the game
        double north = 0, south = 0;   // the rows of the floor that it shows
        double crowns = 0;             // and the last one with something that reaches into the picture
        double up = 0;                 // all of it stands so much higher in the picture, and the eye still looks the same way
    };
    void take(const Shot& shot);
    // Shows so much more on its sides, in pixels of the picture. The eye does not move, so the rest of the picture stays exactly as it is.
    struct Sides {
        double left = 0, top = 0, right = 0, bottom = 0;
        bool operator==(const Sides& other) const { return left == other.left && top == other.top && right == other.right && bottom == other.bottom; }
        bool operator!=(const Sides& other) const { return !(*this == other); }
        bool reaches(const Sides& other) const { return left >= other.left && top >= other.top && right >= other.right && bottom >= other.bottom; }
    };
    void widen(const Sides& more);
    void widen(double across, double down);  // the same evenly: so many times as much of it across and down
    // The game's camera, which keeps that wherever it goes and whatever it is aimed at.
    void show_beside(const Sides& more);
    const Sides& sides() const { return more_; }
    Rectangle own_part() const;  // where the picture shows what it would without that, from 0 to 1
    void look_at(double left, double top) { x = left - more_.left, y = top - more_.top; }  // the corner of the game's own picture
    double own_width() const { return width_ - more_.left - more_.right; }     // of the picture without all that,
    double own_height() const { return height_ - more_.top - more_.bottom; }
    double own_row(const Point& at) const { return (at.y - more_.top) / own_height(); }  // and where in it a place of this one is, from 0 to 1, or beyond it
    double times() const { return width_ * height_ / (own_width() * own_height()); }     // so many times as large is this one
    static Sides reach_of(const Sides& more);  // so far beyond the game's picture the floor goes that such a camera shows
    // One on the way from one of them to another, with `part` from 0 to 1.
    static TiltedCamera between(const TiltedCamera& from, const TiltedCamera& to, double part);
    // The same for two of the game's, which are only at another place, over another rim, or nearer.
    static TiltedCamera on_the_way(const TiltedCamera& from, const TiltedCamera& to, double part);
    double width() const { return width_; }
    double height() const { return height_; }
    double cosine() const { return cosine_; }
    double sine() const { return sine_; }
    double west() const { return x + west_; }  // the columns of the floor that it shows at its far end, where these are most,
    double east() const { return x + width_ + east_; }
    // So far beyond both sides of its picture stands what can still reach into it: this much in the game's, and more in a wide one, whose far end shows more.
    double aside(double usual) const { return std::max(usual, 6 - west_); }
    double north() const { return y + north_; }
    double south() const { return y + south_ + beyond_; }  // the last row with something that reaches into the picture,
    double floor() const { return y + south_; }            // and the last one of the floor
    double focal() const { return across_ * width_ / 2; }  // how far away something has the size of its picture
    double middle() const { return x + width_ / 2 * (1 + off_x_); }  // the column below the eye
    Point lens() const { return {width_ / 2 * (1 + off_x_), height_ / 2 * (1 + off_y_), 1}; }  // where the picture shows what lies straight before it
    bool is_low() const { return low_ > 0; }  // whether it is such a view, which has a horizon
    double low() const { return low_; }       // how much of that is left on the way to the game's, from 1 to 0

    // The floor meets the bottom edge of the picture. The top edge meets the raised rim at the end of a room (1), and the floor where
    // the room goes on (0).
    void aim(double rim);
    double rim() const { return rim_; }
    double upright() const { return upright_; }  // how much what stands is stretched to keep its shape

    // For a moment everything is so much larger around a point of the picture, which stays where it is. 1 and more, so nothing comes
    // into the picture that is not in it anyway.
    void come_near(const Point& around, double size);

    Matrix projection() const;
    Matrix ground(double height = 0) const;        // for what is drawn flat, spread over the floor at a height
    Matrix standing(const Spot& spot) const;       // for what is drawn flat, upright at a place
    Matrix mirrored(const Spot& spot, double below) const;  // the same upside down under its feet, which are `below` its spot
    Matrix flat() const;                           // for what covers the whole picture

    // On a canvas with one pixel for each of the game, what is drawn in pixels stays sharp only if each of its own is a whole one there. So it has the
    // size of the flat picture however far away it is, and lies where that has it but for this, as standing() would move its foot.
    struct Moved {
        double x, y;
    };
    Moved moved(const Spot& spot, double middle) const;
    // `left` and `top` are a corner of its pixels in the flat picture. What moves together has to be moved by the same.
    Matrix in_pixels(const Moved& by, double left, double top) const;

    // What a pixel of the height of something upright adds to its place on the floor, so that it faces the camera, as standing() does it.
    struct Way {
        float x, y, z;
    };
    Way lean() const;
    Way eye() const;  // where it is in the room

    // The other way around: where over a place of the room is what the picture shows at a pixel so far `up` in something upright there?
    // All of that is as far away as its foot, and what is really high is closer to the eye.
    struct Above {
        double x, z;
    };
    Above above(double at_x, double at_y, double height, double up) const;

    // The game's camera runs from one room to the next at one speed. How far this one is when that has gone `part` of the way: it sets off
    // at half that speed, so that who walks out of the picture stays in it, and arrives softly, but at the same time.
    static double passage(double part) { return part * (0.5 + part * (2 - 1.5 * part)); }

    // The picture shows a place of the floor in the row (y * at[0] + at[1]) / (y * at[2] + at[3]), from 0 at its top to 1. For shaders.
    struct Rows {
        float at[4];
    };
    Rows rows() const;

    // The place at this height that the picture shows there.
    struct Place {
        double x, y;
    };
    Place place_at(double across, double down, double height) const;
    // So high over a place of the floor the picture ends, at its top or at a side. What goes up as far as that has no end that one sees.
    double top_over(double at_x, double at_y) const;

    // Where the picture shows a point of the room.
    Point project(double at_x, double at_y, double height) const { return project(x, y, at_x, at_y, height); }
    // And where the game's own picture does it, for a camera at another place.
    Point in_game(double camera_x, double camera_y, double at_x, double at_y, double height) const;

private:
    Point project(double camera_x, double camera_y, double at_x, double at_y, double height) const;
    double axis() const { return y + height_ / 2 * (1 + off_y_); }  // the row that lies in the middle of the lens
    double row_at(double down) const;                               // of the floor, which the picture shows so far below its top edge

    double width_ = kWidth, height_ = kHeight, cosine_ = kCosine, sine_ = kSine, away_ = 460, north_ = 0, south_ = kHeight, west_ = 0, east_ = 0;
    double low_ = 0, beyond_ = 0;
    double rim_ = 1;
    double shift_ = 0, across_ = 1, down_ = 1, upright_ = 1;  // of the lens, from the camera's distance and tilt
    Sides more_;                                              // than aim() and take() give it,
    double off_x_ = 0, off_y_ = 0;                            // and where the axis of the lens meets the picture then, from -1 to 1
    double near_ = 1, near_x_ = 0, near_y_ = 0;               // how near it has come, and to where: from -1 to 1 in the picture
};

}  // namespace beyond
