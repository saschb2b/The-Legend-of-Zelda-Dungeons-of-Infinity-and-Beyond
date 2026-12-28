// What the machines and the furniture of the arcade are joined from (arcade_machines.h, arcade_furniture.h): boards that are cut out along a
// line, panels between them, thick glass that bulges, and small round things on those.
#pragma once

#include <vector>

#include "view/modeller.h"
#include "view/thing_shapes.h"

namespace beyond {

// A line as one sees it from the side, from the top to the foot: x is how far to the south, and y how high.
using Side = std::vector<Dot>;

class Joinery {
public:
    using Paint = Modeller::Paint;
    using Picture = Modeller::Picture;

    Joinery(const SolidPlace& place, bool fine, ShapeFaces& to);
    // x to the right, y to the south from the foot of the picture, z up
    Modeller& room() { return room_; }
    bool fine() const { return fine_; }
    int scene() const { return place_.scene; }

    // A board that stands upright from `left` to `right`, from `back` to a line: its two sides, and later, over what it holds, its round edge.
    void board(const Side& line, double left, double right, double back, const Paint& paint);
    void edge(const Side& line, double left, double right, double back, const Paint& paint);
    void close(double left, double right, double back, double high, double foot, const Paint& paint);  // its end at the back, for an eye that goes around it
    // Between two boards, from an upper edge to a lower one. What is on it has places of its own: x from the left, y down, z out of it.
    Modeller panel(double left, double right, const Dot& upper, const Dot& lower, const Paint& paint);
    Modeller on(double left, const Dot& upper, const Dot& lower) const;
    static double length(const Dot& upper, const Dot& lower);
    // Something that lies at such a height. Its places are those of the picture: row 0 is at `y`.
    Modeller lying(double y, double z) const;

    // On such a panel
    static void show(Modeller& to, const Picture& picture, const Picture& where, double z, double bulge, const Paint& paint);  // on glass
    static void glass(Modeller& to, const Picture& where, double z, double bulge, const Paint& paint);
    static void dome(Modeller& to, double x, double y, double z, double radius, double high, const Paint& paint, int pieces = 8);
    static void bar(Modeller& to, const Picture& where, double from, double till, const Paint& paint);  // a small block with worn edges
    static void tube(Modeller& to, const std::vector<Dot>& line, double z, double half, const Paint& paint);  // lies along a line, and is so thick
    static void puff(Modeller& to, const Vector& middle, const Vector& size, const Paint& paint, int pieces = 8);  // a ball from few faces

    void foot(double x, double y, double wide, double deep, bool round = false);
    // What closes it at its back, from so high down to its foot. The camera looks from the south, so there it only throws a shadow (finish_joinery).
    void back(double left, double right, double y, double high, double foot = 0);
    void vents(double middle, double y, double top, int rows = 4);  // slots in that board, through which the warm air of a machine gets out
    void shade(double left, double right, double y, double high, double low = 0);  // a board inside of something round, which throws its shadow. Nobody ever sees it

private:
    void to_north(const Picture& where, double y, const Paint& paint);  // something flat that looks there. Its places are x and z

    const bool fine_;
    const SolidPlace place_;
    Modeller room_;
    ShapeFaces& to_;
};

// Leaves out what is turned away from the camera, and adds what only throws a shadow or is seen in a mirror below it. `rough` is the same body in
// its lighter form: nobody sees more in a mirror. Of what is turned away, faces of less than half `smallest` pixels throw no shadow that one sees, and go. What rocks to both
// sides by an angle keeps what one sees then.
constexpr double kNoShadow = 6;
void finish_joinery(const ShapeFaces& rough, ShapeFaces& to, double smallest = kNoShadow, double rocks = 0);

}  // namespace beyond
