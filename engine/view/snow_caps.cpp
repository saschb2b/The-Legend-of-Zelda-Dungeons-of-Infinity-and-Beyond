#include "view/snow_caps.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "view/all_around.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/soft_noise.h"
#include "view/solids.h"
#include "view/weathercock.h"

namespace beyond {

namespace {

constexpr double kNowhere = -1e6;
constexpr Vector kViewer{0, 0.559, 0.829};

// Whether snow stays on it. Nothing but light or shade is no body, and what burns melts it.
bool holds(int matter) {
    switch (matter) {
        case Matter::kShade: case Matter::kFire: case Matter::kLamp: case Matter::kGlass: case Matter::kCrystal: return false;
        default: return true;
    }
}

// Which part of a body moves with this corner (Modeller::moving)
int part_of(const Corner& corner) { return std::max(static_cast<int>(corner.v / static_cast<float>(Modeller::kPlain)) - 1, 0); }

class SnowField {
public:
    // Only of what moves with that part, 0 for what stands still
    SnowField(std::vector<Corner>& corners, const SnowCap& cap, int part) : corners_(corners), cap_(cap), part_(part), cell_{cap.cell, cap.cell} {}
    void make() {
        if (!make_room()) return;
        find_boxes();
        for (size_t face = 0; face * 4 < corners_.size(); face++) lay_down(static_cast<int>(face));
        if (cap_.broad > 0) bury();
        for (int at = 0; at < columns_ * rows_; at++) {
            Cell& cell = cells_[static_cast<size_t>(at)];
            if (cell.holds && cap_.much) cell.much = cap_.much(place(at)), cell.holds = cell.much > 0.04;
        }
        for (int at = 0; at < columns_ * rows_; at++) {
            if (cells_[static_cast<size_t>(at)].holds && cells_[static_cast<size_t>(at)].region < 0) find_region(at);
        }
        put_all();
    }

private:
    struct Cell {
        double z = kNowhere, light = 0, much = 1, edge = 1e6;  // pixels to where it ends,
        double high = 0;                                       // and how thick it is
        int face = -1, region = -1;
        bool holds = false;
    };
    // Where up to four cells meet
    struct Node {
        Vector at, facing;
        double light = 0;
        int cells = 0;
    };
    struct Cushion {
        int after;                    // which face
        std::vector<Corner> corners;
    };

    bool make_room();
    void find_boxes();
    void lay_down(int face);
    void bury();
    void find_region(int first);
    void measure(const std::vector<int>& region);
    void smooth(const std::vector<int>& region);
    bool is_strip(const std::vector<int>& region) const;
    void raise(const std::vector<int>& region);
    std::vector<Corner> build(const std::vector<int>& region);
    std::vector<Corner> build_larger(const std::vector<int>& region) const;
    void cover(const std::vector<int>& region, std::vector<Node>& nodes) const;
    double foot_at(const Vector& place, int at) const;
    int last_below(const std::vector<int>& region) const;
    void put_all();

    Vector place(int at) const { return {left_ + (at % columns_ + 0.5) * cell_.x, top_ + (at / columns_ + 0.5) * cell_.y, cells_[static_cast<size_t>(at)].z}; }
    // The one beside it, if snow lies there as high. Its walls are steeper than any slope that holds it. Nothing lies in the cells at the edges, so there is
    // one on all sides of every cell with snow.
    int beside(int at, int right, int below) const {
        const int there = at + right + below * columns_;
        const Cell &own = cells_[static_cast<size_t>(at)], &other = cells_[static_cast<size_t>(there)];
        const double step = (right && below ? 1.42 * cell_.x : right ? cell_.x : cell_.y) * cap_.steep + 0.15;
        return other.holds && std::fabs(other.z - own.z) <= step ? there : -1;
    }

    std::vector<Corner>& corners_;
    const SnowCap& cap_;
    const int part_;
    Dot cell_;                        // its size
    int columns_ = 0, rows_ = 0, regions_ = 0;
    double left_ = 0, top_ = 0;
    const SnowField* smaller_ = nullptr;  // the field that this one is made of, with fewer and larger cells
    std::vector<Rectangle> boxes_;    // around every face, seen from above
    std::vector<Cell> cells_;
    std::vector<int> nodes_;          // of the region in hand: which one lies at every corner of the cells, and -1
    std::vector<Cushion> cushions_;
};

bool SnowField::make_room() {
    constexpr int kMost = 1 << 20;
    double right = -1e9, bottom = -1e9;
    left_ = top_ = 1e9;
    for (const Corner& corner : corners_) {
        if (part_of(corner) != part_) continue;
        left_ = std::min<double>(left_, corner.x), top_ = std::min<double>(top_, corner.y);
        right = std::max<double>(right, corner.x), bottom = std::max<double>(bottom, corner.y);
    }
    if (right - left_ < cap_.cell || bottom - top_ < cap_.cell) return false;
    // It lies as evenly on both sides of a thing as that is, and one row and column more is all around it. On something as narrow as the rail of a fence one
    // of them lies along its crest: of only two beside that each would be an edge, where nothing stays.
    const auto cells_on = [&](double wide) {
        const int cells = static_cast<int>(std::ceil(wide / cap_.cell));
        return cells == 4 && wide < 3.9 * cap_.cell ? 5 : cells;
    };
    columns_ = cells_on(right - left_) + 2, rows_ = cells_on(bottom - top_) + 2;
    if (columns_ * rows_ > kMost) return false;
    left_ -= (columns_ * cap_.cell - (right - left_)) / 2, top_ -= (rows_ * cap_.cell - (bottom - top_)) / 2;
    cells_.resize(static_cast<size_t>(columns_ * rows_));
    nodes_.assign(static_cast<size_t>((columns_ + 1) * (rows_ + 1)), -1);
    return true;
}

void SnowField::find_boxes() {
    boxes_.resize(corners_.size() / 4);
    for (size_t face = 0; face < boxes_.size(); face++) {
        const Corner* const quad = &corners_[face * 4];
        const auto [left, right] = std::minmax({quad[0].x, quad[1].x, quad[2].x, quad[3].x});
        const auto [top, bottom] = std::minmax({quad[0].y, quad[1].y, quad[2].y, quad[3].y});
        boxes_[face] = {left, top, right, bottom};
    }
}

// What of this face lies over all before it
void SnowField::lay_down(int face) {
    const Corner* const quad = &corners_[static_cast<size_t>(face) * 4];
    const int flags = static_cast<int>(quad->colour >> 24), matter = flags & 31;
    if ((flags & kIsCard) || matter == Matter::kShade || part_of(*quad) != part_) return;
    // The first and the last cell whose middle may lie in it. Most faces are too small or too steep to reach one.
    constexpr double kLittle = 1e-4;
    const Rectangle& box = boxes_[static_cast<size_t>(face)];
    const int left = static_cast<int>(std::ceil((box.left - left_) / cap_.cell - 0.5 - kLittle)), right = static_cast<int>((box.right - left_) / cap_.cell - 0.5 + kLittle);
    const int top = static_cast<int>(std::ceil((box.top - top_) / cap_.cell - 0.5 - kLittle)), bottom = static_cast<int>((box.bottom - top_) / cap_.cell - 0.5 + kLittle);
    if (left > right || top > bottom) return;
    constexpr int kHalves[2][3] = {{0, 1, 2}, {1, 3, 2}};
    for (const auto& half : kHalves) {
        const Corner &a = quad[half[0]], &b = quad[half[1]], &c = quad[half[2]];
        const double ab_x = b.x - a.x, ab_y = b.y - a.y, ac_x = c.x - a.x, ac_y = c.y - a.y, all = ab_x * ac_y - ab_y * ac_x;
        if (std::fabs(all) < 1e-4) continue;
        for (int row = top; row <= bottom; row++) {
            for (int column = left; column <= right; column++) {
                const double x = left_ + (column + 0.5) * cap_.cell - a.x, y = top_ + (row + 0.5) * cap_.cell - a.y;
                const double to_b = (x * ac_y - y * ac_x) / all, to_c = (ab_x * y - ab_y * x) / all;
                if (to_b < -1e-6 || to_c < -1e-6 || to_b + to_c > 1 + 1e-6) continue;
                const auto of = [&](double at_a, double at_b, double at_c) { return at_a + (at_b - at_a) * to_b + (at_c - at_a) * to_c; };
                Cell& cell = cells_[static_cast<size_t>(row * columns_ + column)];
                const double z = of(a.z, b.z, c.z);
                if (z < cell.z - 0.02) continue;
                const auto part = [&](int shift) {
                    return of(static_cast<double>(a.colour >> shift & 255), static_cast<double>(b.colour >> shift & 255), static_cast<double>(c.colour >> shift & 255));
                };
                const double across = (part(0) - 128) / 127, down = (part(8) - 128) / 127;
                cell.z = z;
                cell.light = part(16) / 255;
                cell.face = face;
                cell.holds = holds(matter) && 1 - across * across - down * down >= cap_.level * cap_.level;
            }
        }
    }
}

// What is small and steep, like the end of a ridge, does not look out of a deep blanket that lies all around it.
void SnowField::bury() {
    const std::vector<Cell> before = cells_;
    for (int at = 0; at < columns_ * rows_; at++) {
        Cell& cell = cells_[static_cast<size_t>(at)];
        if (cell.holds || cell.face < 0) continue;
        double sum = 0;
        int count = 0;
        for (int i = 0; i < 25; i++) {
            const int column = at % columns_ + i % 5 - 2, row = at / columns_ + i / 5 - 2;
            if (column < 0 || row < 0 || column >= columns_ || row >= rows_) continue;
            const Cell& other = before[static_cast<size_t>(row * columns_ + column)];
            if (other.holds) sum += other.z, count++;
        }
        constexpr int kMost = 15;
        if (count >= kMost) cell.z = sum / count, cell.holds = true;
    }
}

// All around it that goes on without a step
void SnowField::find_region(int first) {
    std::vector<int> region{first};
    cells_[static_cast<size_t>(first)].region = regions_;
    for (size_t i = 0; i < region.size(); i++) {
        for (const auto& [right, below] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            const int there = beside(region[i], right, below);
            if (there < 0 || cells_[static_cast<size_t>(there)].region >= 0) continue;
            cells_[static_cast<size_t>(there)].region = regions_;
            region.push_back(there);
        }
    }
    regions_++;
    std::sort(region.begin(), region.end());  // from the back to the front
    measure(region);
    double most = 0;
    for (const int at : region) most = std::max(most, cells_[static_cast<size_t>(at)].edge);
    if (most < 0.8 || static_cast<double>(region.size()) * cap_.cell * cap_.cell < 5) return;  // nothing stays on an edge
    if (is_strip(region)) return;
    if (cap_.broad > 0) smooth(region);
    raise(region);
    std::vector<Corner> corners;
    if (cap_.joins > 1) corners = build_larger(region);
    if (corners.empty()) corners = build(region);
    if (!corners.empty()) cushions_.push_back({last_below(region), std::move(corners)});
}

// How far each cell is from where the region ends
void SnowField::measure(const std::vector<int>& region) {
    const double straight = cap_.cell, slanted = cap_.cell * 1.4142;
    for (const int at : region) {
        const bool ends = beside(at, 1, 0) < 0 || beside(at, -1, 0) < 0 || beside(at, 0, 1) < 0 || beside(at, 0, -1) < 0;
        if (ends) cells_[static_cast<size_t>(at)].edge = cap_.cell / 2;
    }
    const auto take = [&](int at, int right, int below, double far) {
        const int there = beside(at, right, below);
        if (there >= 0) cells_[static_cast<size_t>(at)].edge = std::min(cells_[static_cast<size_t>(at)].edge, cells_[static_cast<size_t>(there)].edge + far);
    };
    for (const int at : region) take(at, -1, 0, straight), take(at, 0, -1, straight), take(at, -1, -1, slanted), take(at, 1, -1, slanted);
    for (auto at = region.rbegin(); at != region.rend(); ++at) take(*at, 1, 0, straight), take(*at, 0, 1, straight), take(*at, 1, 1, slanted), take(*at, -1, 1, slanted);
}

// A deep blanket hides whatever is small below it.
void SnowField::smooth(const std::vector<int>& region) {
    const int passes = std::max(static_cast<int>(std::lround(cap_.broad * cap_.broad / (cap_.cell * cap_.cell))), 1);
    std::vector<double> next(region.size());
    for (int pass = 0; pass < passes; pass++) {
        for (size_t i = 0; i < region.size(); i++) {
            double sum = 2 * cells_[static_cast<size_t>(region[i])].z, all = 2;
            for (const auto& [right, below] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                const int there = beside(region[i], right, below);
                if (there >= 0) sum += cells_[static_cast<size_t>(there)].z, all++;
            }
            next[i] = sum / all;
        }
        for (size_t i = 0; i < region.size(); i++) cells_[static_cast<size_t>(region[i])].z = next[i];
    }
}

// Whether it is nowhere two cells wide in both directions. It would end everywhere, and be flat.
bool SnowField::is_strip(const std::vector<int>& region) const {
    const int own = cells_[static_cast<size_t>(region.front())].region;
    const auto belongs = [&](int at) { return cells_[static_cast<size_t>(at)].region == own; };
    return std::none_of(region.begin(), region.end(), [&](int at) { return belongs(at + 1) && belongs(at + columns_) && belongs(at + columns_ + 1); });
}

// As thick as it may be, in a curve that begins steep
void SnowField::raise(const std::vector<int>& region) {
    static const NoiseField uneven(16, 16, 640);
    for (const int at : region) {
        Cell& cell = cells_[static_cast<size_t>(at)];
        const double in = std::min(cell.edge / cap_.round, 1.0), across = (at % columns_ - 1) * cap_.cell / cap_.wide + 1, down = (at / columns_ - 1) * cap_.cell / cap_.wide + 1;
        const double hills = 1 + cap_.waves * (1.4 * uneven.at(across, down) + 0.6 * uneven.at(across * 2.3 + 5, down * 2.3 + 5) - 1);
        cell.high = cap_.thick * hills * std::sqrt(std::max(1 - (1 - in) * (1 - in), 0.0)) * std::min(cell.much * 1.6, 1.0);
    }
}

// The same cushion of fewer faces. Its cells fill the place that this region takes, and each is like the small one in its middle.
std::vector<Corner> SnowField::build_larger(const std::vector<int>& region) const {
    int west = columns_, east = 0;
    for (const int at : region) west = std::min(west, at % columns_), east = std::max(east, at % columns_ + 1);
    const int north = region.front() / columns_, south = region.back() / columns_ + 1, own = cells_[static_cast<size_t>(region.front())].region;
    // Two on the end of a stake, or it would be a strip
    const auto parts = [&](int cells) { return std::max(static_cast<int>(std::lround(cells / cap_.joins)) + 1, 2); };
    const int across = parts(east - west), down = parts(south - north);
    SnowField large(corners_, cap_, part_);
    large.smaller_ = this;
    large.cell_ = {(east - west) * cell_.x / across, (south - north) * cell_.y / down};
    large.left_ = left_ + west * cell_.x - large.cell_.x, large.top_ = top_ + north * cell_.y - large.cell_.y;
    large.columns_ = across + 2, large.rows_ = down + 2;
    large.cells_.resize(static_cast<size_t>(large.columns_ * large.rows_));
    large.nodes_.assign(static_cast<size_t>((large.columns_ + 1) * (large.rows_ + 1)), -1);
    std::vector<int> all;
    for (int row = 1; row <= down; row++) {
        for (int column = 1; column <= across; column++) {
            const int at = row * large.columns_ + column;
            const Vector middle = large.place(at);
            const Cell& small = cells_[static_cast<size_t>(static_cast<int>((middle.y - top_) / cell_.y) * columns_ + static_cast<int>((middle.x - left_) / cell_.x))];
            if (small.region != own) continue;
            large.cells_[static_cast<size_t>(at)] = small;
            all.push_back(at);
        }
    }
    return all.empty() || large.is_strip(all) ? std::vector<Corner>() : large.build(all);
}

// Faces that are larger go straight from corner to corner. Where something rises between those, like a ridge, all four are lifted until the snow is over it.
void SnowField::cover(const std::vector<int>& region, std::vector<Node>& nodes) const {
    constexpr double kOver = 0.4;
    const int own = cells_[static_cast<size_t>(region.front())].region;
    std::vector<double> more(nodes.size());
    for (const int at : region) {
        const int column = at % columns_, row = at / columns_;
        size_t around[4];
        for (int corner = 0; corner < 4; corner++) around[corner] = static_cast<size_t>(nodes_[static_cast<size_t>((row + corner / 2) * (columns_ + 1) + column + corner % 2)]);
        const auto first = [](double from, double cell) { return std::max(static_cast<int>(std::ceil(from / cell - 0.5)), 0); };
        const double left = left_ + column * cell_.x - smaller_->left_, top = top_ + row * cell_.y - smaller_->top_;
        for (int down = first(top, smaller_->cell_.y); down < smaller_->rows_ && (down + 0.5) * smaller_->cell_.y < top + cell_.y; down++) {
            for (int across = first(left, smaller_->cell_.x); across < smaller_->columns_ && (across + 0.5) * smaller_->cell_.x < left + cell_.x; across++) {
                const Cell& below = smaller_->cells_[static_cast<size_t>(down * smaller_->columns_ + across)];
                if (below.region != own) continue;
                const double x = ((across + 0.5) * smaller_->cell_.x - left) / cell_.x, y = ((down + 0.5) * smaller_->cell_.y - top) / cell_.y;
                const double there = (nodes[around[0]].at.z * (1 - x) + nodes[around[1]].at.z * x) * (1 - y) + (nodes[around[2]].at.z * (1 - x) + nodes[around[3]].at.z * x) * y;
                for (const size_t node : around) more[node] = std::max(more[node], below.z + std::min(below.high, kOver) - there);
            }
        }
    }
    for (size_t i = 0; i < nodes.size(); i++) nodes[i].at.z += more[i];
}

// How high it is where a cushion ends: that of this cell, or of those that it is made of, the lowest beside that place
double SnowField::foot_at(const Vector& place, int at) const {
    const Cell& cell = cells_[static_cast<size_t>(at)];
    if (!smaller_) return cell.z;
    const int column = static_cast<int>(std::lround((place.x - smaller_->left_) / smaller_->cell_.x)), row = static_cast<int>(std::lround((place.y - smaller_->top_) / smaller_->cell_.y));
    double lowest = cell.z;
    for (int i = 0; i < 4; i++) {
        const int across = column - i % 2, down = row - i / 2;
        if (across < 0 || down < 0 || across >= smaller_->columns_ || down >= smaller_->rows_) continue;
        const Cell& below = smaller_->cells_[static_cast<size_t>(down * smaller_->columns_ + across)];
        if (below.region == cell.region) lowest = std::min(lowest, below.z);
    }
    return lowest;
}

// Four corners for each face of a cushion
std::vector<Corner> SnowField::build(const std::vector<int>& region) {
    std::vector<Node> nodes;
    std::vector<int> touched;
    const auto corner_of = [&](int at, int corner) { return static_cast<size_t>((at / columns_ + corner / 2) * (columns_ + 1) + at % columns_ + corner % 2); };
    for (const int at : region) {
        const Cell& cell = cells_[static_cast<size_t>(at)];
        for (int corner = 0; corner < 4; corner++) {
            const size_t where = corner_of(at, corner);
            if (nodes_[where] < 0) {
                nodes_[where] = static_cast<int>(nodes.size());
                touched.push_back(static_cast<int>(where));
                nodes.push_back({{left_ + static_cast<double>(where % static_cast<size_t>(columns_ + 1)) * cell_.x, top_ + static_cast<double>(where / static_cast<size_t>(columns_ + 1)) * cell_.y, 0}, {}, 0, 0});
            }
            Node& node = nodes[static_cast<size_t>(nodes_[where])];
            node.at.z += cell.z + cell.high;
            node.light += cell.light;
            node.cells++;
        }
    }
    // Where it ends it touches what it lies on, and its outline has no corners.
    std::vector<Dot> sums(nodes.size(), Dot{0, 0});
    std::vector<int> counts(nodes.size());
    for (Node& node : nodes) node.at.z /= node.cells, node.light /= node.cells;
    if (smaller_) cover(region, nodes);
    for (int pass = 0; pass < 2; pass++) {
        std::fill(sums.begin(), sums.end(), Dot{0, 0});
        std::fill(counts.begin(), counts.end(), 0);
        for (const int at : region) {
            constexpr struct { int right, below, from, to; } kSides[] = {{0, -1, 0, 1}, {1, 0, 1, 3}, {0, 1, 3, 2}, {-1, 0, 2, 0}};
            for (const auto& side : kSides) {
                if (beside(at, side.right, side.below) >= 0) continue;
                const size_t from = static_cast<size_t>(nodes_[corner_of(at, side.from)]), to = static_cast<size_t>(nodes_[corner_of(at, side.to)]);
                sums[from].x += nodes[to].at.x, sums[from].y += nodes[to].at.y, counts[from]++;
                sums[to].x += nodes[from].at.x, sums[to].y += nodes[from].at.y, counts[to]++;
                if (pass == 0) {
                    for (const size_t end : {from, to}) nodes[end].at.z = std::min(nodes[end].at.z, foot_at(nodes[end].at, at) - 0.1);
                }
            }
        }
        for (size_t i = 0; i < nodes.size(); i++) {
            if (counts[i]) nodes[i].at.x += 0.5 * (sums[i].x / counts[i] - nodes[i].at.x), nodes[i].at.y += 0.5 * (sums[i].y / counts[i] - nodes[i].at.y);
        }
    }
    const auto way_of = [&](const Node& a, const Node& b, const Node& c, const Node& d) {
        Vector way = cross(d.at - a.at, c.at - b.at);
        return way.z < 0 ? way * -1 : way;
    };
    const auto corners_of = [&](int at, Node* (&around)[4]) {
        for (int corner = 0; corner < 4; corner++) around[corner] = &nodes[static_cast<size_t>(nodes_[corner_of(at, corner)])];
    };
    for (const int at : region) {
        Node* around[4];
        corners_of(at, around);
        const Vector way = way_of(*around[0], *around[1], *around[2], *around[3]);
        for (Node* const node : around) node->facing = node->facing + way;
    }
    const Modeller::Paint paint = painted(PaintBox::kSnow, Matter::kSand);
    // On boards that one walks on it takes shadows as they do.
    const int face = cells_[static_cast<size_t>(region.front())].face, lies = static_cast<int>(corners_[static_cast<size_t>(face) * 4].colour >> 24) & kLies;
    const auto corner_at = [&](const Node& node, const Vector& facing) -> Corner {
        const double open = 0.5 + 0.5 * std::min(node.light * 1.25, 1.0), rim = node.cells < 4 ? 0.90 : 1.0;
        return {static_cast<float>(node.at.x), static_cast<float>(node.at.y), static_cast<float>(node.at.z), body_colour(facing.x, facing.y, 255 * open * rim, paint.matter | lies),
                static_cast<float>(paint.column), static_cast<float>(paint.row + Modeller::kPlain * (1 + part_))};
    };
    std::vector<Corner> corners;
    for (const Node& node : nodes) corners.push_back(corner_at(node, unit(node.facing)));
    std::vector<Corner> cushion;
    for (const int at : region) {
        Node* around[4];
        corners_of(at, around);
        const Vector way = unit(way_of(*around[0], *around[1], *around[2], *around[3]));
        if (dot(way, kViewer) + 0.38 * std::fabs(way.x) < 0.02 && !AllAround::is_on()) continue;
        for (const Node* const node : around) {
            // In a narrow ditch the steep wall says how its edge is lit. A face that falls to the other side would have the light of its own back there.
            const bool falls_against = AllAround::is_on() && way.x * node->facing.x + way.y * node->facing.y < 0;
            cushion.push_back(falls_against ? corner_at(*node, way) : corners[static_cast<size_t>(node - nodes.data())]);
        }
    }
    for (const int where : touched) nodes_[static_cast<size_t>(where)] = -1;
    return cushion;
}

// The last face that lies below it. Small ones may lie between the cells, like a line that is carved into it.
int SnowField::last_below(const std::vector<int>& region) const {
    int last = 0, west = columns_, east = 0;
    for (const int at : region) {
        last = std::max(last, cells_[static_cast<size_t>(at)].face);
        west = std::min(west, at % columns_), east = std::max(east, at % columns_ + 1);
    }
    const double left = left_ + west * cap_.cell, right = left_ + east * cap_.cell, top = top_ + region.front() / columns_ * cap_.cell, bottom = top_ + (region.back() / columns_ + 1) * cap_.cell;
    const auto is_beside = [&](const Rectangle& box) { return box.right < left || box.left > right || box.bottom < top || box.top > bottom; };
    const int own = cells_[static_cast<size_t>(region.front())].region;
    constexpr double kDeepest = 2.5;  // What lies further down is another part of the body, which comes when its turn is.
    enum Where { kBeside, kBelow, kAbove };
    const auto where = [&](double x, double y, double z) {
        const int column = static_cast<int>(std::floor((x - left_) / cap_.cell)), row = static_cast<int>(std::floor((y - top_) / cap_.cell));
        if (column < 0 || row < 0 || column >= columns_ || row >= rows_) return kBeside;
        const Cell& cell = cells_[static_cast<size_t>(row * columns_ + column)];
        if (cell.region != own) return kBeside;
        return z < cell.z + cap_.hides * cell.high && z > cell.z - kDeepest ? kBelow : kAbove;
    };
    // It may reach further than the snow does, like the joint between two boards.
    const auto is_below = [&](const Corner* quad) {
        constexpr int kSteps = 8;
        bool any = false;
        for (int i = 0; i <= kSteps; i++) {
            const float part = static_cast<float>(i) / kSteps;
            for (const auto& [from, to] : {std::pair{0, 1}, {2, 3}, {0, 2}}) {
                const Corner &a = quad[from], &b = quad[to];
                const Where there = where(a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part, a.z + (b.z - a.z) * part);
                if (there == kAbove) return false;
                any |= there == kBelow;
            }
        }
        return any;
    };
    for (int face = static_cast<int>(corners_.size() / 4) - 1; face > last; face--) {
        if (!is_beside(boxes_[static_cast<size_t>(face)]) && is_below(&corners_[static_cast<size_t>(face) * 4])) last = face;
    }
    return last;
}

void SnowField::put_all() {
    if (cushions_.empty()) return;
    std::stable_sort(cushions_.begin(), cushions_.end(), [](const Cushion& a, const Cushion& b) { return a.after < b.after; });
    std::vector<Corner> all;
    size_t done = 0;
    for (const Cushion& cushion : cushions_) {
        const size_t till = (static_cast<size_t>(cushion.after) + 1) * 4;
        all.insert(all.end(), corners_.begin() + static_cast<ptrdiff_t>(done), corners_.begin() + static_cast<ptrdiff_t>(till));
        all.insert(all.end(), cushion.corners.begin(), cushion.corners.end());
        done = till;
    }
    all.insert(all.end(), corners_.begin() + static_cast<ptrdiff_t>(done), corners_.end());
    corners_ = std::move(all);
}

}  // namespace

void cover_with_snow(std::vector<Corner>& corners, const SnowCap& cap) {
    double west = 1e9, east = -1e9;
    for (const Corner& corner : corners) {
        if (part_of(corner) == Weathercock::kBird) west = std::min<double>(west, corner.x), east = std::max<double>(east, corner.x);
    }
    if (west < east) {
        // The bird has shaken it off its head, by which one knows it.
        SnowCap back = cap;
        back.much = [&](const Vector& at) { return std::clamp(((at.x - west) / (east - west) - 0.29) / 0.08, 0.0, 1.0); };
        SnowField(corners, back, Weathercock::kBird).make();
    }
    SnowField(corners, cap, 0).make();
}

}  // namespace beyond
