#include "view/pool_drawing.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "view/pool_shaders.h"
#include "view/shader_tools.h"
#include "view/solid_things.h"
#include "view/stage.h"
#include "view/things.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846, kWide = PoolGame::kWide, kLong = PoolGame::kLong, kHalf = PoolGame::kHalf, kWood = PoolGame::kRail - PoolGame::kCloth;
constexpr Vector kEye{0, 0.559, 0.829};  // the way to it (TiltedCamera)
constexpr double kHeldAt = 25.4, kHeldBeside = 6;  // where somebody holds the golden ball: over the hand that he raises
// Where the author has put a cue and his rack: from the corner of the cloth, and how far that rack is turned
const PoolGame::Line kLying{{17.1, 4.1, 0.45}, {17.1, 24.3, 0.55}};
constexpr Vector kRackLies{kWide / 2, 7.9, 0.7};
constexpr double kRackWide = 3.6, kRackTurned = 1.0471976;
// The light of whose turn it is, brighter than his balls
constexpr int kGreenOnes = 2;
constexpr Colour kLights[] = {{1, 1, 1}, {1.0f, 0.80f, 0.36f}, {0.30f, 0.95f, 0.42f}, {1.0f, 0.34f, 0.28f}, {0.36f, 0.58f, 1.0f}, {0.84f, 0.42f, 1.0f}};

uint32_t byte_of(double part) { return static_cast<uint32_t>(std::lround(std::clamp(part, 0.0, 1.0) * 255)); }
uint32_t packed(double red, double green, double blue, double alpha) { return byte_of(red) | byte_of(green) << 8 | byte_of(blue) << 16 | byte_of(alpha) << 24; }
uint32_t packed(const Colour& colour, float there) { return packed(static_cast<double>(colour.red), static_cast<double>(colour.green), static_cast<double>(colour.blue), static_cast<double>(there)); }
Corner corner_of(const Vector& at, uint32_t colour, int what, int corner, float own) {
    return {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), colour, static_cast<float>(4 * what + corner), own};
}
double softly(double part) { return part * part * (3 - 2 * part); }
Vector mixed(const Vector& a, const Vector& b, double part) { return a + (b - a) * part; }

}  // namespace

PoolDrawing::~PoolDrawing() {
    if (mesh_) graphics_.remove_block(mesh_);
}

void PoolDrawing::begin(const Frame& frame) {
    corners_.clear();
    parts_.clear();
    const PoolGame* const pool = frame.pool;
    if (!pool || !pool->is_there() || frame.kinds || frame.camera.is_around()) return;
    const Vector corner = pool->corner();
    seen_ = 1 / std::max(frame.density.across * static_cast<float>(frame.camera.project(corner.x + kWide / 2, corner.y + kLong / 2, corner.z).size), 0.1f);
    const PoolGame::Moment& now = pool->moment();
    if (const int table = pool->table()) {
        lay_cloth(*pool);
        end_part(table, kBefore, false);
        lay_wood(*pool);
        lay_tally(*pool);
        end_part(table, kAfter, false);
        add_balls(*pool);
    }
    const Vector lean = SolidThings::leaning(frame.camera);
    // Who waits has his cue beside him. It goes to the ball and back as fast as his hands do.
    // Whoever stands behind the table hides the part of it behind his hands, and whoever stands before it has that at his side.
    struct Held {
        PoolGame::Line line;
        double hands = PoolGame::kCue;  // so far along it they are
        bool is_behind = false, is_before = false;
    };
    std::vector<Held> cues(now.players.size());
    Vector winner = corner;  // where the feet of whoever has won are
    for (size_t i = 0; i < now.players.size(); i++) {
        const PoolGame::Player& player = now.players[i];
        const PoolGame::Line at_ball = PoolGame::cue(now);
        const auto stand = std::find_if(frame.stands.begin(), frame.stands.end(), [&](const Stand& one) { return one.instance == player.hero && one.type->hero; });
        PoolGame::Line& line = cues[i].line;
        line = {corner + at_ball.from, corner + at_ball.to};
        if (stand == frame.stands.end()) continue;
        constexpr double kBeside = 7.5, kHigh = 27, kKnocks = 2.6;
        const double middle = stand->middle + stand->spot.aside, side = middle > corner.x + kWide / 2 ? 1 : -1;
        const Vector foot{middle + side * kBeside, stand->spot.y + 0.4, stand->spot.z}, end = foot + lean * (kKnocks * player.lifts);
        const double part = softly(std::clamp(player.aims, 0.0, 1.0));
        if (now.winner == player.hero) winner = {middle, foot.y, foot.z};
        const PoolGame::Line upright{end + lean * kHigh, end};
        line = {mixed(upright.from, line.from, part), mixed(upright.to, line.to, part)};
        // The first one takes the author's, which lies on the cloth.
        if (now.lies > 0 && i == 0) {
            const double taken = 1 - softly(now.lies), lifted = 7 * std::sin(kPi * taken);
            line = {mixed(corner + kLying.from, line.from, taken) + Vector{0, 0, lifted}, mixed(corner + kLying.to, line.to, taken) + Vector{0, 0, lifted}};
        }
        if (i == 0) last_cue_ = line, last_looks_ = player.looks;
        constexpr double kSideways = 0.35, kReaches = 3;
        const Vector way = (line.to - line.from) * (1 / PoolGame::kCue);
        cues[i].is_behind = way.y < -kSideways, cues[i].is_before = way.y > kSideways;
        if (cues[i].is_behind || cues[i].is_before) cues[i].hands = std::clamp((stand->spot.y - line.from.y) / way.y - kReaches, 0.0, PoolGame::kCue);
    }
    for (size_t i = 0; i < now.players.size(); i++) {
        if (now.players[i].aims > 0.5) add_cue(now.players[i].looks, cues[i].line, 0, cues[i].hands);
    }
    if (now.is_over) {
        const double part = softly(now.lies), lifted = 7 * std::sin(kPi * part);
        add_cue(last_looks_, {mixed(last_cue_.from, corner + kLying.from, part) + Vector{0, 0, lifted}, mixed(last_cue_.to, corner + kLying.to, part) + Vector{0, 0, lifted}}, 0, PoolGame::kCue);
    }
    if (const int table = pool->table()) {
        end_part(table, kAfter, true);
        const Rack rack = rack_of(*pool);
        if (rack.there > 0) lay_rack(PoolPart::kRack, corner + rack.middle, rack, {0.135f, 0.062f, 0.040f});
        end_part(table, kAfter, false);
    }
    for (size_t i = 0; i < now.players.size(); i++) {
        const Held& one = cues[i];
        if (now.players[i].aims > 0.5 && one.is_behind) {
            add_cue(now.players[i].looks, one.line, one.hands, PoolGame::kCue);
            end_part(now.players[i].hero, kBefore, true);
        }
        const float there = now.lies > 0 && i == 0 ? 1 : static_cast<float>(now.players[i].there);
        if (now.players[i].aims <= 0.5) add_cue(now.players[i].looks, one.line, 0, PoolGame::kCue, there);
        else if (one.is_before) add_cue(now.players[i].looks, one.line, one.hands, PoolGame::kCue);
        // Whoever has won holds the golden one up.
        for (const PoolGame::Ball& ball : now.balls) {
            if (ball.is != PoolGame::kHeld || now.winner != now.players[i].hero) continue;
            const Vector held = winner + Vector{kHeldBeside, 0.2, 0} + lean * kHeldAt;
            add_ball(ball, held);
            // Now and then it gleams, first on one side and then on the other.
            constexpr double kEvery = 72, kLasts = 40, kFirst = 30;
            for (const int side : {0, 1}) {
                const double time = std::fmod(now.cheers - kFirst - side * 26 + kEvery, kEvery), much = time < kLasts ? std::sin(kPi * time / kLasts) : 0;
                if (now.cheers > kFirst + side * 26 && much > 0) add_star(held + Vector{side ? 0.45 : -0.40, 0.1, 0} + lean * (side ? 0.1 : 0.45), (side ? 3.2 : 6.0) * (0.6 + 0.4 * much), much);
            }
        }
        end_part(now.players[i].hero, kAfter, true);
    }
    if (corners_.empty()) return;
    if (!mesh_) mesh_ = graphics_.add_mesh(nullptr, 0);
    graphics_.fill_mesh(mesh_, corners_.data(), corners_.size() / 4);
}

void PoolDrawing::end_part(int thing, Side side, bool is_round) {
    const uint32_t first = parts_.empty() ? 0 : parts_.back().first + parts_.back().count, last = static_cast<uint32_t>(corners_.size() / 4);
    if (last > first) parts_.push_back({thing, side, is_round, first, last - first});
}

// --- What lies flat --------------------------------------------------------------------------------------------------

void PoolDrawing::lay(int what, const Vector& middle, double half_x, double half_y, const Colour& colour, float there, float own) {
    constexpr double kCorners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (int i = 0; i < 4; i++) corners_.push_back(corner_of(middle + Vector{kCorners[i][0] * half_x, kCorners[i][1] * half_y, 0}, packed(colour, there), what, i, own));
}

void PoolDrawing::lay_rack(int what, const Vector& middle, const Rack& rack, const Colour& colour) {
    constexpr double kCorners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    const double half = rack.wide * 1.62 + 1.6, x = std::cos(rack.turn) * half, y = std::sin(rack.turn) * half;
    for (int i = 0; i < 4; i++) {
        const double right = kCorners[i][0], down = kCorners[i][1];
        corners_.push_back(corner_of(middle + Vector{right * x - down * y, right * y + down * x, 0}, packed(colour, static_cast<float>(rack.there)), what, i, static_cast<float>(rack.wide)));
    }
}

void PoolDrawing::lay_along(int what, const Vector& from, const Vector& to, double half_from, double half_to, const Colour& colour, float there, float own_from, float own_to) {
    const double dx = to.x - from.x, dy = to.y - from.y, far = std::max(std::hypot(dx, dy), 0.001);
    const Vector side{-dy / far, dx / far, 0};
    const uint32_t paint = packed(colour, there);
    corners_.push_back(corner_of(from - side * half_from, paint, what, 0, own_from));
    corners_.push_back(corner_of(to - side * half_to, paint, what, 1, own_to));
    corners_.push_back(corner_of(to + side * half_to, paint, what, 2, own_to));
    corners_.push_back(corner_of(from + side * half_from, paint, what, 3, own_from));
}

// The cloth reaches below the cushions, and into the corners where these leave it free.
void PoolDrawing::lay_cloth(const PoolGame& pool) {
    constexpr Colour kGreen{0.092f, 0.345f, 0.235f};
    constexpr double kUnder = 1.4;
    const PoolGame::Moment& now = pool.moment();
    const Vector corner = pool.corner();
    const auto on_cloth = [&](double x, double y, double z = 0) { return corner + Vector{x, y, z}; };
    lay(PoolPart::kCloth, on_cloth(kWide / 2, kLong / 2), kWide / 2 + kUnder, kLong / 2 + kUnder, kGreen, 1);
    const float marks = static_cast<float>(softly(now.marks));
    for (const PoolGame::Ball& ball : now.balls) {
        if (marks > 0 && ball.is_wanted) lay(PoolPart::kGlowBelow, on_cloth(ball.at.x, ball.at.y), 2.5, 2.5, kLights[now.looks], marks, now.looks == kGreenOnes ? 0.0f : 1.0f);
    }
    // The lamp hangs over the middle, so every shadow lies a little further out than what throws it, and the higher that is the softer and the further.
    for (const PoolGame::Ball& ball : now.balls) {
        const bool lies = ball.is == PoolGame::kRests || ball.is == PoolGame::kDrops || ball.is == PoolGame::kCarried;
        if (!lies || ball.at.z > 12) continue;
        const double part = ball.at.z / (kLamp - ball.at.z), high = std::max(ball.at.z - kHalf, 0.0);
        const Vector at = on_cloth(ball.at.x + (ball.at.x - kWide / 2) * part, ball.at.y + (ball.at.y - kLong / 2) * part);
        const double wide = kHalf * 1.42 + high * 0.22;
        lay(PoolPart::kShade, at, wide, wide, {}, static_cast<float>(0.78 / (1 + 0.35 * high)));
        if (high < 0.5) lay(PoolPart::kShade, on_cloth(ball.at.x, ball.at.y), kHalf * 0.8, kHalf * 0.8, {}, 0.55f);  // where it touches the cloth
    }
    for (const PoolGame::Player& player : now.players) {
        if (player.aims <= 0.5) continue;
        // Of the cue only what is over the cloth
        const PoolGame::Line line = PoolGame::cue(now);
        const double dx = line.to.x - line.from.x, dy = line.to.y - line.from.y;
        double part = 1;
        if (dx > 0) part = std::min(part, (kWide - line.from.x) / dx);
        if (dx < 0) part = std::min(part, -line.from.x / dx);
        if (dy > 0) part = std::min(part, (kLong - line.from.y) / dy);
        if (dy < 0) part = std::min(part, -line.from.y / dy);
        part = std::clamp(part, 0.0, 1.0);
        const auto below = [&](double along) {
            const Vector at = line.from + (line.to - line.from) * along;
            const double aside = at.z / std::max(kLamp - at.z, 4.0);
            return on_cloth(std::clamp(at.x + (at.x - kWide / 2) * aside, 0.0, kWide), std::clamp(at.y + (at.y - kLong / 2) * aside, 0.0, kLong));
        };
        lay_along(PoolPart::kLongShade, below(0), below(part), 0.75, 0.75 + 0.9 * part, {}, static_cast<float>(1.1 * (player.aims - 0.5)), 0, static_cast<float>(part));
    }
    const Rack rack = rack_of(pool);
    if (rack.there > 0) lay_rack(PoolPart::kRackShade, corner + Vector{rack.middle.x, rack.middle.y, 0} + Vector{0, 0.1 * (rack.middle.y - kLong / 2), 0} * (rack.middle.z / kLamp), rack, {});
    if (now.lies > 0.5) lay_along(PoolPart::kLongShade, corner + Vector{kLying.from.x + 0.3, kLying.from.y, 0}, corner + Vector{kLying.to.x + 0.35, kLying.to.y, 0}, 0.6, 0.8, {}, static_cast<float>(2 * now.lies - 1), 0.02f, 0.30f);
    if (marks <= 0) return;
    const double dx = now.line_x - now.ball_x, dy = now.line_y - now.ball_y, far = std::hypot(dx, dy);
    constexpr Colour kLine{0.80f, 0.92f, 0.84f};
    if (far > 2 * kHalf) {
        const double first = 1.5 * kHalf / far, last = 1 - kHalf / far;
        lay_along(PoolPart::kAim, on_cloth(now.ball_x + dx * first, now.ball_y + dy * first), on_cloth(now.ball_x + dx * last, now.ball_y + dy * last), 0.2, 0.2, kLine, 0.62f * marks, 0,
                  static_cast<float>(far * (last - first)));
    }
    lay(PoolPart::kAimRing, on_cloth(now.line_x, now.line_y), kHalf / 0.84, kHalf / 0.84, kLine, 0.62f * marks);
}

// The boards around the cloth and the plates of steel at the holes lie where the body of the table has them. From so near one sees their grain and their rivets. Into the wood are let: the holes,
// what shows the middle of its short sides, and a hollow for each ball that somebody can sink.
void PoolDrawing::lay_wood(const PoolGame& pool) {
    constexpr double kOver = 0.36, kHole = 3.0;       // over the plates of steel, and as large as its part of the picture is
    constexpr float kCorner = 0.72f, kMiddle = 0.50f;  // how far its ring is open
    constexpr double kTray = 2.55, kFirst = 7.5, kNext = 2.5;  // NovaPool_TrayX and NovaPool_TrayY
    const Vector corner = pool.corner();
    const auto on_wood = [&](double x, double y, double over) { return corner + Vector{x, y, kWood + over}; };
    constexpr Colour kWalnut{0.43f, 0.305f, 0.235f};
    constexpr double kInner = 1.55, kOuter = 3.9, kFromCorner = 1.9, kFromMiddle = 3.2, kBroad = (kOuter - kInner) / 2, kOut = (kOuter + kInner) / 2;
    constexpr double kBoard = (kLong / 2 - kFromCorner - kFromMiddle) / 2;
    for (const int side : {-1, 1}) {
        lay(PoolPart::kBoard, on_wood(kWide / 2, side < 0 ? -kOut : kLong + kOut, 0.02), kWide / 2 - kFromCorner, kBroad, kWalnut, 1, 0);
        for (const int half : {-1, 1}) lay(PoolPart::kBoard, on_wood(side < 0 ? -kOut : kWide + kOut, kLong / 2 + half * (kFromMiddle + kBoard), 0.02), kBroad, kBoard, kWalnut, 1, 1);
    }
    for (const double x : {4.75, 9.5, 14.25}) {
        for (const double y : {-2.6, kLong + 2.6}) lay(PoolPart::kInlay, on_wood(x, y, 0.03), 0.42, 0.62, {0.86f, 0.84f, 0.78f}, 1);
    }
    for (const PoolGame::Player& player : pool.moment().players) {
        const Colour rim = kLights[player.looks] * 0.62f;
        const double x = player.place % 2 == 0 ? -kTray : kWide + kTray, y = player.place < 2 ? kFirst : kLong - kFirst;
        for (int i = -1; i <= 1; i++) lay(PoolPart::kHollow, on_wood(x, y + i * kNext, 0.03), 1.35, 1.35, rim, 1);
    }
    for (const int south : {-1, 0, 1}) {
        for (const int east : {-1, 1}) {
            const double out = south == 0 ? 0.9 : 0.4, x = east < 0 ? -out : kWide + out, y = south < 0 ? -0.4 : south > 0 ? kLong + 0.4 : kLong / 2;
            const float aside = south == 0 ? 1 : 0.7071f, along = south == 0 ? 0 : 0.7071f;
            const Colour opens{0.5f - 0.5f * aside * static_cast<float>(east), 0.5f - 0.5f * along * static_cast<float>(south), 0};
            lay(PoolPart::kPlate, on_wood(x, y, kOver - 0.04), 3.9, 3.9, opens, 1);
            lay(PoolPart::kHole, on_wood(x, y, kOver), kHole, kHole, opens, 1, south == 0 ? kMiddle : kCorner);
        }
    }
}

// The strokes of whoever plays alone in chalk, on the side where nothing of his is, and those of his best round in gold: four beside each other, and the fifth one through them, as in the flat
// view (NovaPool_TallyAt)
void PoolDrawing::lay_tally(const PoolGame& pool) {
    constexpr double kRows[] = {2.9, 5.4, 7.9, 10.4, 18.6, 21.1, 23.6, 26.1}, kTray = 2.75, kNext = 0.60, kTall = 0.85, kHalfWide = 0.19, kOver = 0.03;
    constexpr Colour kWhite{0.95f, 0.95f, 1.0f}, kGold{1.0f, 0.70f, 0.16f};
    const PoolGame::Moment& now = pool.moment();
    if (now.players.size() != 1) return;
    const int place = now.players.front().place;
    for (const bool is_gold : {false, true}) {
        const double all = std::min(is_gold ? now.best : now.strokes, is_gold ? 20.0 : 40.0), middle = (place % 2 == 0) == is_gold ? -kTray : PoolGame::kWide + kTray;
        for (int i = 0; i < all; i++) {
            const int row = i / 5 + (is_gold && place < 2 ? 4 : 0), column = i % 5;
            const double x = middle + (column - 1.5) * kNext, y = kRows[row], leans = 0.06 * (i * 7 % 3 - 1);
            const Vector from = column < 4 ? Vector{x - leans, y - kTall, kWood + kOver} : Vector{middle - 1.2, y + 0.4, kWood + kOver};
            const Vector to = column < 4 ? Vector{x + leans, y + kTall, kWood + kOver} : Vector{middle + 1.15, y - 0.35, kWood + kOver};
            lay_along(PoolPart::kChalk, pool.corner() + from, pool.corner() + from + (to - from) * std::min(all - i, 1.0), kHalfWide, kHalfWide, is_gold ? kGold : kWhite, 1, 0, 0);
        }
    }
}

// --- What is round ---------------------------------------------------------------------------------------------------

// Those further back first
void PoolDrawing::add_balls(const PoolGame& pool) {
    std::vector<const PoolGame::Ball*> all;
    for (const PoolGame::Ball& ball : pool.moment().balls) {
        if (ball.is != PoolGame::kGone && ball.is != PoolGame::kHeld && ball.size > 0.05 && ball.at.z > kHalf - 4.9) all.push_back(&ball);
    }
    std::sort(all.begin(), all.end(), [](const PoolGame::Ball* a, const PoolGame::Ball* b) { return a->at.y + a->at.z * 0.1 < b->at.y + b->at.z * 0.1; });
    for (const PoolGame::Ball* const ball : all) add_ball(*ball, pool.corner() + ball->at);
}

void PoolDrawing::add_ball(const PoolGame::Ball& ball, const Vector& at) {
    const float own = static_cast<float>(ball.size < 1 ? ball.size - 1 : std::max(kHalf - ball.at.z, 0.0));
    const Turn& turn = ball.turn;
    const uint32_t turned = packed(turn.x / 2 + 0.5, turn.y / 2 + 0.5, turn.z / 2 + 0.5, turn.w / 2 + 0.5);
    for (int i = 0; i < 4; i++) corners_.push_back(corner_of(at, turned, PoolPart::kBall + ball.looks, i, own));
}

// Its broad side looks at the eye.
void PoolDrawing::add_stick(int what, const Vector& from, const Vector& to, double half_from, double half_to, float own_from, float own_to, float there) {
    const Vector way = to - from, side = unit(cross(way, kEye));
    const double edge = static_cast<double>(seen_);
    const uint32_t paint = packed(side.x / 2 + 0.5, side.y / 2 + 0.5, side.z / 2 + 0.5, static_cast<double>(there));
    corners_.push_back(corner_of(from + side * (half_from + edge), paint, what, 0, own_from));
    corners_.push_back(corner_of(to + side * (half_to + edge), paint, what, 1, own_to));
    corners_.push_back(corner_of(to - side * (half_to + edge), paint, what, 2, own_to));
    corners_.push_back(corner_of(from - side * (half_from + edge), paint, what, 3, own_from));
}

// From so far along it to there. Its own ends are a little further out, so that they have no steps.
void PoolDrawing::add_cue(int looks, const PoolGame::Line& line, double first, double last, float there) {
    constexpr double kMore = 0.4, kThin = 0.33, kThicker = 0.33;  // half of it at its tip, and so much more at its end (kPoolRoundFragment)
    if (last <= first || there <= 0) return;
    const Vector way = (line.to - line.from) * (1 / PoolGame::kCue);
    if (first <= 0) first = -kMore;
    if (last >= PoolGame::kCue) last = PoolGame::kCue + kMore;
    const auto half = [](double at) { return kThin + kThicker * at / PoolGame::kCue; };
    add_stick(PoolPart::kCueStick + looks - 2, line.from + way * first, line.from + way * last, half(first), half(last), static_cast<float>(first), static_cast<float>(last), there);
}

void PoolDrawing::add_star(const Vector& at, double size, double much) {
    constexpr double kCorners[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
    for (int i = 0; i < 4; i++) {
        const Vector corner = at + Vector{kCorners[i][0] * size, -kEye.z * kCorners[i][1] * size, kEye.y * kCorners[i][1] * size};
        corners_.push_back(corner_of(corner, packed(1, 1, 1, 1), PoolPart::kStar, i, static_cast<float>(much)));
    }
}

// Of dark wood, around the balls. It comes down over them, and goes up again when all are there.
PoolDrawing::Rack PoolDrawing::rack_of(const PoolGame& pool) {
    const PoolGame::Moment& now = pool.moment();
    constexpr double kComes = 0.12, kGoes = 0.80, kAbove = 9, kRow = 1.853, kNext = 0.618, kRoom = 1.95;  // from row to row (NovaPool_LayRack), what each adds to its half, and the balls and the wood
    if (now.is_over) return {{kRackLies.x, kRackLies.y, kAbove * (1 - softly(now.lies)) + kRackLies.z}, kRackWide, std::min(3 * now.lies, 1.0), kRackTurned};
    if (now.rack < 0) return {};
    double north = 1000, south = -1000;
    for (const PoolGame::Ball& ball : now.balls) {
        if (ball.looks == 0) continue;
        north = std::min(north, ball.at.y), south = std::max(south, ball.at.y);
    }
    const double part = now.rack < kComes ? softly(now.rack / kComes) : now.rack > kGoes ? 1 - softly((now.rack - kGoes) / (1 - kGoes)) : 1, half = std::round((south - north) / kRow) * kNext;
    const Vector middle{kWide / 2, south - 2 * half, 0.7};
    if (now.lies <= 0) return {middle + Vector{0, 0, kAbove * (1 - part)}, half + kRoom, part};
    // The first time it comes from where the author has put it, and turns on its way.
    const double taken = 1 - softly(now.lies);
    return {mixed(kRackLies, middle, taken) + Vector{0, 0, 4 * std::sin(kPi * taken)}, kRackWide + (half + kRoom - kRackWide) * taken, 1, kRackTurned * (1 - taken)};
}

// --- The pictures ----------------------------------------------------------------------------------------------------

bool PoolDrawing::has(const Stand& stand, Side side) const {
    return stand.instance && std::any_of(parts_.begin(), parts_.end(), [&](const Part& part) { return part.thing == stand.instance && part.side == side; });
}

void PoolDrawing::use(const Frame& frame, bool is_round) {
    const Vector corner = frame.pool->corner();
    const double x = corner.x + kWide / 2, y = corner.y + kLong / 2;
    graphics_.set_shader(shaders_[is_round ? ShaderSet::kPoolRound : ShaderSet::kPoolFlat]);
    const Look look(graphics_, shaders_, frame);
    look.put_lamps();
    look.put_room(frame.lighting.room_at(x, y), rooms_.shown_at(x, y).light);
    look.put_patterns();
    // Who only stands in the pub sees that lamp weaker, in the light of his room.
    const Colour light = kLight * mix(0.45f, 1.0f, softly(frame.stage.close.part));
    put(graphics_, "Cloth", {static_cast<float>(x), static_cast<float>(y), static_cast<float>(corner.z), static_cast<float>(kLamp)});
    put(graphics_, "Lamp", light);
    put(graphics_, "Seen", seen_);
    put(graphics_, "Round", {static_cast<float>(kHalf), seen_});
}

void PoolDrawing::draw_at(const Frame& frame, const Stand& stand, Side side, float mark) {
    graphics_.set_matrix(Graphics::kView, frame.camera.ground());
    graphics_.set_matrix(Graphics::kProjection, frame.camera.projection());
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blend_factors(2, 6, 1, 2);
    if (shaders_.has_rows()) graphics_.set_alpha_mark(mark);
    for (const Part& part : parts_) {
        if (part.thing != stand.instance || part.side != side) continue;
        use(frame, part.is_round);
        graphics_.draw_mesh(mesh_, part.first, part.count, graphics_.plain().texture);
    }
    graphics_.set_shader(-1);
}

}  // namespace beyond
