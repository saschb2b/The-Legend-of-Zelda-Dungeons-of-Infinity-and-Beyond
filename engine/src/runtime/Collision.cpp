// Bounding boxes, precise mask collisions and path following.
#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "Runner.h"
#include "Single.h"

namespace gm {

int32_t Runner::maskSprite(const Instance* inst) const {
    int32_t s = inst->mask >= 0 ? inst->mask : inst->sprite;
    if (s < 0 || static_cast<size_t>(s) >= dw.sprites.size()) return -1;
    return s;
}

int Runner::imageNumber(const Instance* inst) const {
    if (inst->sprite < 0 || static_cast<size_t>(inst->sprite) >= dw.sprites.size()) return 0;
    if (dw.sprites[inst->sprite].skeleton >= 0) {  // a skeleton: the frames of its animation
        Runner& self = const_cast<Runner&>(*this);
        if (isSkeletonSprite(self, inst->sprite)) return skeletonFrameCount(self, inst);
    }
    return static_cast<int>(dw.sprites[inst->sprite].frames.size());
}

namespace {

// Where a nine-slice sprite's own edges first..last are once it is drawn `drawn` pixels wide
// instead of `size`: the border slices keep their size and the middle stretches.
void slicedEdges(float& first, float& last, float size, float drawn, float before, float after) {
    const float middle = size - after - before;
    float head = before, body = 0, tail = after;
    if (drawn < head) head = drawn, tail = 0;
    else if (drawn < head + tail) tail = drawn - head;
    else body = drawn - (head + tail);
    auto placed = [&](float v) {
        if (v <= before) return v;
        if (v >= size - after) return head + body + (v - (size - after));
        return head + body * ((v - before) / middle);
    };
    first = std::min(placed(first), drawn);
    last = std::min(placed(last), drawn);
}

// The bounding box of a sprite's mask at (x, y), in GameMaker's order of rounding.
BBox boxOf(const Sprite& s, float x, float y, float xscale, float yscale, float angle) {
    float left, top, right, bottom;
    if (s.nineSlice.enabled) {
        const float wide = std::fabs(xscale), high = std::fabs(yscale);
        left = s.marginLeft, right = s.marginRight + 1, top = s.marginTop, bottom = s.marginBottom + 1;
        slicedEdges(left, right, s.width, s.width * wide, s.nineSlice.left, s.nineSlice.right);
        slicedEdges(top, bottom, s.height, s.height * high, s.nineSlice.top, s.nineSlice.bottom);
        left -= s.originX * wide, right -= s.originX * wide;
        top -= s.originY * high, bottom -= s.originY * high;
        if (xscale < 0) left = -left, right = -right;
        if (yscale < 0) top = -top, bottom = -bottom;
        if (left > right) std::swap(left, right);
        if (top > bottom) std::swap(top, bottom);
        if (angle == 0) return {x + left, y + top, x + right, y + bottom, true};
    } else if (angle == 0) {
        left = x + xscale * static_cast<float>(s.marginLeft - s.originX);
        right = left + xscale * static_cast<float>(s.marginRight + 1 - s.marginLeft);
        top = y + yscale * static_cast<float>(s.marginTop - s.originY);
        bottom = top + yscale * static_cast<float>(s.marginBottom + 1 - s.marginTop);
        if (left > right) std::swap(left, right);
        if (top > bottom) std::swap(top, bottom);
        return {left, top, right, bottom, true};
    } else {
        left = xscale * static_cast<float>(s.marginLeft - s.originX);
        right = xscale * static_cast<float>(s.marginRight + 1 - s.originX);
        top = yscale * static_cast<float>(s.marginTop - s.originY);
        bottom = yscale * static_cast<float>(s.marginBottom + 1 - s.originY);
    }
    const float turn = single::radians(angle), c = single::cosine(turn), sn = single::sine(turn);
    float cl = c * left, cr = c * right, st = sn * top, sb = sn * bottom;
    float ct = c * top, cb = c * bottom, sl = sn * left, sr = sn * right;
    if (cr < cl) std::swap(cl, cr);
    if (sb < st) std::swap(st, sb);
    if (cb < ct) std::swap(ct, cb);
    if (sr < sl) std::swap(sl, sr);
    return {x + cl + st, y + ct - sr, x + cr + sb, y + cb - sl, true};
}

}  // namespace

const BBox& Runner::bbox(const Instance* inst) const {
    auto& known = inst->boxed;
    const int32_t sprite = maskSprite(inst);
    if (known.sprite == sprite && known.shapes == spriteShapes && known.x == inst->x && known.y == inst->y &&
        known.xscale == inst->imageXscale && known.yscale == inst->imageYscale && known.angle == inst->imageAngle)
        return known.box;
    known.x = inst->x;
    known.y = inst->y;
    known.xscale = inst->imageXscale;
    known.yscale = inst->imageYscale;
    known.angle = inst->imageAngle;
    known.sprite = sprite;
    known.shapes = spriteShapes;
    known.box = sprite < 0 ? BBox{inst->x, inst->y, inst->x, inst->y, false}
                           : boxOf(dw.sprites[sprite], inst->x, inst->y, inst->imageXscale, inst->imageYscale, inst->imageAngle);
    return known.box;
}

Body Runner::body(const Instance* inst) const {
    const int32_t sprite = maskSprite(inst);
    Body b{sprite < 0 ? nullptr : &dw.sprites[sprite], nullptr, inst->x, inst->y,
           inst->imageXscale, inst->imageYscale, inst->imageAngle, bbox(inst)};
    if (!b.sprite || !b.sprite->shaped || b.sprite->masks.empty()) return b;
    const int frames = static_cast<int>(b.sprite->masks.size());
    const int frame = static_cast<int>(inst->imageIndex) % frames;
    b.mask = b.sprite->masks[frame < 0 ? frame + frames : frame];
    return b;
}

Body Runner::bodyAt(const Instance* inst, double x, double y) const {
    Body b = body(inst);
    const float fx = static_cast<float>(x), fy = static_cast<float>(y);
    if (fx == b.x && fy == b.y) return b;
    b.x = fx;
    b.y = fy;
    b.box = b.sprite ? boxOf(*b.sprite, fx, fy, b.xscale, b.yscale, b.angle) : BBox{fx, fy, fx, fy, false};
    return b;
}

bool Runner::tilemapPlace(const Instance* inst, double x, double y, int32_t element) {
    const LayerElement* e = elementById(element);
    if (!e || e->type != ElementType::Tilemap || maskSprite(inst) < 0) return false;
    if (e->tileset < 0 || static_cast<size_t>(e->tileset) >= dw.backgrounds.size()) return false;
    const Background& ts = dw.backgrounds[e->tileset];
    if (!ts.tileWidth || !ts.tileHeight || !e->tilesX || !e->tilesY) return false;
    double ox = e->x, oy = e->y;
    if (const Layer* L = layerById(e->layer)) ox += L->x, oy += L->y;
    const double tw = ts.tileWidth, th = ts.tileHeight;
    const BBox bb = bodyAt(inst, x, y).box;
    double l = std::max<double>(bb.left, ox), t = std::max<double>(bb.top, oy);
    double r = std::min<double>(bb.right, ox + e->tilesX * tw), b = std::min<double>(bb.bottom, oy + e->tilesY * th);
    if (r <= l || b <= t) return false;
    int c0 = std::max(0, static_cast<int>((l - ox) / tw)), r0 = std::max(0, static_cast<int>((t - oy) / th));
    int c1 = std::min(static_cast<int>(e->tilesX) - 1, static_cast<int>((r - ox) / tw));
    int r1 = std::min(static_cast<int>(e->tilesY) - 1, static_cast<int>((b - oy) / th));
    for (int cx = c0; cx <= c1; cx++)
        for (int cy = r0; cy <= r1; cy++) {
            uint32_t data = e->tiles[static_cast<size_t>(cy) * e->tilesX + cx] & e->tileMask;
            if ((data & 0x7FFFF) == 0) continue;
            // As precise collisions: the overlap must cross a pixel centre.
            double tl = ox + cx * tw, tt = oy + cy * th;
            double il = std::max<double>(bb.left, tl), ir = std::min<double>(bb.right, tl + tw);
            double it = std::max<double>(bb.top, tt), ib = std::min<double>(bb.bottom, tt + th);
            if (std::floor(il + 0.49999) == std::floor(ir + 0.5)) continue;
            if (std::floor(it + 0.49999) == std::floor(ib + 0.5)) continue;
            return true;
        }
    return false;
}

// ---- What touches what
//
// These rules follow YoYo's open HTML5 runner without its compatibility mode. Where that leaves a
// choice, they do what GameMaker's own player did in 700,000 recorded tests. Two boxes touch when
// their overlap holds a pixel centre. A mask is asked at the pixel centres of the overlap.

namespace {

using single::fused;

bool holdsPixel(float left, float top, float right, float bottom, float edge = 0.5f) {
    return std::floor(left + edge) != std::floor(right + 0.5f) && std::floor(top + edge) != std::floor(bottom + 0.5f);
}

// Whether a pixel of the sprite belongs to its mask.
bool solidAt(const Body& o, int u, int v) {
    const Sprite& s = *o.sprite;
    if (u < s.marginLeft || u > s.marginRight || v < s.marginTop || v > s.marginBottom) return false;
    u -= s.maskLeft;
    v -= s.maskTop;
    if (u < 0 || v < 0 || u >= s.maskWidth || v >= s.maskHeight) return false;
    return (o.mask[v * ((s.maskWidth + 7) >> 3) + (u >> 3)] >> (7 - (u & 7))) & 1;
}

// Room positions looked up in a body's sprite.
struct Lookup {
    const Body& o;
    const float perX, perY;  // sprite pixels in a room pixel
    const float left, top, right, bottom;
    const bool turned;
    float sine = 0, cosine = 1;

    explicit Lookup(const Body& body)
        : o(body), perX(1.0f / body.xscale), perY(1.0f / body.yscale), left(body.sprite->marginLeft),
          top(body.sprite->marginTop), right(body.sprite->marginRight + 1), bottom(body.sprite->marginBottom + 1),
          turned(std::fabs(body.angle) > 0.00001f) {
        if (!turned) return;
        const float turn = single::radians(-body.angle);
        sine = single::sine(turn);
        cosine = single::cosine(turn);
    }
    float column(float x) const { return fused(x - o.x, perX, o.sprite->originX); }
    bool inColumn(float u) const { return u >= left && u < right; }
    bool holds(float x, float y, float u) const {
        const float dx = x - o.x, dy = y - o.y;
        float v;
        if (turned) {
            u = fused(fused(cosine, dx, sine * dy), perX, o.sprite->originX);
            v = fused(fused(cosine, dy, -(sine * dx)), perY, o.sprite->originY);
        } else {
            v = fused(dy, perY, o.sprite->originY);
        }
        if (!inColumn(u) || !(v >= top && v < bottom)) return false;
        return !o.mask || solidAt(o, static_cast<int>(u), static_cast<int>(v));
    }
};

bool holdsPoint(const Body& o, float x, float y, bool precise) {
    constexpr float edge = 0.00001f;
    if (x >= o.box.right - edge || x < o.box.left || y >= o.box.bottom - edge || y < o.box.top) return false;
    if (!precise || !o.mask) return true;
    const float dx = x - std::floor(o.x), dy = y - std::floor(o.y);
    const bool turned = !(std::fabs(o.angle) < 0.0001f);
    const float turn = single::radians(-o.angle);
    const float s = turned ? single::sine(turn) : 0, c = turned ? single::cosine(turn) : 1;
    const float u = (c * dx + s * dy) / o.xscale + o.sprite->originX, v = (c * dy - s * dx) / o.yscale + o.sprite->originY;
    return solidAt(o, static_cast<int>(std::floor(u)), static_cast<int>(std::floor(v)));
}

bool outside(const BBox& box, float x1, float y1, float x2, float y2) {
    return std::min(x1, x2) >= box.right || std::max(x1, x2) < box.left || std::min(y1, y2) >= box.bottom ||
           std::max(y1, y2) < box.top;
}

bool holdsRectangle(const Body& o, float x1, float y1, float x2, float y2, bool precise) {
    if (outside(o.box, x1, y1, x2, y2)) return false;
    if (x1 > x2) std::swap(x1, x2);
    if (y1 > y2) std::swap(y1, y2);
    const float left = std::max(o.box.left, x1), top = std::max(o.box.top, y1);
    const float right = std::min(o.box.right, x2), bottom = std::min(o.box.bottom, y2);
    if (!precise || !o.mask) return holdsPixel(left, top, right, bottom);
    const Lookup in(o);
    const float first = std::floor(left) + 0.5f, down = std::floor(top) + 0.5f;
    float u = in.column(first);
    for (float x = first; x <= right; x++, u += in.perX) {
        if (!in.inColumn(u) || x < x1) continue;  // of a turned mask too, as GameMaker does
        for (float y = down; y <= bottom; y++)
            if (y >= y1 && in.holds(x, y, u)) return true;
    }
    return false;
}

bool holdsEllipse(const Body& o, float x1, float y1, float x2, float y2, bool precise) {
    if (outside(o.box, x1, y1, x2, y2)) return false;
    const float l = std::nearbyint(std::min(x1, x2)), r = std::nearbyint(std::max(x1, x2));
    const float t = std::nearbyint(std::min(y1, y2)), b = std::nearbyint(std::max(y1, y2));
    if (x1 == x2 || y1 == y2 || l == r || t == b) return holdsRectangle(o, x1, y1, x2, y2, precise);
    const BBox& box = o.box;
    const float cx = (l + r) * 0.5f, cy = (t + b) * 0.5f;
    if (!(box.left <= cx && box.right >= cx) && !(box.top <= cy && box.bottom >= cy)) {  // only a corner is near
        const float dx = ((box.right <= cx ? box.right : box.left) - cx) / ((r - l) * 0.5f);
        const float dy = ((box.bottom <= cy ? box.bottom : box.top) - cy) / ((b - t) * 0.5f);
        if (!(dx * dx + dy * dy <= 1)) return false;
    }
    if (!precise || !o.mask) return true;
    const Lookup in(o);
    const float ox = std::nearbyint(o.x) - 0.5f, oy = std::nearbyint(o.y) - 0.5f;
    const float perX = 1.0f / ((r - l) / 2), perY = 1.0f / ((b - t) / 2);
    const float right = std::min(box.right, r), bottom = std::min(box.bottom, b), down = std::floor(std::max(box.top, t));
    for (float x = std::floor(std::max(box.left, l)); x <= right; x++)
        for (float y = down; y <= bottom; y++) {
            const float px = (x - cx) * perX, py = (y - cy) * perY;
            if (fused(px, px, py * py) > 1) continue;
            const float dx = x - ox, dy = y - oy;
            const float u = fused(fused(in.cosine, dx, in.sine * dy), in.perX, o.sprite->originX);
            const float v = fused(fused(in.cosine, dy, -(in.sine * dx)), in.perY, o.sprite->originY);
            if (in.inColumn(u) && v >= in.top && v < in.bottom &&
                solidAt(o, static_cast<int>(std::floor(u)), static_cast<int>(std::floor(v))))
                return true;
        }
    return false;
}

bool holdsLine(const Body& o, float x1, float y1, float x2, float y2, bool precise) {
    const BBox& box = o.box;
    const float right = box.right - 0.00001f;
    if (outside(box, x1, y1, x2, y2)) return false;
    if (x2 < x1) std::swap(x1, x2), std::swap(y1, y2);
    if (x1 < box.left) y1 = y1 + (box.left - x1) * (y2 - y1) / (x2 - x1), x1 = box.left;
    if (x2 > right) y2 = y2 + (right - x2) * (y2 - y1) / (x2 - x1), x2 = right;
    if ((y1 < box.top && y2 < box.top) || (y1 > box.bottom && y2 > box.bottom)) return false;
    if (!precise || !o.mask) return true;
    x1 = std::nearbyint(x1), y1 = std::nearbyint(y1), x2 = std::nearbyint(x2), y2 = std::nearbyint(y2);
    if (x1 == x2 || y1 == y2) return holdsRectangle(o, x1, y1, x2, y2, true);
    const Lookup in(o);
    const float ox = std::nearbyint(o.x) - 0.5f, oy = std::nearbyint(o.y) - 0.5f;
    auto solid = [&](float x, float y) {
        const float u = (in.cosine * (x - ox) + in.sine * (y - oy)) / o.xscale + o.sprite->originX;
        const float v = (in.cosine * (y - oy) - in.sine * (x - ox)) / o.yscale + o.sprite->originY;
        return solidAt(o, static_cast<int>(std::floor(u)), static_cast<int>(std::floor(v)));
    };
    if (std::fabs(x2 - x1) >= std::fabs(y2 - y1)) {
        const float slope = (y2 - y1) / (x2 - x1), last = std::min(box.right, x2);
        for (float x = std::max(box.left, x1); x <= last; x++)
            if (solid(x, y1 + (x - x1) * slope)) return true;
    } else {
        if (y2 < y1) std::swap(x1, x2), std::swap(y1, y2);
        const float slope = (x2 - x1) / (y2 - y1), last = std::min(box.bottom, y2);
        for (float y = std::max(box.top, y1); y <= last; y++)
            if (solid(x1 + (y - y1) * slope, y)) return true;
    }
    return false;
}

}  // namespace

bool Runner::meets(const Body& a, const Instance* inst) const {
    const BBox& p = bbox(inst);
    if (p.left >= a.box.right || p.right <= a.box.left || p.top >= a.box.bottom || p.bottom <= a.box.top) return false;
    if (!a.sprite || !p.valid) return false;
    const float left = std::max(p.left, a.box.left), top = std::max(p.top, a.box.top);
    const float right = std::min(p.right, a.box.right), bottom = std::min(p.bottom, a.box.bottom);
    const Body b = body(inst);
    // A pixel centre on the left or top edge counts below 256, where single precision can tell
    // 0.49999 from a half.
    if (!a.mask && !b.mask) return holdsPixel(left, top, right, bottom, 0.49999f);
    const Lookup inA(a), inB(b);
    const bool turned = inA.turned || inB.turned;
    const float first = std::floor(left) + 0.5f, down = std::floor(top) + 0.5f;
    float ua = inA.column(first), ub = inB.column(first);
    for (float x = first; x <= right; x++, ua += inA.perX, ub += inB.perX) {
        if (!turned && (!inA.inColumn(ua) || !inB.inColumn(ub))) continue;
        for (float y = down; y <= bottom; y++)
            if (inA.holds(x, y, turned ? inA.column(x) : ua) && inB.holds(x, y, turned ? inB.column(x) : ub)) return true;
    }
    return false;
}

bool Runner::pointInInstance(const Instance* inst, double x, double y, bool precise) const {
    return bbox(inst).valid && holdsPoint(body(inst), static_cast<float>(x), static_cast<float>(y), precise);
}

bool Runner::rectInInstance(const Instance* inst, double x1, double y1, double x2, double y2, bool precise) const {
    return bbox(inst).valid && holdsRectangle(body(inst), static_cast<float>(x1), static_cast<float>(y1),
                                              static_cast<float>(x2), static_cast<float>(y2), precise);
}

bool Runner::circleInInstance(const Instance* inst, double x, double y, double radius, bool precise) const {
    const float cx = static_cast<float>(x), cy = static_cast<float>(y), r = static_cast<float>(radius);
    return bbox(inst).valid && holdsEllipse(body(inst), cx - r, cy - r, cx + r, cy + r, precise);
}

bool Runner::ellipseInInstance(const Instance* inst, double x1, double y1, double x2, double y2, bool precise) const {
    return bbox(inst).valid && holdsEllipse(body(inst), static_cast<float>(x1), static_cast<float>(y1),
                                            static_cast<float>(x2), static_cast<float>(y2), precise);
}

bool Runner::lineInInstance(const Instance* inst, double x1, double y1, double x2, double y2, bool precise) const {
    return bbox(inst).valid && holdsLine(body(inst), static_cast<float>(x1), static_cast<float>(y1),
                                         static_cast<float>(x2), static_cast<float>(y2), precise);
}

// ---------------------------------------------------------------------------------------------
// Paths

namespace {

struct PathPolyline {
    std::vector<PathPoint> pts;
    std::vector<double> cum;  // cumulative length at each point
    double length = 0;
};

PathPolyline buildPolyline(const Path& p) {
    PathPolyline out;
    const auto& src = p.points;
    if (src.empty()) return out;
    if (!p.smooth || src.size() < 3) {
        out.pts = src;
        if (p.closed && src.size() > 1) out.pts.push_back(src[0]);
    } else {
        // Quadratic curves between segment midpoints, with each point as the control point.
        std::vector<PathPoint> s = src;
        if (p.closed) {
            s.push_back(src[0]);
            s.push_back(src[1]);
        }
        int sub = 4 * static_cast<int>(std::max<uint32_t>(1, p.precision));
        auto mid = [](const PathPoint& a, const PathPoint& b) {
            return PathPoint{(a.x + b.x) / 2, (a.y + b.y) / 2, (a.speed + b.speed) / 2};
        };
        PathPoint start = p.closed ? mid(s[0], s[1]) : s[0];
        out.pts.push_back(start);
        for (size_t i = 1; i + 1 < s.size(); i++) {
            PathPoint a = (i == 1 && !p.closed) ? s[0] : mid(s[i - 1], s[i]);
            PathPoint c = (i + 2 == s.size() && !p.closed) ? s[i + 1] : mid(s[i], s[i + 1]);
            const PathPoint& ctl = s[i];
            for (int k = 1; k <= sub; k++) {
                float t = static_cast<float>(k) / sub, u = 1 - t;
                out.pts.push_back({u * u * a.x + 2 * u * t * ctl.x + t * t * c.x,
                                   u * u * a.y + 2 * u * t * ctl.y + t * t * c.y,
                                   u * u * a.speed + 2 * u * t * ctl.speed + t * t * c.speed});
            }
        }
    }
    out.cum.resize(out.pts.size(), 0);
    for (size_t i = 1; i < out.pts.size(); i++) {
        double dx = out.pts[i].x - out.pts[i - 1].x, dy = out.pts[i].y - out.pts[i - 1].y;
        out.cum[i] = out.cum[i - 1] + std::sqrt(dx * dx + dy * dy);
    }
    out.length = out.cum.empty() ? 0 : out.cum.back();
    return out;
}

const PathPolyline& polyline(const Runner& rt, int32_t index) {
    static std::unordered_map<int32_t, PathPolyline> cache;
    static uint64_t version = ~0ull;
    if (version != rt.pathVersion) {
        cache.clear();
        version = rt.pathVersion;
    }
    auto it = cache.find(index);
    if (it != cache.end()) return it->second;
    const Path* p = rt.pathAt(index);
    return cache[index] = p ? buildPolyline(*p) : PathPolyline();
}

PathPoint pointAt(const PathPolyline& pl, double pos) {
    if (pl.pts.empty()) return {0, 0, 100};
    if (pl.pts.size() == 1 || pl.length <= 0) return pl.pts[0];
    double d = std::max(0.0, std::min(1.0, pos)) * pl.length;
    size_t i = std::upper_bound(pl.cum.begin(), pl.cum.end(), d) - pl.cum.begin();
    if (i == 0) return pl.pts[0];
    if (i >= pl.pts.size()) return pl.pts.back();
    double seg = pl.cum[i] - pl.cum[i - 1];
    float t = seg > 0 ? static_cast<float>((d - pl.cum[i - 1]) / seg) : 0.f;
    const PathPoint &a = pl.pts[i - 1], &b = pl.pts[i];
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.speed + (b.speed - a.speed) * t};
}

}  // namespace

double pathLength(const Runner& rt, int32_t index) {
    if (!rt.pathAt(index)) return 0;
    return polyline(rt, index).length;
}

bool pathPoint(const Runner& rt, int32_t index, double pos, double& x, double& y, double& speed) {
    if (!rt.pathAt(index)) return false;
    PathPoint p = pointAt(polyline(rt, index), pos);
    x = p.x;
    y = p.y;
    speed = p.speed;
    return true;
}

// Path following for one instance (as GameMaker's Adapt_Path). Returns true when it reached
// an end of the path while moving (Path End event). The instance is placed on the path; hspeed
// and vspeed are set to that step's movement (so direction follows the path) and speed to 0.
bool Runner::adaptPath(Instance* inst) {
    if (inst->pathIndex < 0 || !pathAt(inst->pathIndex)) return false;
    const PathPolyline& pl = polyline(*this, inst->pathIndex);
    if (pl.length <= 0) return false;
    double orient = inst->pathOrientation * M_PI / 180.0;
    PathPoint cur = pointAt(pl, inst->pathPosition);
    double sp = cur.speed / (100.0 * inst->pathScale);
    inst->pathPosition += inst->pathSpeed * sp / pl.length;
    PathPoint p0 = pointAt(pl, 0);
    bool atEnd = false;
    if (inst->pathPosition >= 1 || inst->pathPosition <= 0) {
        atEnd = inst->pathSpeed != 0;
        switch (inst->pathEndAction) {
            case 1:  // continue from the start
                inst->pathPosition += inst->pathPosition < 0 ? 1 : -1;
                break;
            case 2: {  // continue from the current position
                PathPoint p1 = pointAt(pl, 1);
                double xx = p1.x - p0.x, yy = p1.y - p0.y;
                double xd = inst->pathScale * (xx * std::cos(orient) + yy * std::sin(orient));
                double yd = inst->pathScale * (yy * std::cos(orient) - xx * std::sin(orient));
                if (inst->pathPosition < 0) {
                    inst->pathXStart -= xd;
                    inst->pathYStart -= yd;
                    inst->pathPosition += 1;
                } else {
                    inst->pathXStart += xd;
                    inst->pathYStart += yd;
                    inst->pathPosition -= 1;
                }
                break;
            }
            case 3:  // reverse
                if (inst->pathPosition < 0) {
                    inst->pathPosition = -inst->pathPosition;
                    inst->pathSpeed = std::fabs(inst->pathSpeed);
                } else {
                    inst->pathPosition = 2 - inst->pathPosition;
                    inst->pathSpeed = -std::fabs(inst->pathSpeed);
                }
                break;
            default:  // stop
                if (inst->pathSpeed != 0) {
                    inst->pathPosition = 1;
                    inst->pathIndex = -1;
                }
                break;
        }
    }
    PathPoint p = pointAt(pl, inst->pathPosition);
    double xx = p.x - p0.x, yy = p.y - p0.y;
    double nx = inst->pathXStart + inst->pathScale * (xx * std::cos(orient) + yy * std::sin(orient));
    double ny = inst->pathYStart + inst->pathScale * (yy * std::cos(orient) - xx * std::sin(orient));
    inst->setHVSpeed(nx - inst->x, ny - inst->y);
    inst->setSpeedDir(0, inst->direction);
    inst->x = nx;
    inst->y = ny;
    return atEnd;
}

}  // namespace gm
