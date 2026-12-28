#include "catalogue/mesh.h"

#include <cmath>
#include <iterator>
#include <numeric>
#include <tuple>

#include "catalogue/judge.h"
#include "catalogue/lean.h"
#include "catalogue/portraits.h"
#include "catalogue/triangles.h"

namespace beyond {

namespace {

// None of the lengths below is one that a builder would choose, so it does not depend on the last digit of a number whether something is right.
constexpr double kHalfTurn = 3.14159265358979, kDegree = kHalfTurn / 180;
constexpr double kGameAbove = 56;  // degrees over the horizon, where the camera of the game is
constexpr double kNear = 0.47;     // What comes as near to something as this touches it.

Vector way_to(double around, double above) { return {-std::sin(around * kDegree) * std::cos(above * kDegree), std::cos(around * kDegree) * std::cos(above * kDegree), std::sin(above * kDegree)}; }

class Measuring {
public:
    Measuring(const Body& body, const Built& built, Level level)
        : body_(body), built_(built), level_(level), quads_(quads_of(built, &numbers_)), triangles_(triangles_of(quads_, empty_)), nest_(triangles_), sight_(triangles_), marks_(quads_.size()),
          out_(unit(cross(built.ground.across, built.ground.along))) {
        for (const Triangle& one : triangles_) lowest_ = std::min({lowest_, one.a.z, one.b.z, one.c.z});
        const bool on_floor = body.place == Body::kStands || body.place == Body::kLeans;
        floor_ = on_floor ? built.ground.at.z : std::max(built.ground.at.z, lowest_);
        name_corners();
    }
    Mesh all();
    void look(Mesh& found);

private:
    static size_t at(int number) { return static_cast<size_t>(number); }
    void mark(int quad, Mesh::Mark what) { marks_[at(quad)] = static_cast<uint16_t>(marks_[at(quad)] | what); }
    int count(Mesh::Mark what) const {
        return static_cast<int>(std::count_if(marks_.begin(), marks_.end(), [&](uint16_t mark) { return mark & what; }));
    }

    void name_corners();
    std::vector<Vector> eyes() const;
    int unseen();
    void compare();
    void compare_in_plane(int one, int other);
    bool goes_on(const Quad& one, const Quad& other) const;
    void meet_in_plane(int one, int other);
    int spare();
    int fans() const;
    int floating();
    double hanging();

    const Body& body_;
    const Built& built_;
    const Level level_;
    int empty_ = 0;
    std::vector<size_t> numbers_;  // of the quads among the faces of the body
    const std::vector<Quad> quads_;
    const std::vector<Triangle> triangles_;
    const Nest nest_;
    Overlook sight_;
    std::vector<uint16_t> marks_;
    const Vector out_;  // of the wall that it hangs on
    double lowest_ = 1e9, floor_ = 0;
    std::vector<std::array<int, 4>> corners_;  // of each quad: corners in the same place have the same number
    int places_ = 0, count_ = 0;               // of corners, and of parts that share none
    Groups parts_{0}, fields_{0};              // triangles that touch each other, and quads that go on in the same plane
    std::vector<std::pair<int, int>> passed_;  // a quad and a corner of another one that lies between the ends of its edge
};

// Corners that are as good as in one place are one.
void Measuring::name_corners() {
    Places places;
    corners_.reserve(quads_.size());
    for (const Quad& quad : quads_) corners_.push_back({places.of(quad.places[0]), places.of(quad.places[1]), places.of(quad.places[2]), places.of(quad.places[3])});
    places_ = places.count();
}

// --- Seen or not ------------------------------------------------------------------------------------------------------------------------------------------------

// The ways to all eyes that may look at it: the camera over a room, and the one behind the player, which goes around everything and also looks up
std::vector<Vector> Measuring::eyes() const {
    constexpr double kStep = 30, kLowest = 25, kEdge = 0.12;
    const Vector front = way_to(body_.front, 0);
    std::vector<Vector> all;
    for (const double above : {kGameAbove, 30.0, 80.0, 7.0, -12.0, -40.0}) {
        if (body_.place == Body::kEncloses && above < kLowest) continue;
        for (double around = 0; around < 360; around += kStep) {
            const Vector eye = way_to(around, above);
            if (body_.place == Body::kHangs && dot(eye, out_) < kEdge) continue;
            if (body_.place == Body::kLeans && dot(eye, front) < 0) continue;
            all.push_back(eye);
        }
    }
    return all;
}

// How many triangles nobody ever sees
int Measuring::unseen() {
    constexpr double kEyeHeight = 24;  // of the camera behind the player over the floor: from below it only sees what is higher
    constexpr double kClose = 0.12;    // What lies so close over something hides nothing.
    std::vector<int> hidden(triangles_.size()), asked, others;
    std::iota(hidden.begin(), hidden.end(), 0);
    for (const Vector& eye : eyes()) {
        const auto looks_there = [&](int number) {
            const Triangle& one = triangles_[at(number)];
            return dot(one.way, eye) > 0.01 && (eye.z > 0 || body_.place == Body::kHangs || one.middle().z > built_.ground.at.z + kEyeHeight);
        };
        asked.clear(), others.clear();
        std::partition_copy(hidden.begin(), hidden.end(), std::back_inserter(asked), std::back_inserter(others), looks_there);
        if (asked.empty()) continue;
        sight_.look(eye, kClose, asked);
        others.insert(others.end(), asked.begin(), asked.end());
        hidden.swap(others);
    }
    std::vector<int> left(quads_.size());
    for (const Triangle& one : triangles_) left[at(one.quad)]++;
    for (const int number : hidden) {
        const int quad = triangles_[at(number)].quad;
        if (--left[at(quad)] == 0) mark(quad, Mesh::kIsHidden);
    }
    return static_cast<int>(hidden.size());
}

// What the camera of the game sees on a handheld with 640x480: how many triangles that are, for each pixel of the game, and how many are too small or too thin
void Measuring::look(Mesh& found) {
    if (triangles_.empty()) return;  // nothing, or leaves alone
    constexpr double kAcross = 640 / 256.0, kUp = 480 / 224.0 * 1.2;  // pixels for one of the game
    constexpr double kLeast[kLevels] = {2, 10};                       // pixels of a triangle: in the near level it is ten at 1080p
    constexpr double kLong = 4.05, kNarrow = 0.98, kClose = 0.06;
    const Vector eye = way_to(0, kGameAbove), up{0, -eye.z, eye.y};
    std::vector<int> behind;
    for (size_t i = 0; i < triangles_.size(); i++) {
        if (dot(triangles_[i].way, eye) > 0.02) behind.push_back(static_cast<int>(i));
    }
    std::vector<int> seen = behind, shown;
    sight_.look(eye, kClose, behind);
    std::set_difference(seen.begin(), seen.end(), behind.begin(), behind.end(), std::back_inserter(shown));
    int small = 0, thin = 0;
    for (const int number : shown) {
        const Triangle& one = triangles_[at(number)];
        const Vector ways[] = {one.b - one.a, one.c - one.b, one.a - one.c};
        double x[3], y[3], longest = 0;
        for (size_t i = 0; i < 3; i++) x[i] = ways[i].x * kAcross, y[i] = dot(ways[i], up) * kUp, longest = std::max(longest, std::hypot(x[i], y[i]));
        const double twice = std::fabs(x[0] * y[1] - x[1] * y[0]);
        const bool is_small = twice / 2 < kLeast[static_cast<size_t>(level_)], is_thin = longest > kLong && twice / longest < kNarrow;
        small += is_small, thin += is_thin;
        if (is_small || is_thin) mark(one.quad, Mesh::kIsSmall);
    }
    found.numbers[Mesh::kSmall] = small, found.numbers[Mesh::kThin] = thin, found.numbers[Mesh::kDense] = static_cast<int>(shown.size());
    found.covered = sight_.covered(eye);
}

// --- Who does what to others -----------------------------------------------------------------------------------------------------------------------------------------

// How long the line is on which one goes through the other. Where they only touch there is none.
double line_through(const Triangle& one, const Triangle& other) {
    constexpr double kDeep = 0.115;
    const Vector way = cross(one.way, other.way);
    if (length(way) < 0.02) return 0;
    const Vector along = unit(way);
    double from = -1e9, to = 1e9;
    for (const auto& [here, there] : {std::pair{&one, &other}, std::pair{&other, &one}}) {
        const Vector* const corners[] = {&here->a, &here->b, &here->c};
        double away[3];
        for (size_t i = 0; i < 3; i++) away[i] = dot(*corners[i] - there->a, there->way);
        if (std::max({away[0], away[1], away[2]}) < kDeep || std::min({away[0], away[1], away[2]}) > -kDeep) return 0;
        double least = 1e9, most = -1e9;
        for (size_t i = 0; i < 3; i++) {
            const size_t next = (i + 1) % 3;
            if ((away[i] > 0) == (away[next] > 0)) continue;
            const double where = dot(*corners[i] + (*corners[next] - *corners[i]) * (away[i] / (away[i] - away[next])), along);
            least = std::min(least, where), most = std::max(most, where);
        }
        from = std::max(from, least), to = std::min(to, most);
    }
    return std::max(to - from, 0.0);
}

// The area that two triangles in one plane share. The one is cut along the edges of the other.
double shared_area(const Triangle& one, const Triangle& other) {
    std::array<Vector, 9> left{one.a, one.b, one.c}, next;
    size_t count = 3;
    const Vector* const corners[] = {&other.a, &other.b, &other.c};
    for (size_t i = 0; i < 3; i++) {
        const Vector &from = *corners[i], inward = cross(other.way, *corners[(i + 1) % 3] - from);
        size_t kept = 0;
        for (size_t k = 0; k < count; k++) {
            const Vector &here = left[k], &there = left[(k + 1) % count];
            const double in = dot(here - from, inward), then = dot(there - from, inward);
            if (in >= 0) next[kept++] = here;
            if ((in >= 0) != (then >= 0)) next[kept++] = here + (there - here) * (in / (in - then));
        }
        left = next, count = kept;
        if (count < 3) return 0;
    }
    Vector sum;
    for (size_t k = 1; k + 1 < count; k++) sum = sum + cross(left[k] - left[0], left[k + 1] - left[0]);
    return std::fabs(dot(sum, one.way)) / 2;
}

bool touch(const Triangle& one, const Triangle& other) {
    for (const auto& [here, there] : {std::pair{&one, &other}, std::pair{&other, &one}}) {
        for (const Vector& place : {here->a, here->b, here->c, here->middle()}) {
            if (distance(place, *there) < kNear) return true;
        }
    }
    return line_through(one, other) > 0;
}

void Measuring::compare() {
    parts_ = Groups(triangles_.size()), fields_ = Groups(quads_.size());
    std::vector<int> firsts(at(places_), -1), of_quad(quads_.size(), -1);
    for (size_t i = 0; i < triangles_.size(); i++) {
        const int number = static_cast<int>(i), quad = triangles_[i].quad;
        if (of_quad[at(quad)] >= 0) parts_.join(number, of_quad[at(quad)]);
        of_quad[at(quad)] = number;
        for (const int corner : corners_[at(quad)]) {
            int& first = firsts[at(corner)];
            if (first < 0) first = number;
            else parts_.join(number, first);
        }
    }
    for (size_t i = 0; i < triangles_.size(); i++) count_ += parts_.of(static_cast<int>(i)) == static_cast<int>(i);
    constexpr double kLongest = 0.35, kFlat = 0.999;
    nest_.pairs(kNear, [&](int one, int other) {
        const Triangle &here = triangles_[at(one)], &there = triangles_[at(other)];
        if (here.quad == there.quad) return;
        const double same = dot(here.way, there.way);
        if (same > kFlat) compare_in_plane(one, other);
        else if (same > -kFlat && line_through(here, there) > kLongest) mark(here.quad, Mesh::kIsThrough), mark(there.quad, Mesh::kIsThrough);
        if (parts_.of(one) != parts_.of(other) && touch(here, there)) parts_.join(one, other);
    });
}

constexpr double kInPlane = 0.055;

void Measuring::compare_in_plane(int one, int other) {
    constexpr double kArea = 0.25;
    const Triangle &here = triangles_[at(one)], &there = triangles_[at(other)];
    for (const Vector& place : {there.a, there.b, there.c}) {
        if (std::fabs(dot(place - here.a, here.way)) > kInPlane) return;
    }
    if (shared_area(here, there) > kArea) mark(here.quad, Mesh::kIsTwice), mark(there.quad, Mesh::kIsTwice);
    meet_in_plane(here.quad, there.quad);
}

// Whether the one would show what the other shows if it were larger
bool Measuring::goes_on(const Quad& one, const Quad& other) const {
    constexpr double kSameWay = 0.9996, kPixels = 0.4, kLight = 0.05;
    if (one.matter != other.matter || one.painted != other.painted || dot(one.way, other.way) < kSameWay) return false;
    const Vector across = one.places[1] - one.places[0], along = one.places[2] - one.places[0];
    const double xx = dot(across, across), xy = dot(across, along), yy = dot(along, along), all = xx * yy - xy * xy;
    if (all < 1e-6) return false;
    for (size_t i = 0; i < 4; i++) {
        const Vector off = other.places[i] - one.places[0];
        if (std::fabs(dot(off, one.way)) > kInPlane) return false;
        const double x = (dot(off, across) * yy - dot(off, along) * xy) / all, y = (dot(off, along) * xx - dot(off, across) * xy) / all;
        const auto differs = [&](const std::array<double, 4>& from, const std::array<double, 4>& to, double most) {
            return std::fabs(from[0] + x * (from[1] - from[0]) + y * (from[2] - from[0]) - to[i]) > most;
        };
        if (differs(one.columns, other.columns, kPixels) || differs(one.rows, other.rows, kPixels) || differs(one.lights, other.lights, kLight)) return false;
    }
    return true;
}

// Whether two faces lie beside each other along an edge, and which corners lie on an edge of the other one
void Measuring::meet_in_plane(int one, int other) {
    constexpr size_t kRing[] = {0, 1, 3, 2};
    constexpr double kShortest = 0.06;
    const Quad &here = quads_[at(one)], &there = quads_[at(other)];
    if (!goes_on(here, there)) return;
    bool beside = false;
    std::vector<std::pair<int, int>> passed;
    for (const auto& [mine, own, its] : {std::tuple{&here, one, other}, std::tuple{&there, other, one}}) {
        for (size_t i = 0; i < 4; i++) {
            const Vector &from = mine->places[kRing[i]], edge = mine->places[kRing[(i + 1) % 4]] - from;
            const double size = length(edge);
            if (size < kShortest) continue;
            const Vector way = edge * (1 / size);
            double least = 1e9, most = -1e9;
            int count = 0;
            for (size_t k = 0; k < 4; k++) {
                const Vector off = quads_[at(its)].places[k] - from;
                const double along = dot(off, way);
                if (length(off - way * along) > kInPlane) continue;
                least = std::min(least, along), most = std::max(most, along), count++;
                if (along > kShortest && along < size - kShortest) passed.emplace_back(own, corners_[at(its)][k]);
            }
            beside = beside || (count > 1 && std::min(most, size) - std::max(least, 0.0) > kShortest);
        }
    }
    if (!beside) return;
    fields_.join(one, other);
    passed_.insert(passed_.end(), passed.begin(), passed.end());
}

// How many triangles could go. All corners of the triangles in a field have half a turn for each of them. If the whole field were one face, only those of its
// corners would be left that are neither in its middle nor on a straight edge.
int Measuring::spare() {
    struct Angle {
        int field, corner;
        double turn;
        bool of_triangle;
    };
    std::vector<int> sizes(quads_.size());
    for (size_t i = 0; i < quads_.size(); i++) sizes[at(fields_.of(static_cast<int>(i)))]++;
    std::vector<Angle> angles;
    for (const Triangle& one : triangles_) {
        const int field = fields_.of(one.quad);
        if (sizes[at(field)] < 2) continue;
        const Vector* const places[] = {&one.a, &one.b, &one.c};
        for (size_t i = 0; i < 3; i++) {
            const Vector here = unit(*places[(i + 1) % 3] - *places[i]), there = unit(*places[(i + 2) % 3] - *places[i]);
            size_t nearest = 0;
            for (size_t k = 1; k < 4; k++) {
                const auto away = [&](size_t which) { return length(quads_[at(one.quad)].places[which] - *places[i]); };
                if (away(k) < away(nearest)) nearest = k;
            }
            angles.push_back({field, corners_[at(one.quad)][nearest], std::acos(std::clamp(dot(here, there), -1.0, 1.0)), true});
        }
    }
    std::sort(passed_.begin(), passed_.end());
    passed_.erase(std::unique(passed_.begin(), passed_.end()), passed_.end());
    for (const auto& [quad, corner] : passed_) angles.push_back({fields_.of(quad), corner, kHalfTurn, false});
    std::sort(angles.begin(), angles.end(), [](const Angle& one, const Angle& other) { return std::tie(one.field, one.corner) < std::tie(other.field, other.corner); });
    std::vector<double> could_go(quads_.size());
    for (size_t first = 0, next = 0; first < angles.size(); first = next) {
        double turn = 0, own = 0;
        for (; next < angles.size() && angles[next].field == angles[first].field && angles[next].corner == angles[first].corner; next++) turn += angles[next].turn, own += angles[next].of_triangle ? angles[next].turn : 0;
        constexpr double kStraight = 0.03;
        const bool goes = std::fabs(turn - kHalfTurn) < kStraight || std::fabs(turn - 2 * kHalfTurn) < kStraight;
        could_go[at(angles[first].field)] += (own - (goes ? 0 : turn)) / kHalfTurn;
    }
    int all = 0;
    for (size_t i = 0; i < quads_.size(); i++) {
        const int field = fields_.of(static_cast<int>(i));
        if (could_go[at(field)] > 0.5) mark(static_cast<int>(i), Mesh::kIsSpare);
        if (field == static_cast<int>(i)) all += std::max(static_cast<int>(std::lround(could_go[i])), 0);
    }
    return all;
}

int Measuring::fans() const {
    constexpr int kMost = 10;
    std::vector<int> faces(at(places_));
    for (const std::array<int, 4>& names : corners_) {
        for (size_t i = 0; i < 4; i++) faces[at(names[i])] += std::find(names.begin(), names.begin() + i, names[i]) == names.begin() + i;
    }
    return static_cast<int>(std::count_if(faces.begin(), faces.end(), [&](int count) { return count > kMost; }));
}

// Parts that touch neither the ground nor anything that does
int Measuring::floating() {
    if (body_.place == Body::kEncloses) return 0;
    constexpr double kWall = 1.23;
    std::vector<uint8_t> held(triangles_.size()), seen(triangles_.size());
    const auto is_ground = [&](const Vector& place) { return body_.place == Body::kHangs ? std::fabs(dot(place - built_.ground.at, out_)) < kWall : place.z < floor_ + kNear; };
    for (size_t i = 0; i < triangles_.size(); i++) {
        const Triangle& one = triangles_[i];
        if (is_ground(one.a) || is_ground(one.b) || is_ground(one.c)) held[at(parts_.of(static_cast<int>(i)))] = 1;
    }
    int count = 0;
    for (size_t i = 0; i < triangles_.size(); i++) {
        const size_t part = at(parts_.of(static_cast<int>(i)));
        if (held[part]) continue;
        mark(triangles_[i].quad, Mesh::kIsFloating);
        count += !seen[part], seen[part] = 1;
    }
    return count;
}

// What reaches out over whatever carries it: its undersides that have nothing close below them
double Measuring::hanging() {
    if (body_.place == Body::kEncloses || body_.place == Body::kHangs) return 0;
    constexpr double kLooksDown = 0.3, kApart = 1.5, kGap = 1.03, kOverlaps = 0.06;
    double all = 0;
    std::vector<double> free(quads_.size()), whole(quads_.size());
    for (size_t i = 0; i < triangles_.size(); i++) {
        const Triangle& one = triangles_[i];
        if (one.way.z > -kLooksDown) continue;
        const int rows = std::clamp(static_cast<int>(std::sqrt(one.area) / kApart) + 1, 1, 8);
        const double part = one.area * -one.way.z / (rows * rows);
        // The middles of as many small triangles as fit into so many rows
        for (int number = 0; number < rows * rows; number++) {
            const int row = static_cast<int>(std::sqrt(number)), column = number - row * row;
            const double along = (row + (column % 2 ? 1 / 3.0 : 2 / 3.0)) / rows, across = (column / 2 + (column % 2 ? 2 / 3.0 : 1 / 3.0)) / rows;
            const Vector place = one.a + (one.b - one.a) * (along - across) + (one.c - one.a) * across + Vector{0, 0, kOverlaps};
            whole[at(one.quad)] += part;
            if (place.z < floor_ + kGap || nest_.is_blocked(place, {0, 0, -1}, kGap + kOverlaps, static_cast<int>(i))) continue;
            free[at(one.quad)] += part, all += part;
        }
    }
    for (size_t i = 0; i < quads_.size(); i++) {
        if (free[i] > whole[i] * 0.5) mark(static_cast<int>(i), Mesh::kHangs);
    }
    return all;
}

Mesh Measuring::all() {
    Mesh found;
    found.triangles = static_cast<int>(triangles_.size()), found.faces = static_cast<int>(quads_.size());
    found.marks.resize(built_.seen.size() / 4 + built_.behind.size() / 4);
    if (triangles_.empty()) return found;
    compare();
    look(found);
    found.numbers[Mesh::kHidden] = unseen();
    found.numbers[Mesh::kThrough] = count(Mesh::kIsThrough);
    found.numbers[Mesh::kTwice] = count(Mesh::kIsTwice);
    found.numbers[Mesh::kSpare] = spare();
    found.numbers[Mesh::kEmpty] = empty_;
    found.numbers[Mesh::kFans] = fans();
    found.numbers[Mesh::kFloating] = floating();
    found.leans[0] = body_.place == Body::kEncloses ? 0 : lean_of(body_, built_, triangles_);
    found.parts = count_, found.hanging = hanging();
    for (size_t i = 0; i < marks_.size(); i++) found.marks[numbers_[i]] = marks_[i];
    return found;
}

// What a number is a share of: a hundred of them make one, or a pixel does. 0 for what is counted
double whole_of(const Mesh& mesh, int number) {
    switch (number) {
        case Mesh::kThrough:
        case Mesh::kTwice: return mesh.faces / 100.0;
        case Mesh::kSmall:
        case Mesh::kThin: return mesh.numbers[Mesh::kDense] / 100.0;
        case Mesh::kDense: return std::max(mesh.covered, 1.0);
        case Mesh::kFans:
        case Mesh::kFloating:
        case Mesh::kLeans: return 0;
        case Mesh::kLater: return 10;  // of a thousand
        default: return mesh.triangles / 100.0;
    }
}

// The game draws the faces of a body one after the other. Only an eye behind the player has a depth buffer, and what is right because of its place in that order
// alone is missing there. Nobody knows the game's drawings here, so whatever shows one is grey.
int later(const Body& body, const Built& whole, const Built& drawn) {
    constexpr double kSide = 240, kFew = 1, kMany = 4;  // pixels of the picture, and at least and at most so many for one of the game
    static const Paints kGrey({});
    const Extent size = extent_of(whole);
    const double across = std::max(length(size.size()), 1.0);
    Portrait how;
    how.middle = size.middle();
    how.scale = std::clamp(kSide / across, kFew, kMany);
    how.side = static_cast<int>(across * how.scale) + 2;
    return static_cast<int>(std::lround(disorder(drawn, kGrey, how, sight_of(kAround, body, whole)) * 10));
}

}  // namespace

const MeshLimit kMeshLimits[Mesh::kNumbers] = {
    {"hidden", "in a hundred triangles are never seen", {2, 2}, {2, 2}, true},
    {"through", "in a hundred faces run through others", {2, 2}, {2, 2}, true},
    {"twice", "in a hundred faces lie on others", {0.5, 0.5}, {0.5, 0.5}, true},
    {"spare", "in a hundred triangles could be merged with those beside them", {3, 3}, {3, 3}, false},
    {"empty", "in a hundred triangles have no area", {5, 5}, {5, 5}, false},
    {"small", "in a hundred triangles that one sees are too small", {15, 25}, {100, 100}, false},
    {"thin", "in a hundred triangles that one sees are thinner than a pixel", {5, 8}, {20, 20}, false},
    {"dense", "triangles for each pixel of the game that it covers", {2.5, 0.5}, {2.5, 0.5}, false},
    {"fans", "corners in which more than ten faces meet", {0, 0}, {0, 0}, true},
    {"floating", "parts that nothing holds", {0, 0}, {0, 0}, true},
    {"later", "in a hundred parts of what one sees lie behind something nearer and are only drawn later", {3, 3}, {3, 3}, true},
    {"leans", "degrees from the upright, or from the wall behind it", {5, 5}, {5, 5}, true},
};

double share_of(const Mesh& mesh, int number) {
    const int many = mesh.numbers[number];
    const double whole = whole_of(mesh, number);
    return whole == 0 ? many : many > 2 ? many / whole : 0;  // One or two are none.
}

double enough_of(const Mesh& mesh, Level level, int number) { return most_of(mesh, level, number) * whole_of(mesh, number); }

double most_of(const Mesh& mesh, Level level, int number) {
    constexpr double kSmall = 300, kEnough[kLevels] = {500, 160};  // pixels of the game that it covers, and so many triangles that one sees are fine in any case
    const auto far = static_cast<size_t>(level);
    const MeshLimit& limit = kMeshLimits[number];
    if (mesh.covered >= kSmall) return limit.most[far];
    return number == Mesh::kDense ? std::max(limit.small[far], kEnough[far] / std::max(mesh.covered, 1.0)) : limit.small[far];
}

Mesh measure(const Body& body, const Built& whole, const Built* drawn, Level level) {
    Mesh found = Measuring(body, whole, level).all();
    if (drawn) {
        // The camera of the game does not get the form that an eye behind the player goes around. It may be higher.
        Measuring(body, *drawn, level).look(found);
        int empty = 0;
        found.numbers[Mesh::kLater] = later(body, whole, *drawn);
        found.leans[1] = body.place == Body::kEncloses ? 0 : lean_of(body, *drawn, triangles_of(quads_of(*drawn), empty));
    }
    for (const int degrees : found.leans) found.numbers[Mesh::kLeans] = std::max(found.numbers[Mesh::kLeans], std::abs(degrees));
    return found;
}

}  // namespace beyond
