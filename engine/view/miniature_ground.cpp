#include "view/miniature.h"

#if defined(__3DS__)

#include <algorithm>
#include <cmath>

#include "view/hedges.h"
#include "view/room_picture.h"
#include "view/solids.h"
#include "view/storey_colours.h"
#include "view/wood_grain.h"

namespace beyond {

namespace {

// The same room meshes and their flat pictures as on the other screens. Here the eye is fixed, so the static
// triangles need be sampled only once. Store them in coordinates on the floor, then the lens can keep moving.
constexpr int kWidth = 384, kStrip = 256;
constexpr float kPitch = 0.75f;

struct Sample {
    float x, y, z;
    float u, v, light;
};

uint32_t lit(uint32_t ink, int light) {
    const auto channel = [&](int shift) { return static_cast<uint32_t>(std::clamp((static_cast<int>(ink >> shift & 255) * light) >> 8, 0, 255)); };
    return 0xff000000u | channel(0) | channel(8) << 8 | channel(16) << 16;
}

class Land {
public:
    Land(const RoomModels& rooms, const RoomModel& room, const TiltedCamera& camera, float left, float top, int rows)
        : rooms_(rooms), room_(room), eye_(camera.eye()), left_(left), top_(top), rows_(rows),
          trees_(bodies() ? all_trees(room.floor) : std::vector<Tree>{}) {
        eye_.x += left + 64;
        eye_.y += top + static_cast<float>(rows) / (2 * kPitch) - 112;
    }

    const uint32_t* draw_strip(int strip_top, int strip_rows) {
        strip_top_ = strip_top;
        strip_rows_ = strip_rows;
        colours_.assign(static_cast<size_t>(kWidth * strip_rows_), 0xff090605u);
        depth_.assign(static_cast<size_t>(kWidth * strip_rows_), -10000);
        const float strip_world_top = top_ + static_cast<float>(strip_top_) / kPitch;
        const float strip_world_bottom = top_ + static_cast<float>(strip_top_ + strip_rows_) / kPitch;
        const Rectangle seen{left_ - 64, strip_world_top - 64, left_ + kWidth + 64, strip_world_bottom + 96};
        for (int part = 0; part < RoomPicture::kParts; ++part) {
            RoomPicture page;
            if (!page.lay(rooms_, room_, part, RoomPicture::side_in(room_, part, seen))) continue;
            for (int step = RoomPicture::kLookAt; step < RoomPicture::kSteps; ++step) page.go_on(step);
            page_ = &page;
            origin_x_ = static_cast<float>((page.side().column - 1) * kTile + (part < Atlas::kPlaces ? room_.left : 0));
            origin_y_ = static_cast<float>((page.side().row - 1) * kTile + (part < Atlas::kPlaces ? room_.top : 0));
            if (part == Atlas::kScenery || part == Atlas::kOverhead) {
                for (size_t i = bodies(); i + 3 < room_.props.corners.size(); i += 4) {
                    const auto* quad = &room_.props.corners[i];
                    if (quad->u >= Props::kOnCanvas - 8192 || (quad->u >= Props::kOverhead / 2) != (part == Atlas::kOverhead)) continue;
                    if ((quad->colour >> 24 & 31) == Matter::kShade) continue;
                    face(quad, false, part == Atlas::kOverhead ? Props::kOverhead : 0, 0);
                }
                continue;
            }
            for (const auto& place : room_.relief.parts) {
                if (place.above) continue;
                const int source = place.pass <= Relief::kLower ? Atlas::kLower : place.pass <= Relief::kBetween ? Atlas::kUpper :
                                   place.pass == Relief::kHigher ? Atlas::kHigher : Atlas::kRoof;
                if (part != source && part < Atlas::kPlaces) continue;
                for (size_t i = place.first; i < place.first + place.count; ++i) {
                    const Corner* quad = &room_.relief.corners[i * 4];
                    const int kind = static_cast<int>(std::floor(quad->u / Relief::kBeside + 0.5f));
                    if ((kind < 8 && (kind & 1) ? static_cast<int>(RoomPicture::kStones) : source) != part) continue;
                    const float matter = std::floor((quad->v + 1024) / Relief::kMatter);
                    face(quad, true, static_cast<float>(kind) * Relief::kBeside, matter * Relief::kMatter);
                }
            }
        }
        page_ = nullptr;
        for (size_t i = bodies(); i + 3 < room_.props.corners.size(); i += 4) {
            const auto* quad = &room_.props.corners[i];
            if (StoreyColour::is_known(*quad)) solid(quad, StoreyColour::of(*quad));
        }
        for (size_t i = 0; i + 3 < room_.storey.corners.size(); i += 4) {
            const auto* quad = &room_.storey.corners[i];
            if (!StoreyColour::runs(*quad)) solid(quad, StoreyColour::told_by(*quad));
        }
        if (bodies()) foliage();
        return colours_.data();
    }

private:
    size_t bodies() const {
        const auto& props = room_.props;
        return props.rows && !props.starts.empty() ? static_cast<size_t>(props.starts[static_cast<size_t>(props.rows) * Props::kGroups]) * 4 : 0;
    }

    // PlantPage projects each variety once. Here the nets can sample the same trees with a
    // small buffer that holds only the varieties visible in this room.
    struct Leaves {
        int width = 0, height = 0;
        std::vector<uint32_t> ink;
    };
    void grow(const std::vector<Corner>& corners, const Tree& tree, PlantPicture picture, Leaves& leaves) {
        const PlantSight sight;
        const auto& cell = kPlantCells[picture];
        leaves.width = cell.width;
        leaves.height = cell.height;
        leaves.ink.resize(static_cast<size_t>(cell.width * cell.height));
        std::vector<float> depths(leaves.ink.size(), -10000);
        const float left = static_cast<float>(tree.middle) - static_cast<float>(cell.width) / 2;
        const float top = static_cast<float>(above_middle(tree, picture, sight));
        for (size_t i = 0; i + 3 < corners.size(); i += 4) {
            const auto& first = corners[i];
            const auto kind = static_cast<PlantShape>(first.colour >> 24 & 7);
            const auto which = static_cast<unsigned>(first.colour >> 27) % kPlantColours;
            const auto& palette = kPlantPalette[which * kColoursOfPlant];
            const float shine = static_cast<float>(static_cast<int>(first.u) >> 7 & 63) / 63;
            const float up = static_cast<float>(first.colour >> 16 & 255) / 255;
            const float light = kind == PlantShape::kHollow ? 0 : std::clamp(0.7f * up + 0.6f * shine - 0.32f, 0.0f, 1.0f);
            const auto channel = [&](int c) {
                const auto sun = kPlantPalette[which * kColoursOfPlant + 1][c];
                return static_cast<uint32_t>(std::clamp((palette[c] + (sun - palette[c]) * light) * (168 + 90 * up), 0.0f, 255.0f));
            };
            const uint32_t ink = 0xff000000u | channel(0) | channel(1) << 8 | channel(2) << 16;
            // Each leaf, branch or blossom is smaller than a plant cell.
            Sample points[4];
            for (int j = 0; j < 4; ++j) {
                const auto& p = corners[i + static_cast<size_t>(j)];
                points[j] = {p.x - left, top + static_cast<float>(p.y * sight.cosine - p.z * sight.sine), p.z, 0, 0, 256};
            }
            paint_ = ink;
            triangle(points[0], points[1], points[2], leaves.ink, depths, cell.width, cell.height);
            triangle(points[2], points[3], points[0], leaves.ink, depths, cell.width, cell.height);
        }
    }

    void foliage() {
        for (size_t i = 0; i < bodies(); i += 4) {
            const auto* quad = &room_.props.corners[i];
            if (quad->v < 0) {
                blades(*quad);
                continue;
            }
            if ((quad->colour >> 24 & 7) != static_cast<unsigned>(PlantShape::kPicture) || quad->colour >> 27 >= kPlantPictures) continue;
            const auto picture = static_cast<PlantPicture>(quad->colour >> 27);
            const unsigned variant = static_cast<unsigned>(quad->u) >> 7 & 63;
            auto at = std::find_if(plants_.begin(), plants_.end(), [&](const Picture& p) { return p.picture == picture && p.variant == variant; });
            if (at == plants_.end()) {
                const auto tree = std::find_if(trees_.begin(), trees_.end(), [&](const Tree& t) { return t.picture == picture || (t.has_foot() && t.foot == picture); });
                leaves_ = nullptr;
                if (picture == kHedgePicture) {
                    at = plants_.insert(at, {picture, variant, {}});
                    grow(grow_hedge_picture(static_cast<int>(variant), room_.snows, room_.season), {}, picture, at->leaves);
                } else if (tree != trees_.end()) {
                    at = plants_.insert(at, {picture, variant, {}});
                    Tree small = with_large_leaves(*tree);
                    small.snows = room_.snows;
                    small.season = room_.season;
                    const Plant plant = grow_tree(small, static_cast<int>(variant));
                    grow(small.picture == picture ? plant.crown : plant.foot, small, picture, at->leaves);
                } else continue;
            }
            leaves_ = &at->leaves;
            face(quad, false, 0, 0);
        }
        leaves_ = nullptr;
    }

    void blades(const Corner& p) {
        const auto size = static_cast<unsigned>(p.u);
        const float h = static_cast<float>(size >> 6 & 127) / 8;
        const float wide = static_cast<float>(size & 63) / 8;
        const float toward = eye_.z / std::max(eye_.z - p.z, 1.0f);
        const float x = eye_.x + (p.x - eye_.x) * toward - left_;
        const float y = (eye_.y + (p.y - eye_.y) * toward - top_) * kPitch - static_cast<float>(strip_top_);
        if (x + wide < 0 || x - wide >= kWidth || y < 0 || y - h > static_cast<float>(strip_rows_)) return;
        const float lean = (static_cast<float>(p.colour >> 16 & 255) - 128) / 16;
        const uint32_t shade = (p.colour & 255) / 3;
        const bool flower = (p.colour >> 24 & 7) == MeadowCard::kPetals;
        paint_ = flower ? 0xffb6dbffu : 0xff4c8b24u + shade + ((shade / 2) << 8);
        const float open = static_cast<float>(p.colour >> 8 & 255);
        leaves_ = nullptr;
        for (int k = -1; k <= 1; ++k) {
            const float dx = static_cast<float>(k) * wide * 0.44f;
            const Sample a{x + dx - 0.65f, y, p.z + 1, 0, 0, 0.7f * open}, b{x + dx + 0.65f, y, p.z + 1, 0, 0, open};
            const Sample c{x + 2 * dx + lean, y - h * (k ? 0.73f : 1), p.z + h, 0, 0, 1.4f * open};
            triangle(a, b, c, colours_, depth_, kWidth, strip_rows_);
        }
    }

    void solid(const Corner* quad, const StoreyColour& colour) {
        const auto channel = [](double value) { return static_cast<uint32_t>(std::clamp(value * 255, 0.0, 255.0)); };
        if ((quad->colour >> 24 & 31) == Matter::kShade) return;
        paint_ = channel(colour.red) | channel(colour.green) << 8 | channel(colour.blue) << 16 | 0xff000000u;
        face(quad, false, 0, 0);
    }

    void face(const Corner* quad, bool ground, float u, float v) {
        Sample points[4];
        float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
        for (size_t i = 0; i < 4; ++i) {
            const auto& p = quad[i];
            const float across = (static_cast<float>(p.colour & 255) - 128) / 127;
            const float along = (static_cast<float>(p.colour >> 8 & 255) - 128) / 127;
            const float lit_from_above = static_cast<float>(p.colour >> 16 & 255) / 255;
            const bool card = !ground && (p.colour >> 24 & kIsCard);
            const float dim = ground && u < Relief::kTrodden ? static_cast<float>(p.colour >> 24) / 255 : 1;
            const float toward = eye_.z / std::max(eye_.z - p.z, 1.0f);
            const float x = eye_.x + (p.x - eye_.x) * toward;
            const float y = eye_.y + (p.y - eye_.y) * toward;
            const float light = card ? 1 : (0.50f + 0.55f * lit_from_above + 0.14f * across - 0.14f * along) * dim;
            if (leaves_) {
                const auto at = static_cast<unsigned>(p.u);
                const float row = static_cast<float>(at >> 3 & 15) / 15;
                points[i] = {x - left_, (y - top_) * kPitch - static_cast<float>(strip_top_), p.z, static_cast<float>((at & 7) * static_cast<unsigned>(leaves_->width)) / 6,
                             row * static_cast<float>(leaves_->height), 175 + 95 * lit_from_above};
            } else {
                points[i] = {x - left_, (y - top_) * kPitch - static_cast<float>(strip_top_) - (card ? lit_from_above * 255 : 0), p.z,
                             p.u - u - origin_x_, p.v - v - origin_y_, light * 256};
            }
            min_x = std::min(min_x, points[i].x);
            max_x = std::max(max_x, points[i].x);
            min_y = std::min(min_y, points[i].y);
            max_y = std::max(max_y, points[i].y);
        }
        if (max_x < 0 || min_x >= kWidth || max_y < 0 || min_y >= static_cast<float>(strip_rows_)) return;
        triangle(points[0], points[1], points[2], colours_, depth_, kWidth, strip_rows_);
        triangle(points[2], points[3], points[0], colours_, depth_, kWidth, strip_rows_);
    }

    void triangle(const Sample& a, const Sample& b, const Sample& c, std::vector<uint32_t>& colour, std::vector<float>& depth, int width, int high) {
        const int x0 = std::max(0, static_cast<int>(std::min({a.x, b.x, c.x})));
        const int y0 = std::max(0, static_cast<int>(std::min({a.y, b.y, c.y})));
        const int x1 = std::min(width, static_cast<int>(std::max({a.x, b.x, c.x}) + 1));
        const int y1 = std::min(high, static_cast<int>(std::max({a.y, b.y, c.y}) + 1));
        if (x1 <= x0 || y1 <= y0) return;
        const float bx = b.x - a.x, by = b.y - a.y, cx = c.x - a.x, cy = c.y - a.y;
        const float cross = bx * cy - by * cx;
        if (std::abs(cross) < 0.001f) return;
        const float inverse = 1 / cross;
        for (int y = y0; y < y1; ++y) {
            const float dy = static_cast<float>(y) + 0.5f - a.y;
            for (int x = x0; x < x1; ++x) {
                const float dx = static_cast<float>(x) + 0.5f - a.x;
                const float s = (dx * cy - dy * cx) * inverse, t = (dy * bx - dx * by) * inverse;
                if (s < -0.0001f || t < -0.0001f || s + t > 1.0001f) continue;
                const size_t at = static_cast<size_t>(y * width + x);
                const auto mix = [&](float Sample::*member) { return a.*member + (b.*member - a.*member) * s + (c.*member - a.*member) * t; };
                const float height = mix(&Sample::z);
                if (height + 0.01f < depth[at]) continue;
                int light = static_cast<int>(mix(&Sample::light));
                uint32_t ink = paint_;
                if (leaves_) {
                    const int u = std::clamp(static_cast<int>(mix(&Sample::u)), 0, leaves_->width - 1);
                    const int v = std::clamp(static_cast<int>(mix(&Sample::v)), 0, leaves_->height - 1);
                    ink = leaves_->ink[static_cast<size_t>(v * leaves_->width + u)];
                    if (!ink) continue;
                } else if (page_) {
                    const int u = static_cast<int>(mix(&Sample::u)), v = static_cast<int>(mix(&Sample::v));
                    if (u < 0 || v < 0 || u >= static_cast<int>(page_->stride())) continue;
                    const size_t source = static_cast<size_t>(v) * page_->stride() + static_cast<size_t>(u);
                    if (source >= page_->colours.size()) continue;
                    ink = page_->colours[source];
                    if (!(ink >> 24)) continue;
                    light = light * page_->tones[source] / OwnTones::kSame;
                }
                depth[at] = height;
                colour[at] = lit(ink, light);
            }
        }
    }

    struct Picture { PlantPicture picture; unsigned variant; Leaves leaves; };
    const RoomModels& rooms_;
    const RoomModel& room_;
    TiltedCamera::Way eye_;
    float left_, top_, origin_x_ = 0, origin_y_ = 0;
    int rows_, strip_top_ = 0, strip_rows_ = 0;
    std::vector<uint32_t> colours_;
    std::vector<float> depth_;
    std::vector<Tree> trees_;
    std::vector<Picture> plants_;
    const RoomPicture* page_ = nullptr;
    uint32_t paint_ = 0;
    const Leaves* leaves_ = nullptr;
};

}  // namespace

void Miniature::background() {
    const int rows = room_->place.rows > 30 ? 512 : 256;
    // The complete forest path fits in a tall page. Anchor the page in the room so a return or
    // change of view sees exactly the same projection at the same place.
    const auto start = [](float view, double begin, double end, float size, float camera) {
        const float span = size - camera, width = static_cast<float>(end - begin);
        if (width <= size - 112) return static_cast<float>(begin) - (size - width) / 2;
        const float step = std::max(span - 94, 8.0f);
        return (std::floor(view / step) + 0.5f) * step - span / 2;
    };
    const float x = start(left_, room_->left, room_->right, kWidth, 256);
    const float y = start(top_, room_->top, room_->bottom, static_cast<float>(rows) / kPitch, 224);
    if (land_ && rows != rows_) {
        graphics_.remove_texture(land_);
        land_ = 0;
    }
    if (!land_) land_ = graphics_.add_empty_texture(kWidth, rows, false);
    if (!land_) return;
    if (baked_ != serial_ || start_ != x || first_ != y) {
        baked_ = serial_;
        start_ = x;
        first_ = y;
        rows_ = rows;
        Land surface(rooms_, *room_, eye_, start_, first_, rows_);
        for (int strip = 0; strip < rows_; strip += kStrip) {
            const int height = std::min(kStrip, rows_ - strip);
            graphics_.fill_texture(land_, strip, height, surface.draw_strip(strip, height));
        }
    }
    const auto saved = graphics_.settings();
    graphics_.set_shader(-1);
    graphics_.set_filter(true);
    graphics_.set_blending(false);
    const int kRowsOfWorld = rows_ / 4;
    Vertex* to = graphics_.quads(kRowsOfWorld, land_);
    const float u = (left_ - start_) / kWidth;
    for (int i = 0; i < kRowsOfWorld; ++i) {
        const float v0 = static_cast<float>(i) / static_cast<float>(kRowsOfWorld), v1 = static_cast<float>(i + 1) / static_cast<float>(kRowsOfWorld);
        const float y1 = top_ + down(first_ - top_ + static_cast<float>(rows_) / kPitch * v0);
        const float y2 = top_ + down(first_ - top_ + static_cast<float>(rows_) / kPitch * v1);
        *to++ = {left_, y1, 0xffffffffu, u, v0};
        *to++ = {left_ + 256, y1, 0xffffffffu, u + 256.0f / kWidth, v0};
        *to++ = {left_ + 256, y2, 0xffffffffu, u + 256.0f / kWidth, v1};
        *to++ = {left_, y2, 0xffffffffu, u, v1};
    }
    graphics_.set_settings(saved);
}

// The game's HUD and menu crop remain on the stage. Its sides show the same geometry beyond
// the stage, at the same depth and from the same point of view.
bool Miniature::around(const Placing& place, const Rectangle& window) {
    if (!drawn_ || !land_ || !place.shown.width || !place.shown.height) return false;
    const auto saved = graphics_.settings();
    graphics_.set_shader(-1);
    graphics_.set_filter(true);
    graphics_.set_blending(false);
    const float centre = static_cast<float>(place.left) + static_cast<float>(place.shown.width) / 2;
    const float across = static_cast<float>(place.shown.width) / 256, high = static_cast<float>(place.shown.height) / 224;
    constexpr int kBands = 32;
    Vertex* to = graphics_.quads(2 * kBands, land_);
    const auto end = [&](int row, int side, bool outer) {
        const float v = static_cast<float>(row) / kBands;
        const float at = down(first_ - top_ + static_cast<float>(rows_) / kPitch * v);
        const float from = (side ? window.right : window.left) - centre;
        const float dx = outer ? from : 0;
        const float x = 128 + dx / (across * light_.width_at(at));
        const int line = std::clamp(static_cast<int>(at / MiniatureLight::kStep), 0, MiniatureLight::kDown - 1);
        const uint32_t light = light_.light[line][side ? MiniatureLight::kAcross - 1 : 0];
        const uint32_t ink = lit(light, (255 - fade_) * (outer ? 1 : 2));
        return Vertex{centre + dx, static_cast<float>(place.top) + at * high, ink, std::clamp((left_ - start_ + x) / kWidth, 0.0f, 1.0f), v};
    };
    for (int side : {0, 1}) {
        for (int i = 0; i < kBands; ++i) {
            *to++ = end(i, side, !side);
            *to++ = end(i, side, side);
            *to++ = end(i + 1, side, side);
            *to++ = end(i + 1, side, !side);
        }
    }
    graphics_.set_settings(saved);
    return true;
}

}  // namespace beyond
#endif
