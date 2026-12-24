#include "view/carving_faces.h"

#include <algorithm>
#include <cmath>

#include "view/solids.h"

namespace beyond {

namespace {

constexpr double kCell = Carving::kCell;
constexpr double kEnough = 0.45;   // of the cells around a place. Where there are fewer, the body has ended
constexpr double kRound = 1.2;     // so many pixels before that its surface begins to bend down
constexpr double kBulge = 0.9;     // so far what is made of something else stands out from the rest
constexpr double kBehind = 1.5;    // the top of the wall lies over what is behind its edge
constexpr double kInset = 0.3;
// The drawings have dark lines around them. What is close to its end takes its colour from further inside.
constexpr double kLine = 1.5, kOnLine = 0.5, kReach = 3;

// How much a cell counts for a place so many cells away from its middle. All of them together are 1.
double share(double away) {
    away = std::fabs(away);
    return away < 0.5 ? 0.75 - away * away : away < 1.5 ? 0.5 * (1.5 - away) * (1.5 - away) : 0;
}
double close_share(double away) { return std::max(1 - std::fabs(away), 0.0); }

// How far from the end of the body a place is, in pixels, when so much of what is around it belongs to it. Right for the first two of them.
double inside_by(double cover) {
    constexpr double kOneIn = 0.833;
    return kCell * (cover < kOneIn ? (cover - kEnough) / 0.766 : 0.5 + (cover - kOneIn) * 3.5);
}

class CarvingFaces {
public:
    CarvingFaces(const Carving& carving, const WallFrame& frame, const CarvingSpot& spot, double more_u, std::vector<Corner>& to);
    std::vector<uint32_t> add();

private:
    // A place on the surface, in pixels of the carving.
    struct Point {
        double along = 0, down = 0;
        double cover = 0;               // how much of what is around it belongs to the body
        double high = 0, out = 0;       // in pixels, and with its round edge
        double light = 1;
        double turned = 0, sunk = 0;    // how far the surface turns to the right and down there
        double aside = 0, under = 0;    // the way out of the body
        bool is_in() const { return cover >= kEnough; }
    };
    struct Shape {
        std::vector<Point> points;
        bool is_other = false;
    };

    int height(int column, int row) const;
    bool belongs(int column, int row, bool only_other) const { return height(column, row) >= 0 && (!only_other || carving_.is_other(column, std::max(row, int{carving_.cap}))); }
    double cover_at(double along, double down, bool only_other) const;
    double high_at(double along, double down) const;
    double light_at(double along, double down, double high) const;
    void blur();
    Shape shape_of(bool only_other) const;
    void round_off(Point& point, bool is_other) const;
    Point end_between(const Point& in, const Point& out, bool is_other) const;
    const Point& point(const Shape& shape, int column, int row) const { return shape.points[static_cast<size_t>(row * (columns_ + 1) + column)]; }

    Corner corner(const Point& at, double out, const WallFrame::Place& way, double light, int matter, double inside) const;
    int matter_of(const Shape& shape) const { return shape.is_other ? carving_.other | carving_.flags : static_cast<int>(carving_.own); }
    double line_of(const Point& at, const Shape& shape) const;
    void add_cell(const Shape& shape, int& column, int row);
    void add_side(const Point& from, const Point& to, const Shape& shape);
    void add_cap(const Shape& shape);

    const Carving& carving_;
    const WallFrame& frame_;
    const CarvingSpot& spot_;
    const double step_, more_u_;
    const bool turned_;
    const double fine_down_;       // pixels from one row of points to the next. There is one for each pixel along the wall
    const int columns_, rows_;     // of the faces between them
    std::vector<double> around_;   // how high everything around each cell is
    std::vector<Corner>& to_;
};

bool is_aside(const WallFrame& frame) { return frame.side() == WallFrame::kWest || frame.side() == WallFrame::kEast; }

// One hardly sees anything of what is below each other on a wall at a side.
CarvingFaces::CarvingFaces(const Carving& carving, const WallFrame& frame, const CarvingSpot& spot, double more_u, std::vector<Corner>& to)
    : carving_(carving), frame_(frame), spot_(spot), step_(Carving::kStep * spot.stretch), more_u_(more_u), turned_(is_aside(frame)),
      fine_down_(turned_ ? 2 : 1), columns_(carving.columns * Carving::kCell + 1),
      rows_(static_cast<int>((carving.rows - carving.cap) * kCell / fine_down_) + 1), to_(to) {
    blur();
}

// What is above the edge of the wall goes on like the first row below it.
int CarvingFaces::height(int column, int row) const {
    if (column < spot_.first || column > spot_.last) return Carving::kNothing;
    return carving_.height(column, std::max(row, int{carving_.cap}));
}

double CarvingFaces::cover_at(double along, double down, bool only_other) const {
    const double x = along / kCell, y = down / kCell;
    const int column = static_cast<int>(std::floor(x)), row = static_cast<int>(std::floor(y));
    double sum = 0;
    for (int at = 0; at < 9; at++) {
        const int here = column + at % 3 - 1, line = row + at / 3 - 1;
        if (belongs(here, line, only_other)) sum += share(x - here - 0.5) * share(y - line - 0.5);
    }
    return sum;
}

// Between the cells around a place that belong to it. Below 0 if none does.
double CarvingFaces::high_at(double along, double down) const {
    const double x = along / kCell - 0.5, y = down / kCell - 0.5;
    const int column = static_cast<int>(std::floor(x)), row = static_cast<int>(std::floor(y));
    double sum = 0, all = 0;
    for (int at = 0; at < 4; at++) {
        const int here = column + at % 2, line = row + at / 2, high = height(here, line);
        if (high < 0) continue;
        const double much = close_share(x - here) * close_share(y - line);
        sum += much * high;
        all += much;
    }
    return all > 0.001 ? sum / all * step_ : -1;
}

void CarvingFaces::blur() {
    around_.resize(static_cast<size_t>(carving_.columns * carving_.rows));
    for (int row = 0; row < carving_.rows; row++) {
        for (int column = 0; column < carving_.columns; column++) {
            double sum = 0;
            for (int at = 0; at < 25; at++) {
                const int across = at % 5 - 2, below = at / 5 - 2;
                sum += std::max(height(column + across, row + below), 0) * (3 - std::abs(across)) * (3 - std::abs(below));
            }
            around_[static_cast<size_t>(row * carving_.columns + column)] = sum / 81 * step_;
        }
    }
}

// What lies lower than everything around it gets less light, and an edge that is worn off a little more.
double CarvingFaces::light_at(double along, double down, double high) const {
    const double x = along / kCell - 0.5, y = down / kCell - 0.5;
    const int column = static_cast<int>(std::floor(x)), row = static_cast<int>(std::floor(y));
    double around = 0;
    for (int at = 0; at < 4; at++) {
        const int here = std::clamp(column + at % 2, 0, carving_.columns - 1), line = std::clamp(row + at / 2, 0, carving_.rows - 1);
        around += around_[static_cast<size_t>(line * carving_.columns + here)] * close_share(x - (column + at % 2)) * close_share(y - (row + at / 2));
    }
    return 1 - std::clamp((around - high) * 0.28, 0.0, 0.5);
}

// Its edge. What is made of something else is a drop on the rest.
void CarvingFaces::round_off(Point& point, bool is_other) const {
    const double wide = is_other ? kRound : std::min(kRound, point.high * 0.8), missing = std::max(wide - std::max(inside_by(point.cover), 0.0), 0.0);
    double falls = 0;
    if (missing > 0) falls = std::min(missing / std::sqrt(std::max(wide * wide - missing * missing, 0.05)), 1.6);
    const double drop = missing > 0 ? wide - std::sqrt(std::max(wide * wide - missing * missing, 0.0)) : 0;
    const double bulge = is_other ? kBulge * std::max(spot_.stretch, 0.5) : 0;
    point.out = is_other ? point.high + bulge * (1 - drop / wide) : point.high - drop;
    if (is_other) falls *= bulge;
    point.turned += point.aside * falls;
    point.sunk += point.under * falls;
    point.light *= 1 + 0.14 * missing / kRound;
}

// The points lie between the edges of the cells, so that no face is only a sliver.
CarvingFaces::Shape CarvingFaces::shape_of(bool only_other) const {
    Shape shape;
    shape.is_other = only_other;
    shape.points.resize(static_cast<size_t>((columns_ + 1) * (rows_ + 1)));
    const auto at = [&](int column, int row) -> Point& { return shape.points[static_cast<size_t>(row * (columns_ + 1) + column)]; };
    for (int row = 0; row <= rows_; row++) {
        for (int column = 0; column <= columns_; column++) {
            Point& point = at(column, row);
            point.along = column - 0.5;
            point.down = (row - 0.5) * fine_down_ + carving_.cap * kCell;
            point.cover = cover_at(point.along, point.down, only_other);
            point.high = high_at(point.along, point.down);
        }
    }
    for (int row = 0; row <= rows_; row++) {
        for (int column = 0; column <= columns_; column++) {
            Point& point = at(column, row);
            const Point &left = at(std::max(column - 1, 0), row), &right = at(std::min(column + 1, columns_), row);
            const Point &over = at(column, std::max(row - 1, 0)), &below = at(column, std::min(row + 1, rows_));
            const double aside = left.cover - right.cover, under = (over.cover - below.cover) / fine_down_, size = std::hypot(aside, under);
            point.aside = size > 0.02 ? aside / size : 0;
            point.under = size > 0.02 ? under / size : 0;
            if (!point.is_in()) continue;
            const auto slope = [&](const Point& before, const Point& after, double apart) {
                const double from = before.high < 0 ? point.high : before.high, to = after.high < 0 ? point.high : after.high;
                return (from - to) / apart;
            };
            point.turned = slope(left, right, 2);
            point.sunk = slope(over, below, 2 * fine_down_);
            point.light = light_at(point.along, point.down, point.high);
        }
    }
    for (Point& point : shape.points) {
        if (point.is_in()) round_off(point, only_other);
    }
    return shape;
}

CarvingFaces::Point CarvingFaces::end_between(const Point& in, const Point& out, bool is_other) const {
    const double part = (in.cover - kEnough) / std::max(in.cover - out.cover, 1e-6);
    const auto between = [&](double Point::* what) { return in.*what + (out.*what - in.*what) * part; };
    Point end;
    end.along = between(&Point::along);
    end.down = between(&Point::down);
    end.cover = kEnough;
    end.high = std::max(high_at(end.along, end.down), 0.0);
    end.light = in.light;
    const double aside = between(&Point::aside), under = between(&Point::under), size = std::max(std::hypot(aside, under), 0.001);
    end.aside = aside / size;
    end.under = under / size;
    round_off(end, is_other);
    return end;
}

// --- Corners ---------------------------------------------------------------------------------------------------------

double CarvingFaces::line_of(const Point& at, const Shape& shape) const {
    const double line = shape.is_other && carving_.outlined ? kOnLine : kLine;
    return line * std::max(1 - std::max(inside_by(at.cover), 0.0) / kReach, 0.0);
}

// `inside` is how much further inside it finds its colour.
Corner CarvingFaces::corner(const Point& point, double out, const WallFrame::Place& way, double light, int matter, double inside) const {
    double along = point.along, down = point.down;
    if (spot_.shaded > 0) {
        constexpr double kPost = 4, kBeside = 3;  // pixels
        const double side = std::min(along, carving_.columns * kCell - along) - kPost;
        light *= 1 - 0.55 * std::clamp(std::max(1 - down / spot_.shaded, 1 - side / kBeside), 0.0, 1.0);
    }
    const bool plain = carving_.plain_down > 0 && (matter & 31) == carving_.own;
    const double picture_along = plain ? carving_.plain_along : along - point.aside * inside, picture_down = plain ? carving_.plain_down : down - point.under * inside;
    down += spot_.down - carving_.cap * kCell;
    // In a corner of the room it ends where the other wall begins.
    along = std::clamp(along + spot_.along, frame_.first(down), std::max(frame_.last(down), frame_.first(down)));
    const WallFrame::Place at = frame_.at(along, down, out + spot_.out);
    // Beside its own picture there may be another one.
    const auto within = [](double place, double size) { return std::clamp(place, kInset, size - kInset); };
    const WallFrame::Shown shown = frame_.shown(within(picture_along + spot_.along, frame_.wide()), within(picture_down + spot_.down, frame_.tall()));
    const double open = (0.70 + 0.30 * frame_.up(down)) * light;
    return {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(way.x, way.y, 255 * open, matter),
            static_cast<float>(shown.u + more_u_), static_cast<float>(shown.v)};
}

// --- Faces -----------------------------------------------------------------------------------------------------------

// From where the body ends down to the wall.
void CarvingFaces::add_side(const Point& from, const Point& to, const Shape& shape) {
    constexpr double kTowardsY = 0.559, kTowardsZ = 0.829, kLower = 0.60;
    const double aside = from.aside + to.aside, under = from.under + to.under, size = std::max(std::hypot(aside, under), 0.001);
    const WallFrame::Place way = frame_.way(aside / size, under / size, 0.25);
    // What faces down or away from the camera is never seen.
    if (way.y * kTowardsY + way.z * kTowardsZ < 0.02 || std::max(from.out, to.out) < 0.2) return;
    const double wall = under / size < -0.5 ? -kBehind : -0.3;
    const int matter = matter_of(shape);
    for (const Point* const at : {&from, &to}) to_.push_back(corner(*at, at->out, frame_.way(at->turned, at->sunk, 1), at->light, matter, line_of(*at, shape)));
    for (const Point* const at : {&from, &to}) to_.push_back(corner(*at, wall, way, kLower, matter, line_of(*at, shape) + 0.8));
}

// One of them, or some beside each other.
void CarvingFaces::add_cell(const Shape& shape, int& column, int row) {
    const Point* const around[4] = {&point(shape, column, row), &point(shape, column + 1, row), &point(shape, column + 1, row + 1), &point(shape, column, row + 1)};
    const int count = around[0]->is_in() + around[1]->is_in() + around[2]->is_in() + around[3]->is_in();
    if (count == 0) return;
    const int matter = matter_of(shape);
    const auto put = [&](const Point& at) { to_.push_back(corner(at, at.out, frame_.way(at.turned, at.sunk, 1), at.light, matter, line_of(at, shape))); };
    if (count == 4) {
        const auto is_level = [](const Point& a, const Point& b) {
            constexpr double kSame = 0.004;
            return std::fabs(a.out - b.out) < kSame && std::fabs(a.turned) + std::fabs(a.sunk) + std::fabs(b.turned) + std::fabs(b.sunk) < kSame * 4 &&
                std::fabs(a.light - b.light) < kSame && a.cover > 0.99 && b.cover > 0.99;
        };
        int last = column + 1;
        const auto goes_on = [&](int at) {
            return is_level(point(shape, at, row), *around[0]) && is_level(point(shape, at, row + 1), *around[3]) && is_level(point(shape, at, row), *around[3]);
        };
        if (goes_on(last)) {
            const int most = turned_ ? column + 4 : columns_;
            while (last < most && goes_on(last + 1)) last++;
        }
        put(*around[0]);
        put(point(shape, last, row));
        put(*around[3]);
        put(point(shape, last, row + 1));
        column = last - 1;
        return;
    }
    // Around the cell: what is in, and where the body ends between two of its corners
    Point ring[8];
    int size = 0, leaves = -1, comes = -1;
    for (int i = 0; i < 4; i++) {
        const Point &here = *around[i], &next = *around[(i + 1) % 4];
        if (here.is_in()) ring[size++] = here;
        if (here.is_in() == next.is_in()) continue;
        (here.is_in() ? leaves : comes) = size;
        ring[size++] = here.is_in() ? end_between(here, next, shape.is_other) : end_between(next, here, shape.is_other);
    }
    if (!shape.is_other && leaves >= 0 && comes >= 0) add_side(ring[leaves], ring[comes], shape);
    for (int i = 1; i + 1 < size; i += 2) {
        const Point &second = ring[i], &third = ring[i + 1], &fourth = ring[std::min(i + 2, size - 1)];
        put(ring[0]);
        put(second);
        put(fourth);
        put(third);
    }
}

// Its level top, from the edge of the wall to its own front.
void CarvingFaces::add_cap(const Shape& shape) {
    const WallFrame::Place up = frame_.way(0, -1, 0.15), edge = frame_.way(0, -0.8, 0.8);
    const double most = carving_.cap * kCell;
    for (int column = 0; column < columns_; column++) {
        Point ends[2] = {point(shape, column, 0), point(shape, column + 1, 0)};
        if (!ends[0].is_in() || !ends[1].is_in()) continue;
        for (const bool front : {false, true}) {
            for (Point& at : ends) {
                at.down = most;
                at.under = front ? 0.5 / most : 1;  // its picture is above the first row
                to_.push_back(corner(at, front ? at.out : -kBehind, front ? edge : up, 1, carving_.own, most - 0.5));
            }
        }
    }
}

std::vector<uint32_t> CarvingFaces::add() {
    std::vector<uint32_t> ends;
    const size_t before = to_.size();
    const Shape own = shape_of(false), other = shape_of(true);
    const bool has_other = std::any_of(other.points.begin(), other.points.end(), [](const Point& point) { return point.is_in(); });
    const int lines = turned_ ? 1 : 2;  // of faces for each row of the carving, and one more
    // From the foot of the wall to its top, and on the walls at the sides from the north to the south.
    for (int row = rows_ - 1; row >= 0; row--) {
        for (const Shape* const shape : {&own, &other}) {
            if (shape->is_other && !has_other) continue;
            if (frame_.side() == WallFrame::kWest) {
                for (int column = columns_ - 1; column >= 0; column--) {
                    int at = column;
                    add_cell(*shape, at, row);
                }
            } else {
                for (int column = 0; column < columns_; column++) add_cell(*shape, column, row);
            }
        }
        if (row == 0 && carving_.cap > 0) add_cap(own);
        if (row % lines == 0 && row < rows_ - 1) ends.push_back(static_cast<uint32_t>((to_.size() - before) / 4));
    }
    return ends;
}

}  // namespace

std::vector<uint32_t> add_carving(const Carving& carving, const WallFrame& frame, const CarvingSpot& spot, double more_u, std::vector<Corner>& to) {
    return CarvingFaces(carving, frame, spot, more_u, to).add();
}

void add_wall_shade(const WallShade& shade, const WallFrame& frame, std::vector<Corner>& to) {
    constexpr double kOut = 0.2;
    const double middle = (shade.top + shade.bottom) / 2, left = std::max(shade.left, frame.first(middle)), right = std::min(shade.right, frame.last(middle));
    if (right <= left) return;
    for (int i = 0; i < 4; i++) {
        const WallFrame::Place at = frame.at(i % 2 ? right : left, i / 2 ? shade.bottom : shade.top, kOut);
        to.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z),
                      body_colour(i % 2 ? 1 : -1, i / 2 ? 1 : -1, 255 * shade.dark, Matter::kShade), 0, 0});
    }
}

}  // namespace beyond
