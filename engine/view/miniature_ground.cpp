#include "view/miniature.h"

#if defined(__3DS__)

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <utility>

#include "draw/sdl_flat.h"
#include "view/flora.h"
#include "view/forest_trees.h"
#include "view/hedges.h"
#include "view/modeller.h"
#include "view/room_picture.h"
#include "view/season_leaves.h"
#include "view/snow.h"
#include "view/solids.h"
#include "view/storey_colours.h"
#include "view/tones.h"
#include "view/wood.h"
#include "view/wood_grain.h"
#include "view/wood_stock.h"

namespace beyond {

namespace {

// The same room meshes and their flat pictures as on the other screens. Here the eye is fixed, so the static
// triangles need be sampled only once. Store them in coordinates on the floor, then the lens can keep moving.
constexpr int kNarrow = 384, kWide = 640;
constexpr float kPitch = 0.75f;

struct Sample {
    float x, y, z;
    float u, v, light;
};

inline uint32_t lit(uint32_t ink, int light) {
    if (light <= 0) return 0xff000000u;
    const uint32_t scale = static_cast<uint32_t>(light);
    const uint32_t r = std::min<uint32_t>(((ink & 255u) * scale) >> 8, 255u);
    const uint32_t g = std::min<uint32_t>((((ink >> 8) & 255u) * scale) >> 8, 255u);
    const uint32_t b = std::min<uint32_t>((((ink >> 16) & 255u) * scale) >> 8, 255u);
    return 0xff000000u | r | (g << 8) | (b << 16);
}

inline uint32_t pack_rgb(float r, float g, float b) {
    const auto byte = [](float v) { return static_cast<uint32_t>(std::clamp(v * 255.0f + 0.5f, 0.0f, 255.0f)); };
    return 0xff000000u | byte(r) | (byte(g) << 8) | (byte(b) << 16);
}

void calm_down_plant(float* colours, float much) {
    float middle[3] = {};
    for (int i = 0; i < kColoursOfPlant * 4; ++i) {
        if (i % 4 < 3) middle[i % 4] += colours[i] / kColoursOfPlant;
    }
    const float grey = middle[0] * 0.3f + middle[1] * 0.6f + middle[2] * 0.1f;
    for (int i = 0; i < kColoursOfPlant * 4; ++i) {
        if (i % 4 < 3) colours[i] += (middle[i % 4] + (grey - middle[i % 4]) * much - colours[i]) * much;
    }
}

class Land {
public:
    static constexpr int kBand = 32;  // 32-row bands (~80 KiB each at width=640) avoid >1 MiB contiguous buffers

    Land(RoomModels& rooms, const RoomModel& room, const TiltedCamera& camera, float left, float top, int width, int rows)
        : rooms_(rooms), room_(room), eye_(camera.eye()), lean_(camera.lean()), left_(left), top_(top), width_(width), rows_(rows),
          tone_(room.floor == 0 ? plain_tone() : room.is_house && room.floor == 6 ? tone_of_a_house() : room.snows ? tone_of_the_winter() : tone_of(room.floor)),
          trees_(plants_end() ? all_trees(room.floor) : std::vector<Tree>{}) {
        eye_.x += left + static_cast<float>(width - 256) / 2;
        eye_.y += top + static_cast<float>(rows) / (2 * kPitch) - 112;
        build_palettes();
    }

    void ensure_buffers() {
        if (!colours_.empty()) return;
        const uint32_t bg = room_.floor == 0 ? 0xff101c11u : 0xff090605u;
        const size_t bands = static_cast<size_t>((rows_ + kBand - 1) / kBand);
        colours_.reserve(bands);
        depth_.reserve(bands);
        for (int y = 0; y < rows_; y += kBand) {
            const size_t count = static_cast<size_t>(std::min(kBand, rows_ - y)) * static_cast<size_t>(width_);
            auto cband = std::make_unique<uint32_t[]>(count);
            std::fill_n(cband.get(), count, bg);
            colours_.push_back(std::move(cband));
            auto dband = std::make_unique<float[]>(count);
            std::fill_n(dband.get(), count, -10000.0f);
            depth_.push_back(std::move(dband));
        }
    }

    void draw() {
        const Rectangle seen{left_ - 64, top_ - 64, left_ + static_cast<float>(width_) + 64, top_ + static_cast<float>(rows_) / kPitch + 96};
        const size_t body_start = plants_end(), body_stop = bodies_end(), wood_stop = wood_end();
        // Run all relief parts first so room_.relief can be freed before scenery/overhead RoomPictures run,
        // and defer allocating Land's 2.5 MiB colour/depth bands until after the first RoomPicture finishes Outlines/OwnTones.
        constexpr int kOrder[] = {Atlas::kLower, Atlas::kUpper, Atlas::kHigher, Atlas::kRoof,
                                  RoomPicture::kStones, RoomPicture::kRampart, Atlas::kScenery, Atlas::kOverhead};
        static_assert(std::size(kOrder) == RoomPicture::kParts);
        for (const int part : kOrder) {
            if (part == Atlas::kScenery) rooms_.release_relief_bake(room_);
            RoomPicture page;
            const bool laid = page.lay(rooms_, room_, part, RoomPicture::side_in(room_, part, seen));
            if (part == Atlas::kLower || part == Atlas::kUpper) rooms_.release_ground_picture(room_, part == Atlas::kUpper);
            if (!laid) continue;
            for (int step = RoomPicture::kLookAt; step < RoomPicture::kSteps; ++step) page.go_on(step);
            if (tone_.much > 0) tone_page(page);
            ensure_buffers();
            page_ = &page;
            page_stride_ = static_cast<int>(page.stride());
            page_height_ = page_stride_ > 0 ? static_cast<int>(page.colours.size()) / page_stride_ : 0;
            origin_x_ = static_cast<float>((page.side().column - 1) * kTile + (part < Atlas::kPlaces ? room_.left : 0));
            origin_y_ = static_cast<float>((page.side().row - 1) * kTile + (part < Atlas::kPlaces ? room_.top : 0));
            if (part == Atlas::kScenery || part == Atlas::kOverhead) {
                for (size_t i = body_start; i + 3 < body_stop; i += 4) {
                    const auto* quad = room_.props.quad_at(i);
                    const bool told = WoodGrain::is_told(*quad);
                    const Corner bare = told ? WoodGrain::without(*quad) : *quad;
                    if (bare.u >= Props::kOnCanvas - 8192 || (bare.u >= Props::kOverhead / 2) != (part == Atlas::kOverhead)) continue;
                    if ((quad->colour >> 24 & 31) == Matter::kShade) continue;
                    const float u_off = part == Atlas::kOverhead ? Props::kOverhead : 0.0f;
                    const float v_off = std::floor(bare.v / static_cast<float>(Modeller::kPlain)) * static_cast<float>(Modeller::kPlain);
                    face(quad, false, u_off, v_off, told);
                }
                continue;
            }
            for (const auto& place : room_.relief.parts) {
                if (place.above) continue;
                const int source = place.pass <= Relief::kLower ? Atlas::kLower : place.pass <= Relief::kBetween ? Atlas::kUpper :
                                   place.pass == Relief::kHigher ? Atlas::kHigher : Atlas::kRoof;
                if (part != source && part < Atlas::kPlaces) continue;
                for (size_t i = place.first; i < place.first + place.count; ++i) {
                    const Corner* quad = room_.relief.quad_at(i * 4);
                    const int kind = static_cast<int>(std::floor(quad->u / Relief::kBeside + 0.5f));
                    if ((kind < 8 && (kind & 1) ? static_cast<int>(RoomPicture::kStones) : source) != part) continue;
                    const float matter = std::floor((quad->v + 1024) / Relief::kMatter);
                    face(quad, true, static_cast<float>(kind) * Relief::kBeside, matter * Relief::kMatter, false);
                }
            }
        }
        page_ = nullptr;
        rooms_.release_relief_bake(room_);
        ensure_buffers();
        for (size_t i = body_start; i + 3 < body_stop; i += 4) {
            const auto* quad = room_.props.quad_at(i);
            if (StoreyColour::is_known(*quad)) solid(quad, StoreyColour::of(*quad));
        }
        for (size_t i = 0; i + 3 < room_.storey.corners.size(); i += 4) {
            const auto* quad = &room_.storey.corners[i];
            if (!StoreyColour::runs(*quad)) solid(quad, StoreyColour::told_by(*quad));
        }
        if (wood_stop > body_stop) draw_wood(body_stop, wood_stop);
        if (body_start) foliage(body_start);
        std::vector<std::unique_ptr<float[]>>().swap(depth_);
        std::vector<Tree>().swap(trees_);
        std::vector<Picture>().swap(plants_);
    }

    void upload_and_release(Graphics& graphics, int texture) {
        for (int y = 0; y < rows_; y += kBand) {
            const int count = std::min(kBand, rows_ - y);
            auto& band = colours_[static_cast<size_t>(y / kBand)];
            graphics.fill_texture(texture, y, count, band.get());
            band.reset();
        }
        std::vector<std::unique_ptr<uint32_t[]>>().swap(colours_);
    }

private:
    uint32_t* colour_row(int y) { return colours_[static_cast<size_t>(y / kBand)].get() + static_cast<size_t>(y % kBand) * static_cast<size_t>(width_); }
    float* depth_row(int y) { return depth_[static_cast<size_t>(y / kBand)].get() + static_cast<size_t>(y % kBand) * static_cast<size_t>(width_); }
    size_t group_stride() const { return static_cast<size_t>(room_.props.rows) * Props::kGroups; }

    size_t plants_end() const {
        const auto& props = room_.props;
        const size_t stride = group_stride();
        return props.rows && props.starts.size() > stride ? static_cast<size_t>(props.starts[stride]) * 4 : 0;
    }

    size_t bodies_end() const {
        const auto& props = room_.props;
        const size_t stride = group_stride();
        return props.rows && props.starts.size() > 2 * stride ? static_cast<size_t>(props.starts[2 * stride]) * 4 : props.corner_count();
    }

    size_t wood_end() const {
        const auto& props = room_.props;
        const size_t stride = group_stride();
        return props.rows && props.starts.size() > 3 * stride ? static_cast<size_t>(props.starts[3 * stride]) * 4 : props.corner_count();
    }

    void build_palettes() {
        float colours[kPlantColours * kColoursOfPlant * 4] = {};
        for (int i = 0; i < kPlantColours * kColoursOfPlant; ++i) {
            std::copy(std::begin(kPlantPalette[i]), std::end(kPlantPalette[i]), colours + i * 4);
            colours[i * 4 + 3] = kPlantWidths[i / kColoursOfPlant];
        }
        const Flora& flora = flora_of(room_.floor);
        for (const Flora::Tint& tint : flora.tints) {
            for (int i = 0; i < kColoursOfPlant && tint.width > 0; ++i) {
                float* const to = colours + (tint.colours * kColoursOfPlant + i) * 4;
                std::copy(std::begin(tint.shades[i]), std::end(tint.shades[i]), to);
                to[3] = tint.width;
            }
        }
        for (int plant = 0; plant < kPlantColours && flora.calm > 0; ++plant) calm_down_plant(colours + plant * kColoursOfPlant * 4, flora.calm);
        colour_season(room_.season, colours);
        for (int i = 0; i < 3 && room_.snows; ++i) {
            std::copy(std::begin(kSnowOnLeaves[i]), std::end(kSnowOnLeaves[i]), colours + (kWhiteColours * kColoursOfPlant + i) * 4);
        }
        constexpr Family kBlossoms{0.5f, 1.15f, 1}, kOthers{0.65f, 1.15f, 1};
        for (int i = 0; i < kPlantColours * kColoursOfPlant; ++i) {
            const int plant = i / kColoursOfPlant;
            const bool blooms = plant == kPinkColours || plant == kRedColours || plant == kYellowColours || plant == kVioletColours || plant == kWhiteColours;
            const float* from = colours + i * 4;
            const Colour there = toned(tone_, {from[0], from[1], from[2]}, blooms ? kBlossoms : kOthers);
            plant_palette_[i][0] = there.red;
            plant_palette_[i][1] = there.green;
            plant_palette_[i][2] = there.blue;
        }
        constexpr struct {
            Colour colour;
            Matter::Kind like;
        } kWood[] = {{{0.228f, 0.160f, 0.108f}, Matter::kWood}, {{0.700f, 0.495f, 0.297f}, Matter::kWood}, {{0.985f, 0.778f, 0.495f}, Matter::kWood},
                     {{0.275f, 0.375f, 0.135f}, Matter::kLeaves}, {{0.150f, 0.118f, 0.092f}, Matter::kWood}, {{0.560f, 0.610f, 0.500f}, Matter::kWood}};
        constexpr Colour kSnow{0.84f, 0.80f, 0.68f};
        for (size_t i = 0; i < std::size(kWood); ++i) {
            const Colour there = room_.snows && kWood[i].like == Matter::kLeaves ? kSnow : toned(tone_, kWood[i].colour, kWood[i].like);
            wood_palette_[i][0] = there.red;
            wood_palette_[i][1] = there.green;
            wood_palette_[i][2] = there.blue;
        }
    }

    void tone_page(RoomPicture& page) const {
        constexpr float kInv = 1.0f / 255.0f;
        for (size_t y = 0; y < page.colours.rows; ++y) {
            uint32_t* const row = page.colours.row(y);
            for (size_t x = 0; x < page.colours.stride; ++x) {
                uint32_t& pixel = row[x];
                if (!(pixel >> 24)) continue;
                const Colour there = toned(tone_, {static_cast<float>(pixel & 255u) * kInv, static_cast<float>((pixel >> 8) & 255u) * kInv,
                                                   static_cast<float>((pixel >> 16) & 255u) * kInv});
                pixel = (pixel & 0xff000000u) | (pack_rgb(there.red, there.green, there.blue) & 0x00ffffffu);
            }
        }
    }

    uint32_t wood_colour(const Corner& first) const {
        const WoodKind kind = kind_of_wood(first);
        const float up = static_cast<float>((first.colour >> 16) & 255u) * (1.0f / 255.0f);
        float rgb[3];
        if (kind == WoodKind::kCut) {
            std::copy_n(wood_palette_[2], 3, rgb);
        } else if (kind == WoodKind::kSoil) {
            std::copy_n(wood_palette_[4], 3, rgb);
        } else if (kind == WoodKind::kFungus) {
            std::copy_n(wood_palette_[5], 3, rgb);
        } else if (kind == WoodKind::kDark) {
            for (int c = 0; c < 3; ++c) rgb[c] = wood_palette_[0][c] * 0.45f;
        } else if (kind == WoodKind::kBlade) {
            rgb[0] = 0.24f, rgb[1] = 0.50f, rgb[2] = 0.20f;
        } else {
            const float moss = static_cast<float>((static_cast<uint32_t>(first.u) >> 20) & 15u) * (0.55f / 15.0f);
            const float tone = 0.30f + 0.55f * up;
            for (int c = 0; c < 3; ++c) {
                const float bark = wood_palette_[0][c] + (wood_palette_[1][c] - wood_palette_[0][c]) * tone;
                rgb[c] = bark + (wood_palette_[3][c] - bark) * moss;
            }
        }
        const float shade = 0.55f + 0.45f * up;
        return pack_rgb(rgb[0] * shade, rgb[1] * shade, rgb[2] * shade);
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
        leaves.ink.assign(static_cast<size_t>(cell.width * cell.height), 0);
        std::vector<float> depths(leaves.ink.size(), -10000.0f);
        const float left = static_cast<float>(tree.middle) - static_cast<float>(cell.width) / 2;
        const float top = static_cast<float>(above_middle(tree, picture, sight));
        const float cosine = static_cast<float>(sight.cosine), sine = static_cast<float>(sight.sine);
        for (size_t i = 0; i + 3 < corners.size(); i += 4) {
            const auto& first = corners[i];
            uint32_t ink = 0;
            if (is_wood(first)) {
                if (kind_of_wood(first) == WoodKind::kPlain) continue;
                ink = wood_colour(first);
            } else {
                const auto kind = static_cast<PlantShape>(first.colour >> 24 & 7);
                const auto which = static_cast<unsigned>(first.colour >> 27) % kPlantColours;
                const float* s0 = plant_palette_[which * kColoursOfPlant];
                const float* s1 = plant_palette_[which * kColoursOfPlant + 1];
                const float* s2 = plant_palette_[which * kColoursOfPlant + 2];
                const float shine = static_cast<float>((static_cast<int>(first.u) >> 7) & 63) * (1.0f / 63.0f);
                const float up = static_cast<float>((first.colour >> 16) & 255u) * (1.0f / 255.0f);
                if (kind == PlantShape::kHollow) {
                    ink = pack_rgb(s0[0] * 0.48f, s0[1] * 0.48f, s0[2] * 0.48f);
                } else {
                    const float light = std::clamp(0.65f * up + 0.55f * shine - 0.22f, 0.0f, 1.0f);
                    const float shade = 0.62f + 0.38f * up;
                    float rgb[3];
                    if (light < 0.5f) {
                        const float k = light * 2.0f;
                        for (int c = 0; c < 3; ++c) rgb[c] = (s0[c] + (s1[c] - s0[c]) * k) * shade;
                    } else {
                        const float k = (light - 0.5f) * 2.0f;
                        for (int c = 0; c < 3; ++c) rgb[c] = (s1[c] + (s2[c] - s1[c]) * k) * shade;
                    }
                    ink = pack_rgb(rgb[0], rgb[1], rgb[2]);
                }
            }
            Sample points[4];
            for (int j = 0; j < 4; ++j) {
                const auto& p = corners[i + static_cast<size_t>(j)];
                points[j] = {p.x - left, top + p.y * cosine - p.z * sine, p.y * sine + p.z * cosine, 0, 0, 256};
            }
            fill_flat(points[0], points[1], points[2], ink, leaves.ink, depths, cell.width, cell.height);
            fill_flat(points[2], points[3], points[0], ink, leaves.ink, depths, cell.width, cell.height);
        }
    }

    void draw_wood(size_t first, size_t stop) {
        leaves_ = nullptr;
        for (size_t i = first; i + 3 < stop; i += 4) {
            const auto* quad = room_.props.quad_at(i);
            if (!is_wood(*quad) || kind_of_wood(*quad) == WoodKind::kPlain) continue;
            paint_ = wood_colour(*quad);
            const float high = is_aloft(*quad) ? static_cast<float>(WoodCorner::kAloft) : 0.0f;
            Sample points[4];
            float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
            for (size_t j = 0; j < 4; ++j) {
                const auto& p = quad[j];
                const float px = p.x + lean_.x * high, py = p.y + lean_.y * high, pz = p.z + lean_.z * high;
                const float across = (static_cast<float>(p.colour & 255u) - 128.0f) * (1.0f / 127.0f);
                const float along = (static_cast<float>((p.colour >> 8) & 255u) - 128.0f) * (1.0f / 127.0f);
                const float up = static_cast<float>((p.colour >> 16) & 255u) * (1.0f / 255.0f);
                const float toward = eye_.z / std::max(eye_.z - pz, 1.0f);
                const float x = eye_.x + (px - eye_.x) * toward - left_;
                const float y = (eye_.y + (py - eye_.y) * toward - top_) * kPitch;
                const float light = (0.58f + 0.48f * up + 0.14f * across - 0.14f * along) * 256.0f;
                points[j] = {x, y, pz, 0, 0, light};
                min_x = std::min(min_x, x);
                max_x = std::max(max_x, x);
                min_y = std::min(min_y, y);
                max_y = std::max(max_y, y);
            }
            if (max_x < 0 || min_x >= static_cast<float>(width_) || max_y < 0 || min_y >= static_cast<float>(rows_)) continue;
            fill_solid(points[0], points[1], points[2]);
            fill_solid(points[2], points[3], points[0]);
        }
    }

    void foliage(size_t stop) {
        const PlantSight sight;
        for (size_t i = 0; i < stop; i += 4) {
            const auto* quad = room_.props.quad_at(i);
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
                    if (small.has_foot() && small.foot == picture && small.trunk > 0) {
                        std::vector<Corner> foot = WoodStock::all().wood(trunk_on_picture(small, static_cast<int>(variant)), sight);
                        if (small.snows) clear_grass(foot);
                        set_bark(foot, small.bark);
                        if (small.kind > Tree::kFlowers) open_top(foot);
                        grow(foot, small, picture, at->leaves);
                    } else if (small.picture == picture) {
                        small.trunk = 0;
                        small.tub = 0;
                        const Plant plant = grow_tree(small, static_cast<int>(variant), sight);
                        grow(plant.crown, small, picture, at->leaves);
                    } else {
                        const Plant plant = grow_tree(small, static_cast<int>(variant), sight);
                        grow(plant.foot, small, picture, at->leaves);
                    }
                } else continue;
            }
            leaves_ = &at->leaves;
            face(quad, false, 0, 0, false);
        }
        leaves_ = nullptr;
    }

    void blades(const Corner& p) {
        const auto size = static_cast<unsigned>(p.u);
        const float h = static_cast<float>(size >> 6 & 127) / 8;
        const float wide = static_cast<float>(size & 63) / 8;
        const float toward = eye_.z / std::max(eye_.z - p.z, 1.0f);
        const float x = eye_.x + (p.x - eye_.x) * toward - left_;
        const float y = (eye_.y + (p.y - eye_.y) * toward - top_) * kPitch;
        if (x + wide < 0 || x - wide >= static_cast<float>(width_) || y < 0 || y - h > static_cast<float>(rows_)) return;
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
            fill_solid(a, b, c);
        }
    }

    void solid(const Corner* quad, const StoreyColour& colour) {
        if ((quad->colour >> 24 & 31) == Matter::kShade) return;
        const Colour there = tone_.much > 0 ? toned(tone_, {static_cast<float>(colour.red), static_cast<float>(colour.green), static_cast<float>(colour.blue)})
                                            : Colour{static_cast<float>(colour.red), static_cast<float>(colour.green), static_cast<float>(colour.blue)};
        paint_ = pack_rgb(there.red, there.green, there.blue);
        face(quad, false, 0, 0, false);
    }

    void face(const Corner* quad, bool ground, float u, float v, bool unwrap_wood) {
        Sample points[4];
        float min_x = 1e9f, max_x = -1e9f, min_y = 1e9f, max_y = -1e9f;
        for (size_t i = 0; i < 4; ++i) {
            const auto& p = quad[i];
            const float across = (static_cast<float>(p.colour & 255u) - 128.0f) * (1.0f / 127.0f);
            const float along = (static_cast<float>((p.colour >> 8) & 255u) - 128.0f) * (1.0f / 127.0f);
            const float lit_from_above = static_cast<float>((p.colour >> 16) & 255u) * (1.0f / 255.0f);
            const bool card = !ground && !leaves_ && (p.colour >> 24 & kIsCard);
            const float dim = ground && u < Relief::kTrodden ? static_cast<float>(p.colour >> 24) * (1.0f / 255.0f) : 1.0f;
            float px = p.x, py = p.y, pz = p.z;
            if (leaves_) {
                const auto at = static_cast<unsigned>(p.u);
                const float high = static_cast<float>((at >> 13) & 127u);
                px += lean_.x * high;
                py += lean_.y * high;
                pz += lean_.z * high;
                const float toward = eye_.z / std::max(eye_.z - pz, 1.0f);
                const float x = eye_.x + (px - eye_.x) * toward;
                const float y = eye_.y + (py - eye_.y) * toward;
                const float row = static_cast<float>((at >> 3) & 15u) * (1.0f / 15.0f);
                points[i] = {x - left_, (y - top_) * kPitch, pz, static_cast<float>((at & 7u) * static_cast<unsigned>(leaves_->width)) * (1.0f / 6.0f),
                             row * static_cast<float>(leaves_->height), 175.0f + 95.0f * lit_from_above};
            } else {
                const float toward = eye_.z / std::max(eye_.z - pz, 1.0f);
                const float x = eye_.x + (px - eye_.x) * toward;
                const float y = eye_.y + (py - eye_.y) * toward;
                const float light = card ? 1.0f : (0.50f + 0.55f * lit_from_above + 0.14f * across - 0.14f * along) * dim;
                const Corner uv = unwrap_wood ? WoodGrain::without(p) : p;
                points[i] = {x - left_, (y - top_) * kPitch - (card ? lit_from_above * 255.0f : 0.0f), pz,
                             uv.u - u - origin_x_, uv.v - v - origin_y_, light * 256.0f};
            }
            min_x = std::min(min_x, points[i].x);
            max_x = std::max(max_x, points[i].x);
            min_y = std::min(min_y, points[i].y);
            max_y = std::max(max_y, points[i].y);
        }
        if (max_x < 0 || min_x >= static_cast<float>(width_) || max_y < 0 || min_y >= static_cast<float>(rows_)) return;
        if (leaves_) {
            fill_leaves(points[0], points[1], points[2]);
            fill_leaves(points[2], points[3], points[0]);
        } else if (page_) {
            fill_page(points[0], points[1], points[2]);
            fill_page(points[2], points[3], points[0]);
        } else {
            fill_solid(points[0], points[1], points[2]);
            fill_solid(points[2], points[3], points[0]);
        }
    }

    struct EdgeSetup {
        int x0, y0, x1, y1;
        float ds_dx, ds_dy, dt_dx, dt_dy, dw_dx;
        bool valid;
    };

    static EdgeSetup setup_triangle(const Sample& a, const Sample& b, const Sample& c, int width, int high) {
        const int x0 = std::max(0, static_cast<int>(std::min({a.x, b.x, c.x})));
        const int y0 = std::max(0, static_cast<int>(std::min({a.y, b.y, c.y})));
        const int x1 = std::min(width, static_cast<int>(std::max({a.x, b.x, c.x}) + 1.0f));
        const int y1 = std::min(high, static_cast<int>(std::max({a.y, b.y, c.y}) + 1.0f));
        if (x1 <= x0 || y1 <= y0) return {0, 0, 0, 0, 0, 0, 0, 0, 0, false};
        const float bx = b.x - a.x, by = b.y - a.y, cx = c.x - a.x, cy = c.y - a.y;
        const float cross = bx * cy - by * cx;
        if (std::abs(cross) < 0.001f) return {0, 0, 0, 0, 0, 0, 0, 0, 0, false};
        const float inv = 1.0f / cross;
        const float ds_dx = cy * inv, ds_dy = -cx * inv, dt_dx = -by * inv, dt_dy = bx * inv;
        return {x0, y0, x1, y1, ds_dx, ds_dy, dt_dx, dt_dy, -(ds_dx + dt_dx), true};
    }

    static bool span_of(const EdgeSetup& e, float s0, float t0, int& start, int& end) {
        constexpr float kEps = 0.0001f;
        float lo = 0.0f, hi = static_cast<float>(e.x1 - e.x0 - 1);
        const auto clip = [&](float v, float dv) {
            if (dv > 1e-7f) lo = std::max(lo, (-kEps - v) / dv);
            else if (dv < -1e-7f) hi = std::min(hi, (-kEps - v) / dv);
            else if (v < -kEps) hi = -1.0f;
        };
        clip(s0, e.ds_dx);
        clip(t0, e.dt_dx);
        clip(1.0f - s0 - t0, e.dw_dx);
        const int k0 = static_cast<int>(std::ceil(lo)), k1 = static_cast<int>(std::floor(hi));
        if (k0 > k1) return false;
        start = e.x0 + k0;
        end = e.x0 + k1;
        return true;
    }

    static void fill_flat(const Sample& a, const Sample& b, const Sample& c, uint32_t ink, std::vector<uint32_t>& colour, std::vector<float>& depth, int width, int high) {
        const EdgeSetup e = setup_triangle(a, b, c, width, high);
        if (!e.valid) return;
        const float bz = b.z - a.z, cz = c.z - a.z;
        const float dz_dx = bz * e.ds_dx + cz * e.dt_dx;
        const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
        float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
        float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
        for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
            int start = 0, end = 0;
            if (!span_of(e, s_row, t_row, start, end)) continue;
            const float k = static_cast<float>(start - e.x0);
            float z = a.z + bz * (s_row + k * e.ds_dx) + cz * (t_row + k * e.dt_dx);
            uint32_t* crow = &colour[static_cast<size_t>(y * width)];
            float* drow = &depth[static_cast<size_t>(y * width)];
            for (int x = start; x <= end; ++x, z += dz_dx) {
                if (z + 0.01f >= drow[x]) {
                    drow[x] = z;
                    crow[x] = ink;
                }
            }
        }
    }

    void fill_solid(const Sample& a, const Sample& b, const Sample& c) {
        const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
        if (!e.valid) return;
        const float bz = b.z - a.z, cz = c.z - a.z, bl = b.light - a.light, cl = c.light - a.light;
        const float dz_dx = bz * e.ds_dx + cz * e.dt_dx, dl_dx = bl * e.ds_dx + cl * e.dt_dx;
        const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
        float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
        float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
        const uint32_t ink = paint_;
        for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
            int start = 0, end = 0;
            if (!span_of(e, s_row, t_row, start, end)) continue;
            const float k = static_cast<float>(start - e.x0);
            const float s = s_row + k * e.ds_dx, t = t_row + k * e.dt_dx;
            float z = a.z + bz * s + cz * t, l = a.light + bl * s + cl * t;
            uint32_t* crow = colour_row(y);
            float* drow = depth_row(y);
            for (int x = start; x <= end; ++x, z += dz_dx, l += dl_dx) {
                if (z + 0.01f >= drow[x]) {
                    drow[x] = z;
                    crow[x] = lit(ink, static_cast<int>(l));
                }
            }
        }
    }

    void fill_leaves(const Sample& a, const Sample& b, const Sample& c) {
        const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
        if (!e.valid) return;
        const float bz = b.z - a.z, cz = c.z - a.z, bl = b.light - a.light, cl = c.light - a.light;
        const float bu = b.u - a.u, cu = c.u - a.u, bv = b.v - a.v, cv = c.v - a.v;
        const float dz_dx = bz * e.ds_dx + cz * e.dt_dx, dl_dx = bl * e.ds_dx + cl * e.dt_dx;
        const float du_dx = bu * e.ds_dx + cu * e.dt_dx, dv_dx = bv * e.ds_dx + cv * e.dt_dx;
        const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
        float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
        float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
        const int lw = leaves_->width, lh = leaves_->height;
        const uint32_t* src = leaves_->ink.data();
        for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
            int start = 0, end = 0;
            if (!span_of(e, s_row, t_row, start, end)) continue;
            const float k = static_cast<float>(start - e.x0);
            const float s = s_row + k * e.ds_dx, t = t_row + k * e.dt_dx;
            float z = a.z + bz * s + cz * t, l = a.light + bl * s + cl * t;
            float u = a.u + bu * s + cu * t, v = a.v + bv * s + cv * t;
            uint32_t* crow = colour_row(y);
            float* drow = depth_row(y);
            for (int x = start; x <= end; ++x, z += dz_dx, l += dl_dx, u += du_dx, v += dv_dx) {
                if (z + 0.01f < drow[x]) continue;
                const int iu = std::clamp(static_cast<int>(u), 0, lw - 1);
                const int iv = std::clamp(static_cast<int>(v), 0, lh - 1);
                const uint32_t ink = src[iv * lw + iu];
                if (!ink) continue;
                drow[x] = z;
                crow[x] = lit(ink, static_cast<int>(l));
            }
        }
    }

    void fill_page(const Sample& a, const Sample& b, const Sample& c) {
        const EdgeSetup e = setup_triangle(a, b, c, width_, rows_);
        if (!e.valid) return;
        const float bz = b.z - a.z, cz = c.z - a.z, bl = b.light - a.light, cl = c.light - a.light;
        const float bu = b.u - a.u, cu = c.u - a.u, bv = b.v - a.v, cv = c.v - a.v;
        const float dz_dx = bz * e.ds_dx + cz * e.dt_dx, dl_dx = bl * e.ds_dx + cl * e.dt_dx;
        const float du_dx = bu * e.ds_dx + cu * e.dt_dx, dv_dx = bv * e.ds_dx + cv * e.dt_dx;
        const float dx0 = static_cast<float>(e.x0) + 0.5f - a.x;
        float s_row = dx0 * e.ds_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.ds_dy;
        float t_row = dx0 * e.dt_dx + (static_cast<float>(e.y0) + 0.5f - a.y) * e.dt_dy;
        const int pw = page_stride_, ph = page_height_;
        const ColourBands& pcol = page_->colours;
        const ByteBands& ptone = page_->tones;
        for (int y = e.y0; y < e.y1; ++y, s_row += e.ds_dy, t_row += e.dt_dy) {
            int start = 0, end = 0;
            if (!span_of(e, s_row, t_row, start, end)) continue;
            const float k = static_cast<float>(start - e.x0);
            const float s = s_row + k * e.ds_dx, t = t_row + k * e.dt_dx;
            float z = a.z + bz * s + cz * t, l = a.light + bl * s + cl * t;
            float u = a.u + bu * s + cu * t, v = a.v + bv * s + cv * t;
            uint32_t* crow = colour_row(y);
            float* drow = depth_row(y);
            for (int x = start; x <= end; ++x, z += dz_dx, l += dl_dx, u += du_dx, v += dv_dx) {
                if (z + 0.01f < drow[x]) continue;
                const int iu = static_cast<int>(u), iv = static_cast<int>(v);
                if (static_cast<unsigned>(iu) >= static_cast<unsigned>(pw) || static_cast<unsigned>(iv) >= static_cast<unsigned>(ph)) continue;
                const uint32_t ink = pcol.row(static_cast<size_t>(iv))[iu];
                if (!(ink >> 24)) continue;
                drow[x] = z;
                const int light = std::max(0, static_cast<int>(l)) * ptone.row(static_cast<size_t>(iv))[iu] >> 7;
                crow[x] = lit(ink, light);
            }
        }
    }

    struct Picture { PlantPicture picture; unsigned variant; Leaves leaves; };
    RoomModels& rooms_;
    const RoomModel& room_;
    TiltedCamera::Way eye_, lean_;
    float left_, top_, origin_x_ = 0, origin_y_ = 0;
    int width_, rows_, page_stride_ = 0, page_height_ = 0;
    Tone tone_;
    float plant_palette_[kPlantColours * kColoursOfPlant][3]{};
    float wood_palette_[6][3]{};
    std::vector<std::unique_ptr<uint32_t[]>> colours_;
    std::vector<std::unique_ptr<float[]>> depth_;
    std::vector<Tree> trees_;
    std::vector<Picture> plants_;
    const RoomPicture* page_ = nullptr;
    uint32_t paint_ = 0;
    const Leaves* leaves_ = nullptr;
};

}  // namespace

void Miniature::background() {
    const int page_width = room_->right - room_->left > kNarrow - 112 ? kWide : kNarrow;
    const int rows = room_->place.rows > 30 ? 512 : 256;
    // The complete forest path and 64-wide village fit in a single page. Anchor the page in the room
    // so a return, scroll, or change of view sees the same projection without re-baking mid-walk.
    const auto start = [](float view, double begin, double end, float size, float camera) {
        const float span = size - camera, width = static_cast<float>(end - begin);
        if (width <= size - 112) return static_cast<float>(begin) - (size - width) / 2;
        const float step = std::max(span - 94, 8.0f);
        return (std::floor(view / step) + 0.5f) * step - span / 2;
    };
    const float x = start(left_, room_->left, room_->right, static_cast<float>(page_width), 256);
    const float y = start(top_, room_->top, room_->bottom, static_cast<float>(rows) / kPitch, 224);
    const bool needs_bake = !land_ || baked_ != serial_ || start_ != x || first_ != y || width_ != page_width || rows_ != rows;
    if (needs_bake) {
        if (land_) {
            graphics_.remove_texture(std::exchange(land_, 0));
            SdlFlat::before_room(graphics_);
        }
        if (room_->baked_dropped) {
            rooms_.clear();
            room_ = rooms_.outline();
            if (!room_) return;
            serial_ = room_->serial;
        }
        Land surface(rooms_, *room_, eye_, x, y, page_width, rows);
        surface.draw();
        // Release static room bake meshes and painted floor buffers before allocating `land_` so
        // `land_` lands in freed space and the room retains only live collision/lighting data.
        rooms_.release_bake(*room_);
        land_ = graphics_.add_empty_texture(page_width, rows, false);
        if (!land_) {
            SdlFlat::before_room(graphics_);
            land_ = graphics_.add_empty_texture(page_width, rows, false);
        }
        if (!land_) return;
        baked_ = serial_;
        start_ = x;
        first_ = y;
        width_ = page_width;
        rows_ = rows;
        surface.upload_and_release(graphics_, land_);
    }
    const auto saved = graphics_.settings();
    graphics_.set_shader(-1);
    graphics_.set_filter(true);
    graphics_.set_blending(false);
    // Widen the ground pass into the spare target margins beside view 1 so the top corners of the
    // tilted perspective projection sample real geometry instead of clamping at x=0 and x=256.
    const int target = graphics_.target();
    const Graphics::Detail detail = graphics_.detail(target);
    const Area logical = graphics_.port();
    const Area port = detail.pixels(logical);
    const Area target_area = detail.pixels({0, 0, graphics_.width(target), graphics_.height(target)});
    margin_ = 0;
    if (detail.across > 0) {
        const float top_w = std::max(0.5f, light_.width_at(0.0f));
        const int need = std::clamp(static_cast<int>(std::ceil(128.0f / top_w - 128.0f)) + 4, 0, MiniatureLight::kPad);
        const int avail = std::min({need, port.x, target_area.width - (port.x + port.width)});
        if (avail > 0) {
            const int logical_pad = static_cast<int>(std::lround(static_cast<float>(avail) / detail.across));
            const Area wide_logical{logical.x - logical_pad, logical.y, logical.width + 2 * logical_pad, logical.height};
            const Area wide_phys = detail.pixels(wide_logical);
            if (wide_phys.x == port.x - avail && wide_phys.width == port.width + 2 * avail) {
                margin_ = avail;
                graphics_.set_view(left_ - static_cast<float>(margin_), top_, static_cast<float>(MiniatureLight::kWidth + 2 * margin_),
                                   static_cast<float>(MiniatureLight::kHeight), wide_logical);
            }
        }
    }
    const int strips = rows_ / 4;
    const float world_h = static_cast<float>(rows_) / kPitch;
    const float inv_strips = 1.0f / static_cast<float>(strips);
    if (strip_serial_ != serial_ || strip_rows_ != rows_ || strip_first_ != first_ || strip_top_ != top_ ||
        strip_scale_ != light_.scale || strip_step_ != light_.step) {
        strip_serial_ = serial_;
        strip_rows_ = rows_;
        strip_first_ = first_;
        strip_top_ = top_;
        strip_scale_ = light_.scale;
        strip_step_ = light_.step;
        strip_count_ = strips;
        for (int i = 0; i <= strips; ++i) strip_y_[i] = down(first_ - top_ + world_h * (static_cast<float>(i) * inv_strips));
    }
    int first_strip = 0;
    while (first_strip < strips && strip_y_[first_strip + 1] <= 0.0f) ++first_strip;
    int last_strip = strips;
    while (last_strip > first_strip && strip_y_[last_strip - 1] >= static_cast<float>(MiniatureLight::kHeight)) --last_strip;
    if (last_strip > first_strip) {
        const float x0 = left_ - static_cast<float>(margin_);
        const float x1 = left_ + static_cast<float>(MiniatureLight::kWidth + margin_);
        const float land_l = start_, land_r = start_ + static_cast<float>(width_);
        const float mid_l = std::clamp(land_l, x0, x1), mid_r = std::clamp(land_r, x0, x1);
        const bool has_left = mid_l > x0, has_mid = mid_r > mid_l, has_right = x1 > mid_r;
        const int h_parts = (has_left ? 1 : 0) + (has_mid ? 1 : 0) + (has_right ? 1 : 0);
        const bool pad_top = strip_y_[first_strip] > 0.0f, pad_bot = strip_y_[last_strip] < static_cast<float>(MiniatureLight::kHeight);
        const int v_count = (last_strip - first_strip) + (pad_top ? 1 : 0) + (pad_bot ? 1 : 0);
        Vertex* to = graphics_.quads(v_count * h_parts, land_);
        const float u_mid_l = (mid_l - land_l) / static_cast<float>(width_);
        const float u_mid_r = (mid_r - land_l) / static_cast<float>(width_);
        const auto emit_band = [&](float y0, float y1, float v0, float v1) {
            const auto emit = [&](float a, float b, float ua, float ub) {
                *to++ = {a, y0, 0xffffffffu, ua, v0};
                *to++ = {b, y0, 0xffffffffu, ub, v0};
                *to++ = {b, y1, 0xffffffffu, ub, v1};
                *to++ = {a, y1, 0xffffffffu, ua, v1};
            };
            if (has_left) emit(x0, mid_l, 0.0f, 0.0f);
            if (has_mid) emit(mid_l, mid_r, u_mid_l, u_mid_r);
            if (has_right) emit(mid_r, x1, 1.0f, 1.0f);
        };
        if (pad_top) emit_band(top_, top_ + strip_y_[first_strip], static_cast<float>(first_strip) * inv_strips, static_cast<float>(first_strip) * inv_strips);
        for (int i = first_strip; i < last_strip; ++i) {
            emit_band(top_ + strip_y_[i], top_ + strip_y_[i + 1], static_cast<float>(i) * inv_strips, static_cast<float>(i + 1) * inv_strips);
        }
        if (pad_bot) emit_band(top_ + strip_y_[last_strip], top_ + MiniatureLight::kHeight, static_cast<float>(last_strip) * inv_strips, static_cast<float>(last_strip) * inv_strips);
    }
    graphics_.set_settings(saved);
}

// The game's HUD and menu crop remain on the stage. Its sides show the same geometry beyond
// the stage, using the exact same tilted projection, padded light field, haze and edge glows.
bool Miniature::around(const Placing& place, const Rectangle& window) {
    if (!drawn_ || !land_ || !place.shown.width || !place.shown.height) return false;
    const float stage_l = static_cast<float>(place.left);
    const float stage_r = static_cast<float>(place.left + place.shown.width);
    const float stage_t = static_cast<float>(place.top);
    const float stage_b = static_cast<float>(place.top + place.shown.height);
    const float centre = stage_l + static_cast<float>(place.shown.width) * 0.5f;
    const float across = static_cast<float>(place.shown.width) / static_cast<float>(MiniatureLight::kWidth);
    const float high = static_cast<float>(place.shown.height) / static_cast<float>(MiniatureLight::kHeight);
    const bool has_left = window.left < stage_l;
    const bool has_right = window.right > stage_r;
    const bool has_vert = window.top < stage_t || window.bottom > stage_b;
    if (!has_left && !has_right && !has_vert) return true;

    const auto saved = graphics_.settings();
    graphics_.set_shader(-1);
    graphics_.set_filter(true);
    graphics_.set_blending(false);

    // Reuse the cached vertical strip mapping from background(), clipped cleanly to [0, kHeight].
    constexpr int kMaxBands = 20;
    const int strips = strip_count_;
    if (strips < 1) {
        graphics_.set_settings(saved);
        return true;
    }
    const float inv_strips = 1.0f / static_cast<float>(strips);
    const float* const raw_at = strip_y_;
    float band_at[kMaxBands], band_v[kMaxBands];
    int band_n = 0;
    const float top_at = (window.top - stage_t) / high;
    const float bot_at = (window.bottom - stage_t) / high;
    int first_s = 0;
    while (first_s < strips && raw_at[first_s + 1] <= top_at) ++first_s;
    int last_s = strips;
    while (last_s > first_s && raw_at[last_s - 1] >= bot_at) --last_s;
    const auto interp_v = [&](int idx, float target_at) {
        const float a = raw_at[idx], b = raw_at[idx + 1];
        const float t = (b > a) ? std::clamp((target_at - a) / (b - a), 0.0f, 1.0f) : 0.0f;
        return (static_cast<float>(idx) + t) * inv_strips;
    };
    if (first_s < last_s) {
        if (raw_at[first_s] < top_at) {
            band_at[band_n] = top_at;
            band_v[band_n++] = interp_v(first_s, top_at);
            ++first_s;
        } else if (raw_at[first_s] > top_at) {
            band_at[band_n] = top_at;
            band_v[band_n++] = static_cast<float>(first_s) * inv_strips;
        }
        const int stride = std::max(1, (last_s - first_s + 13) / 14);
        int i = first_s;
        while (i <= last_s && band_n < kMaxBands - 1) {
            if (raw_at[i] >= bot_at) {
                int cut = i;
                while (cut > 0 && raw_at[cut - 1] >= bot_at) --cut;
                band_at[band_n] = bot_at;
                band_v[band_n++] = (cut > 0 && raw_at[cut] > bot_at && raw_at[cut - 1] < bot_at) ? interp_v(cut - 1, bot_at)
                                                                                                  : static_cast<float>(cut) * inv_strips;
                break;
            }
            band_at[band_n] = raw_at[i];
            band_v[band_n++] = static_cast<float>(i) * inv_strips;
            if (i == last_s) break;
            i = std::min(last_s, i + stride);
        }
        if (band_n > 0 && band_at[band_n - 1] < bot_at && band_n < kMaxBands) {
            band_at[band_n] = bot_at;
            band_v[band_n++] = static_cast<float>(last_s) * inv_strips;
        }
    }
    if (band_n < 2) {
        graphics_.set_settings(saved);
        return true;
    }

    const int fade_keep = std::clamp(255 - fade_, 0, 255);
    const auto split_light = [&](uint32_t l, uint32_t& base_ink, uint32_t& over_ink) {
        const auto part = [&](int shift) {
            const int v = static_cast<int>((l >> shift) & 255u) * 2 * fade_keep / 255;
            return std::pair<uint32_t, uint32_t>{static_cast<uint32_t>(std::min(v, 255)) << shift,
                                                 static_cast<uint32_t>(std::clamp(v - 255, 0, 255)) << shift};
        };
        const auto r = part(0), g = part(8), b = part(16);
        base_ink = 0xff000000u | r.first | g.first | b.first;
        over_ink = r.second | g.second | b.second;
    };

    struct SideSpec { float x0, x1; };
    SideSpec sides[3]{};
    int side_count = 0;
    if (has_left) sides[side_count++] = {window.left, stage_l};
    if (has_right) sides[side_count++] = {stage_r, window.right};
    if (has_vert) sides[side_count++] = {stage_l, stage_r};

    constexpr int kCols = 2;
    const int row_quads = band_n - 1;
    struct GridV { float sx, sy, u, v; uint32_t base, over; };
    GridV grid[3][kMaxBands][kCols + 1];
    int over_quads = 0;
    for (int s = 0; s < side_count; ++s) {
        const float x_a = sides[s].x0, x_b = sides[s].x1;
        for (int r = 0; r < band_n; ++r) {
            const float at = band_at[r], v = band_v[r];
            const float at_clamped = std::clamp(at, 0.0f, static_cast<float>(MiniatureLight::kHeight));
            const float sy = stage_t + at * high;
            const float inv_w = 1.0f / (across * light_.width_at(at_clamped));
            for (int c = 0; c <= kCols; ++c) {
                const float sx = x_a + (x_b - x_a) * (static_cast<float>(c) / static_cast<float>(kCols));
                const float x_pre = 128.0f + (sx - centre) * inv_w;
                const float u = std::clamp((left_ - start_ + x_pre) / static_cast<float>(width_), 0.0f, 1.0f);
                uint32_t base_ink = 0, over_ink = 0;
                split_light(light_.sample(x_pre, at_clamped), base_ink, over_ink);
                grid[s][r][c] = {sx, sy, u, v, base_ink, over_ink};
            }
            if (r > 0) {
                for (int c = 0; c < kCols; ++c) {
                    if (grid[s][r - 1][c].over | grid[s][r - 1][c + 1].over | grid[s][r][c + 1].over | grid[s][r][c].over) ++over_quads;
                }
            }
        }
    }

    const int total_base_quads = side_count * kCols * row_quads;
    Vertex* to = graphics_.quads(total_base_quads, land_);
    for (int s = 0; s < side_count; ++s) {
        for (int r = 1; r < band_n; ++r) {
            for (int c = 0; c < kCols; ++c) {
                const GridV &a = grid[s][r - 1][c], &b = grid[s][r - 1][c + 1], &d = grid[s][r][c + 1], &e = grid[s][r][c];
                *to++ = {a.sx, a.sy, a.base, a.u, a.v};
                *to++ = {b.sx, b.sy, b.base, b.u, b.v};
                *to++ = {d.sx, d.sy, d.base, d.u, d.v};
                *to++ = {e.sx, e.sy, e.base, e.u, e.v};
            }
        }
    }

    // Match GPU_TEVSCALE_2 overbright (>1x) only where lamps or bright light push edge light above 127.
    if (over_quads > 0) {
        graphics_.set_blending(true);
        graphics_.set_blend_mode(1);
        Vertex* ov = graphics_.quads(over_quads, land_);
        for (int s = 0; s < side_count; ++s) {
            for (int r = 1; r < band_n; ++r) {
                for (int c = 0; c < kCols; ++c) {
                    const GridV &a = grid[s][r - 1][c], &b = grid[s][r - 1][c + 1], &d = grid[s][r][c + 1], &e = grid[s][r][c];
                    if (!(a.over | b.over | d.over | e.over)) continue;
                    *ov++ = {a.sx, a.sy, 0xff000000u | a.over, a.u, a.v};
                    *ov++ = {b.sx, b.sy, 0xff000000u | b.over, b.u, b.v};
                    *ov++ = {d.sx, d.sy, 0xff000000u | d.over, d.u, d.v};
                    *ov++ = {e.sx, e.sy, 0xff000000u | e.over, e.u, e.v};
                }
            }
        }
    }

    // Match the additive depth haze at the top and bottom 34 room rows seamlessly across the stage edges.
    if (fade_keep > 0 && (has_left || has_right)) {
        const auto haze_ink = [&](int row) -> uint32_t {
            const uint32_t h = haze(std::clamp(row, 0, MiniatureLight::kHeight - 1));
            if (!h) return 0;
            const uint32_t r = ((h & 255u) * static_cast<uint32_t>(fade_keep)) / 255u;
            const uint32_t g = (((h >> 8) & 255u) * static_cast<uint32_t>(fade_keep)) / 255u;
            const uint32_t b = (((h >> 16) & 255u) * static_cast<uint32_t>(fade_keep)) / 255u;
            return (r | g | b) ? (0xff000000u | r | (g << 8) | (b << 16)) : 0;
        };
        constexpr int kStepHaze = 12;
        const int margin_sides = (has_left ? 1 : 0) + (has_right ? 1 : 0);
        constexpr int kHazeRows[] = {0, 12, 24, 190, 202, 214};
        int active_haze = 0;
        for (int r0 : kHazeRows) {
            const int r1 = std::min(MiniatureLight::kHeight - 1, r0 + kStepHaze);
            if (haze_ink(r0) || haze_ink(r1)) ++active_haze;
        }
        if (active_haze > 0) {
            graphics_.set_blending(true);
            graphics_.set_blend_mode(1);
            const auto plain = graphics_.plain();
            Vertex* hz = graphics_.quads(active_haze * margin_sides, plain.texture);
            for (int s = 0; s < side_count; ++s) {
                if (sides[s].x0 == stage_l && sides[s].x1 == stage_r) continue;
                for (int r0 : kHazeRows) {
                    const int r1 = std::min(MiniatureLight::kHeight, r0 + kStepHaze);
                    const uint32_t c0 = haze_ink(r0), c1 = haze_ink(std::min(MiniatureLight::kHeight - 1, r1));
                    if (!c0 && !c1) continue;
                    const float y0 = stage_t + static_cast<float>(r0) * high;
                    const float y1 = stage_t + static_cast<float>(r1) * high;
                    const uint32_t k0 = c0 ? c0 : 0xff000000u, k1 = c1 ? c1 : 0xff000000u;
                    *hz++ = {sides[s].x0, y0, k0, plain.u, plain.v};
                    *hz++ = {sides[s].x1, y0, k0, plain.u, plain.v};
                    *hz++ = {sides[s].x1, y1, k1, plain.u, plain.v};
                    *hz++ = {sides[s].x0, y1, k1, plain.u, plain.v};
                }
            }
        }
    }

    // Carry any edge-crossing lamp halos across the stage boundary so flames near the wall never clip sharply.
    if (fade_keep > 0 && count_ > 0 && (has_left || has_right)) {
        bool started_glows = false;
        for (size_t i = 0; i < count_; ++i) {
            const Glow& glow = glows_[i];
            const float gx = 128.0f + (glow.x - 128.0f) * light_.width_at(glow.y);
            if (gx - glow.radius >= 0.0f && gx + glow.radius <= static_cast<float>(MiniatureLight::kWidth)) continue;
            if (!started_glows) {
                graphics_.set_blending(true);
                graphics_.set_blend_mode(1);
                started_glows = true;
            }
            const uint32_t ink = fade_keep == 255 ? glow.ink : lit(glow.ink, fade_keep);
            const float sx = stage_l + gx * across, sy = stage_t + glow.y * high;
            const float sw = glow.radius * 2.0f * across, sh = glow.radius * 2.0f * high;
            spot(sx, sy, sw, sh, ink);
        }
    }

    graphics_.set_settings(saved);
    return true;
}

}  // namespace beyond
#endif
