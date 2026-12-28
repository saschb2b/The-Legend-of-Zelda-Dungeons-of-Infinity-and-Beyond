#include "view/gate_vault.h"

#include <cmath>

#include "view/gate_arch.h"

namespace beyond {

namespace {

constexpr double kPi = 3.141592653589793, kSpring = 40, kRadius = 17;
struct Section {
    double deep, width, crown, recess, floor;
};

// The stones have their true lengths along the way and around the arch. The normal points into the room.
// Its third component follows the way. The fourth byte tells the sill from the wall and the vault.
struct Vault {
    WallFrame::Place foot;
    int x, y;
    std::vector<Corner>& corners;

    void face(Vector a, Vector b, Vector c, Vector d, int kind, double far, double start = 0, double end = 0) const {
        // The narrow returns of a recess receive the same light as the wall beside them.
        const Vector normal = kind == 1 ? Vector{a.x > 0 ? -1.0 : 1.0, 0, 0} : unit(cross(b - a, c - a));
        const auto pack = [](double n) { return static_cast<uint32_t>(std::lround(128 + 127 * n)); };
        const uint32_t colour = pack(normal.x) | (pack(normal.z) << 8) | (pack(far > 0 ? -normal.y : normal.y) << 16) | (static_cast<uint32_t>(kind) << 24);
        const auto add = [&](Vector p, double up) {
            const double along = far > 0 ? far - p.y : p.y;
            corners.push_back({static_cast<float>(foot.x + x * along + std::abs(y) * p.x), static_cast<float>(foot.y + y * along + std::abs(x) * p.x),
                               static_cast<float>(foot.z + p.z), colour, static_cast<float>(p.y), static_cast<float>(kind == 0 ? p.x : kind == 1 ? p.z : up)});
        };
        add(a, start);
        add(b, end);
        add(c, start);
        add(d, end);
    }

    void join(Section near, Section next, bool fine, double far) const {
        const auto floor = [](Section s, double side) { return Vector{side * s.width, s.deep, s.floor}; };
        face(floor(near, -1), floor(near, 1), floor(next, -1), floor(next, 1), 0, far);
        for (const double sign : {-1.0, 1.0}) {
            const auto side = [&](Section s, int row) {
                const double high[] = {s.floor, 4.25, 6, 32, 34, s.deep <= 7 ? s.crown : kSpring};
                return Vector{sign * (s.width + (row == 2 || row == 3 ? s.recess : 0)), s.deep, high[row]};
            };
            for (int i = 0; i < 5;) {
                const int j = near.recess == 0 && next.recess == 0 ? 5 : i + 1;
                const int first = sign > 0 ? i : j, last = sign > 0 ? j : i;
                face(side(near, first), side(near, last), side(next, first), side(next, last), 1, far);
                i = j;
            }
        }
        const int steps = fine ? 16 : 8;
        const auto arch = [&](Section s, int i) {
            const double angle = kPi * i / steps;
            if (i == 0 || i == steps) return Vector{i ? -s.width : s.width, s.deep, s.deep <= 7 ? s.crown : kSpring};
            return Vector{s.width * std::cos(angle), s.deep, s.deep <= 7 ? s.crown : kSpring + (s.crown - kSpring) * std::sin(angle)};
        };
        for (int i = 0; i < steps; i++) {
            face(arch(near, i), arch(near, i + 1), arch(next, i), arch(next, i + 1), 2, far, kPi * kRadius * i / steps, kPi * kRadius * (i + 1) / steps);
        }
    }
};

}  // namespace

void build_gate_vault(const WallFrame& frame, double half, bool whole, bool fine, std::vector<Corner>& to, double size, bool broken) {
    const auto side = frame.side();
    const Vault vault{frame.at(16, 24, 0), side == WallFrame::kWest ? -1 : side == WallFrame::kEast ? 1 : 0,
                      side == WallFrame::kNorth ? -1 : side == WallFrame::kSouth ? 1 : 0, to};
    // Just behind the inner faces of the two posts and the lintel.
    constexpr double kFloor = 0.18, kCrown = kSpring + kRadius;
    const double kWidth = gate_mouth(size) + 0.06, kTop = gate_high(size) + 0.06;
    for (int end = 0; end <= static_cast<int>(whole); end++) {
        Section last{0, kWidth, kTop, 0, kFloor};
        const auto next = [&](Section s) {
            vault.join(last, s, fine, end ? 2 * half : 0);
            last = s;
        };
        if (broken) {
            // A rough cut, without sill, benches or rib. The broken courses match at the middle of the wall.
            next({5, kWidth + 1, kTop + 1.2, 0, kFloor});
            next({7, kGateHalf + 0.4, kTop, 0, kFloor});
            for (int i = 0; i < 4; i++) {
                const double deep = 13 + i * (half - 13) / 4;
                next({deep, kRadius - (i * 3 + 2) % 5, kCrown - (i * 4 + 1) % 7, 0, kFloor});
            }
            next({half, kRadius - 2, kCrown - 2, 0, kFloor});
            continue;
        }
        if (fine) next({2.1, kWidth, kTop, 0, 0.52});
        next({5, kWidth, kTop, 0, 0.52});
        if (fine) {
            next({5.4, gate_mouth(size) + 0.6, gate_high(size) + 0.6, 0, kFloor});
            next({6.6, kGateHalf + 0.6, gate_high(size) + 0.6, 0, kFloor});
        }
        next({7, kGateHalf, kTop, 0, kFloor});
        next({13, kRadius, kCrown, 0, kFloor});
        if (fine) next({16, kRadius, kCrown, 0, kFloor});
        next({19, kRadius, kCrown, 4, kFloor});
        if (fine) next({26, kRadius, kCrown, 4, kFloor});
        next({half - 8, kRadius, kCrown, 4, kFloor});
        next({half - 5, kRadius, kCrown, 0, kFloor});
        if (fine) next({half - 3.5, kRadius, kCrown, 0, kFloor});
        next({half - 2, kRadius - 1.6, kCrown - 1.6, 0, kFloor});
        next({half, kRadius - 1.6, kCrown - 1.6, 0, kFloor});
    }
}

}  // namespace beyond
