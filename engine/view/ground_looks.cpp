#include "view/ground_looks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "view/cells.h"
#include "view/ground_form.h"
#include "view/ground_pieces.h"
#include "view/ground_rain.h"
#include "view/ground_soft.h"

namespace beyond {

namespace {

using Style = GroundStyle;

// Moss, slime or dust comes in patches: there it is thick, and beside them there is none. From 0 to 1.
float cover_at(const GroundPlace& here, const Style::Cover& cover) {
    return cover.often < -2 ? 0 : soft_step(0, 0.7f, cover.often + cover.patchy * here.blotch + cover.edges * here.dirt() + 0.12f * here.wide - 0.45f * here.walked);
}
Paint cover_tone(const GroundPlace& here, const Style::Cover& cover) { return mixed(cover.dark, cover.light, 0.45f + 0.45f * here.rough + 0.25f * here.fine); }

// Water comes through the floor of a cellar in some places and stays along its walls. From 0 to 1.
float damp_at(const GroundPlace& here, const Style& style) {
    return style.damp > 0 ? style.damp * soft_step(-0.10f, 0.65f, 0.75f * here.warp + 0.45f * here.dirt() + 0.10f * here.wide) : 0;
}

// Where there is much of it, it fills the joints first, then what lies low, and in a few places it stands over the stones: a puddle. What is wet is
// darker, but water shows what little light there is: a black one would be a hole in the floor. A line around it would look like a crack.
void flood(const GroundPlace& here, const Style& style, GroundTexel& texel) {
    constexpr Paint kDeep = 0x344452;
    if (style.pools <= 0) return;
    // What runs along a wall stays between the stones.
    const float runs = style.trickle * bell((here.near - 7 - 2.5f * here.warp) * (1 / 3.5f)) * soft_step(-0.35f, 0.15f, here.blotch);
    const float level = -1.05f + std::max(1.80f * soft_step(0, 0.55f, here.hollow + 0.15f * here.dirt() - 0.6f * (1 - style.pools)), 1.05f * std::min(runs * 1.6f, 1.0f));
    // Round stones stick out of it. Flat ones are not equally high, but no edge of the water goes from one to the next in steps.
    const float deep = level - std::min((style.shape.dome > 0.2f ? 1.0f : 0.35f) * texel.high, texel.high + 0.35f);
    if (deep <= 0) return;
    const float much = soft_step(0, 0.22f, deep), pool = soft_step(-0.30f, 0.05f, level);
    // The stones below are seen by their joints. What has a glaze does not soak it up, and stays nearly as light.
    const float soaks = 1 - 0.62f * soft_step(0.45f, 0.85f, style.gloss);
    texel.darken(1 - much * soaks * std::min(0.16f + 0.14f * deep, 0.28f));
    texel.cover(mixed(style.tint.colour, kDeep, 0.5f), (0.24f + 0.22f * pool) * much * soaks);
    texel.high = level;
    texel.gloss += (0.96f - texel.gloss) * much;
    texel.metal *= 1 - much;
}

// How far a place stands out or lies deep that is so bright in the drawing. Feet and time take it away.
float left_of(float mark, float worn, const GroundPlace& here) { return (mark * 2 - 1) * (0.5f + 0.5f * worn) * (1 - 0.45f * here.walked); }

// Marble: light clouds lie slantwise in each slab, another way in each. Thin veins would look like cracks.
float cloud_at(const Slab& slab, float across, float down, float wide, float rough) {
    const float lean = slab.grit_x & 1 ? 1.0f : -1.0f, own = static_cast<float>(slab.grit_y) / 256;
    const float at = (0.55f * lean * across + 0.83f * down) * (1 / 13.0f) + 0.30f * wide + 0.06f * rough + own;
    return bell((at - std::round(at)) * (1 / 0.30f)) * (0.75f + 0.25f * rough);
}

// How far inside of its frame a place on a tile lies, or below 0 how far on it: `across` and `down` from the middle.
float inside_frame(float across, float down, const Slab& slab, float edge, const Style::Shape& shape) {
    const float beside = slab.wide - across - shape.frame, below = slab.tall - down - shape.frame;
    float in = edge - shape.frame;
    if (shape.notched) {
        constexpr float kSquare = 1.15f;
        in = std::min({in, std::max(beside, below) - kSquare, std::max(across - kSquare, below - kSquare), std::max(down - kSquare, beside - kSquare)});
    }
    if (shape.cornered) {
        // Down from the frame, and then slantwise to its side. Of thin ones only the middle counts.
        constexpr float kFrom = 2.5f, kBend = 4.4f;
        const float thick = shape.thin > 0 ? 0 : 0.5f;
        if (shape.thin > 0) in = std::fabs(edge - 0.5f * shape.frame);
        const float upright = std::hypot(across - kFrom, std::max(kBend - down, 0.0f)), slanted = std::max(std::fabs(0.56f * (across - kFrom) + 0.83f * (down - kBend)), kFrom - across);
        in = std::min({in, upright - thick, slanted - thick});
    }
    return in;
}

}  // namespace

// How near the fire below comes to the surface beside lava. From 0 to 1. Nowhere else: a joint that glows would look like a place for a bomb.
static float heat_at(const GroundPlace& here) { return here.fire < -30 ? 0 : soft_step(-21, -8, here.fire + 4 * here.warp); }

GroundLooks::GroundLooks(const GroundPlan& ground, const Grit& grit, int fine) : ground_(ground), grit_(grit), fine_(fine), beside_(nullptr), weights_() {
    // Of a bell around the texel, the share that lies in each of these pixels
    constexpr float kWide = 0.4f * 1.4142f;
    for (int i = 0; i < std::min(fine, 4); i++) {
        const float at = (static_cast<float>(i) + 0.5f) / static_cast<float>(fine) - 0.5f;
        weights_[i][0] = 0.5f - 0.5f * std::erf((0.5f + at) / kWide);
        weights_[i][2] = 0.5f - 0.5f * std::erf((0.5f - at) / kWide);
        weights_[i][1] = 1 - weights_[i][0] - weights_[i][2];
    }
    beside_ = &style_of(ground.kinds[Style::kClay].is_there ? Style::kClay : Style::kGarden);
    for (const GroundPlan::Stone& stone : ground.stones) beside_ = stone.covered ? &style_of(stone.ground) : beside_;
    read_.resize(static_cast<size_t>(ground.height()));
    marks_.resize(ground.grounds.size());
    inner_.resize(ground.grounds.size());
}

GroundTexel GroundLooks::shade(const GroundPlace& here, float edge, const Slab* slab, uint8_t ground) const {
    const Style& style = style_of(ground);
    GroundTexel texel;
    if (style.laying.traced) {
        // A joint is the darkest that is drawn, and a stone lighter than half of what lies between that and the middle.
        constexpr float kJoint = 0.145f;
        const float in = mark_at(here) * (1 / kJoint) - 1;
        edge = !slab ? std::min(edge, in) : in < 1 ? in : std::max(edge, 1.0f);
    }
    switch (style.sort) {
        case Style::kStones: case Style::kWood: case Style::kSand: case Style::kSoil: case Style::kPath: {
            // A stone at the edge of a pavement lies whole, over whatever is beside it. A texel on its outline shows something of both.
            const float kHalf = 0.64f / static_cast<float>(fine_);
            const float much = !slab ? 0 : style.laying.seamless ? 1 : std::clamp(0.5f + edge / (2 * kHalf), 0.0f, 1.0f), out = std::min(edge, 0.0f);
            const bool has_joints = style.sort == Style::kStones || style.sort == Style::kWood, has_earth = style.outdoors || (&style == beside_ && here.path > -4);
            if (much < 1) texel = has_earth ? shade_earth(here, out) : style.sort == Style::kSand ? shade_sand(here) : has_joints ? shade_joint(here, out, style) : shade_path(here, style);
            if (much < 1 && !has_earth && style.sort == Style::kPath) carve(here, style, 0.9f, texel);
            if (much > 0) texel.mix(shade_stone(here, std::max(edge, 0.0f), *slab), much);
            if (slab && style.sort == Style::kSand) {
                // Whoever has laid a stone there keeps it free, but for its edges. The sun has bleached it, and sand has gathered around it.
                const bool is_kept = slab->ground == Style::kSteps || slab->ground == Style::kDoorstep;
                if (is_kept) {
                    const float looks_out = soft_step(-0.1f, 0.4f, slab->lift + 0.95f - drift_at(here));
                    texel.high += 0.32f * much;
                    texel.darken(much > 0 ? 1 + 0.26f * much : 1 - 0.26f * looks_out * soft_step(-1.7f, 0, edge));
                }
                if (much > 0) blow_sand(here, texel, is_kept ? 0.95f * soft_step(-0.6f, 1.6f, edge) : 0.0f);
            }
            break;
        }
        case Style::kCloth: case Style::kHem:
            texel = shade_cloth(here, grit_, style, style.sort == Style::kHem ? mark_at(here) : 0);
            if (!ground_.drips.empty()) lay_rain(rain_at(here, ground_.drips), true, texel);
            return texel;
        case Style::kKerb: {
            float votes[kKerbPieces] = {};
            weigh(here, votes);
            texel = shade_kerb(here, ground - Style::kKerbs, ground_.lower, votes);
            break;
        }
        case Style::kTeeth: return shade_teeth(here);
        case Style::kPiece: return shade_piece(here, ground);
        default: return texel;
    }
    if (style.verge > 0) add_verge(here, style.verge, texel);
    // Of a border three quarters stay free, and of tiles most. On grey ones it is only dust, or they would have yellow veins.
    if (style.sandy) blow_sand(here, texel, style.sort == Style::kKerb ? 0.75f : 0.40f, style.sort == Style::kKerb ? 0.35f : 0.80f);
    flood(here, style, texel);
    if (!ground_.drips.empty()) lay_rain(rain_at(here, ground_.drips), style.sort == Style::kKerb, texel);  // between a wall and a carpet a border would only be a line that shines
    // It is darker right beside a carpet.
    if (here.cloth > -1.5f) texel.darken(1 - 0.36f * soft_step(-1.5f, 0, here.cloth));
    if (here.cloth > -kTassel) {
        for (const int side : {-1, 1}) {
            const Style& beside = style_of(ground_.ground(here.column, here.row + side * (static_cast<int>(kTassel) + 1)));
            if (beside.weave.fringe) add_fringe(here, beside, texel);
        }
    }
    return texel;
}

// --- Stones and boards -----------------------------------------------------------------------------------------------

GroundTexel GroundLooks::shade_stone(const GroundPlace& here, float edge, const Slab& slab) const {
    const Style& style = style_of(slab.ground);
    const Style::Shape& shape = style.shape;
    const Style::Tint& tint = style.tint;
    const bool is_wood = style.sort == Style::kWood, is_seamless = style.laying.seamless;
    const float mark = shape.carved != 0 ? mark_at(here) : 0;
    // Those of one piece have no edge, and what creeps out of joints elsewhere sits in the furrows here.
    const float crept = is_seamless ? 0.8f + 4 * mark : edge;
    constexpr float kInside = 9;
    if (is_seamless) edge = kInside;
    // The fibres of a board run along it.
    const int grit_x = (is_wood ? here.x / 6 : here.x) + slab.grit_x, grit_y = (is_wood ? here.y * 2 : here.y) + slab.grit_y;
    const float wide = *grit_.row(Grit::kWide, grit_x, grit_y), rough = *grit_.row(Grit::kRough, grit_x, grit_y);
    const float across = here.at_x - slab.x, down = here.at_y - slab.y;
    const float bevel = shape.bevel * (1 + 0.45f * here.walked) * (1 + 0.35f * wide);
    // A small one is all edge, and would shine out among the others.
    const float broad = slab.broad, worn = 1 - 0.5f * here.walked;
    GroundTexel texel;
    texel.high = slab.lift + across * slab.tilt_across + down * slab.tilt_down + shape.dome * broad * std::max(1 - square(across) * slab.falls_across - square(down) * slab.falls_down, 0.0f) +
        shape.rough * (0.7f * wide + 0.3f * rough) * (1 - 0.4f * here.walked);
    if (shape.fold > 0) texel.high -= shape.fold * std::fabs(slab.ridge.at(here.at_x, here.at_y));
    float bright = 1 + tint.grain * (0.045f * wide + 0.035f * rough + 0.025f * here.fine + 0.04f * here.blotch);
    if (edge < 1.3f * bevel) {
        const float in = edge / bevel;
        texel.high -= shape.deep * square(1 - std::min(in, 1.0f));
        bright += tint.rim * broad * worn * bell((in - 0.55f) * (1 / 0.75f));
    }
    if (edge < 0.45f) bright *= 1 - tint.shade * worn * (1 - edge * (1 / 0.45f));
    const float feet = style.open > 0 ? std::max(here.walked, style.open * soft_step(3, 16, here.near)) : here.walked;
    texel.gloss = style.gloss + style.polish * feet + (is_wood ? 0.04f : 0.10f) * wide * (1 - style.gloss);
    Paint colour = slab.colour;
    if (is_wood) {
        bright += 0.07f * wide + 0.05f * rough;
        // Two nails at each end
        const float end = std::min(here.at_x - slab.left, slab.right - here.at_x) - 1.8f, side = std::fabs(down) - 1.9f, nail = std::sqrt(end * end + side * side);
        if (nail < 0.62f) {
            const float much = 1 - soft_step(0.36f, 0.62f, nail);
            texel.high -= 0.12f * much;
            texel.metal = 0.7f * much;
            colour = mixed(colour, 0x35302c, 0.8f * much);
        }
    }
    if (shape.frame > 0) {
        // It stands out a little, and a groove runs along it.
        const float in = shape.notched || shape.cornered ? inside_frame(std::fabs(across), std::fabs(down), slab, edge, shape) : edge - shape.frame;
        if (shape.thin > 0) {
            bright *= 1 + tint.band * bell(in / shape.thin);  // laid in, and flush
        } else {
            const float out = 1 - soft_step(-0.25f, 0.25f, in), groove = bell((in - 0.35f) * 2);
            bright *= (1 + tint.band * out) * (1 - 0.14f * groove);
            texel.high += 0.10f * out - 0.08f * groove;
        }
    }
    if (shape.ring > 0 && slab.is_dark) {
        colour = mixed(colour, slab.strip, 1 - soft_step(0.25f, 0.70f, std::fabs(edge - shape.ring)));
    }
    float dull = style.open > 0 ? 0.5f - 0.5f * soft_step(0.05f, 0.45f, edge) : 0;  // Else every joint would be a bright line below a lamp.
    if (slab.is_cracked) {
        // From the edge to a third of it, a little bent, and no darker than a joint. One like a star would be a place for a bomb.
        const float along = across * -slab.ridge.down + down * slab.ridge.across, off = std::fabs(slab.ridge.at(here.at_x, here.at_y) + 0.35f * wide + 0.12f * rough);
        const float much = (1 - soft_step(0.10f, 0.32f, off)) * soft_step(0.5f, 1.6f, along);
        bright *= 1 - 0.5f * tint.shade * much;
        dull = std::max(dull, 0.5f * much);
    }
    if (shape.disc > 0) {
        // Light falls on its rim from above, and each corner of the stone has a notch.
        const float off = std::sqrt(square(across) + square(down)) + 0.3f * wide - shape.disc;
        const float notch = bell((slab.wide - std::fabs(across) + slab.tall - std::fabs(down) - 2.9f) * (1 / 0.75f));
        texel.high += 0.22f * (1 - soft_step(-0.5f, 0.5f, off)) - 0.20f * notch;
        bright *= (1 - 0.42f * bell(off * (1 / 0.85f)) * std::clamp(down * (1 / shape.disc), -0.65f, 1.0f)) * (1 - 0.40f * notch);
    }
    if (tint.clouds > 0) colour = mixed(colour, mixed(colour, 0xa9a4ac, 0.6f), tint.clouds * cloud_at(slab, across, down, wide, rough));
    if (shape.carved != 0) {
        const float much = left_of(mark, slab.worn, here);
        texel.high += shape.carved * much;
        bright *= 1 + tint.line * much;
    }
    const float dirt = here.dirt();
    const float edges = tint.reach > 20 ? soft_step(0, 1, 1 - here.near / tint.reach) * (1 - 0.6f * here.walked) : dirt;
    bright *= (1 - tint.edges * edges * (1 + 0.5f * rough)) * (1 + tint.trodden * here.walked);
    texel.gloss *= (1 - 0.55f * dirt) * (1 - dull);
    if (style.damp > 0) {
        const float damp = damp_at(here, style);
        bright *= 1 - 0.20f * damp;
        texel.gloss += (std::max(0.66f, texel.gloss) - texel.gloss) * damp;
    }
    texel.paint(colour, bright);
    if (edge < 1.8f) {
        const float warm = 0.45f * heat_at(here) * square(1 - edge * (1 / 1.8f));
        texel.cover(0xb23a18, warm);
        texel.glow = 0.30f * warm;
    }
    // It creeps over the edges of stones.
    const Style::Cover& cover = style.cover;
    const float patch = cover_at(here, cover);
    if (patch <= 0) return texel;
    const float over = patch * (1.3f + 0.9f * wide + 0.7f * rough) - 0.35f - crept * cover.creep;
    if (over <= 0) return texel;
    const float much = soft_step(0, cover.soft, over);
    texel.cover(cover_tone(here, cover), much);
    texel.high += (cover.high + 0.4f * cover.high * here.rough) * much;
    texel.gloss += (cover.gloss - texel.gloss) * much;
    return texel;
}

GroundTexel GroundLooks::shade_joint(const GroundPlace& here, float edge, const Style& style) const {
    const Style::Joint& joint = style.joint;
    GroundTexel texel;
    // It is darkest right beside a stone. A floor of large slabs is calm: its joints are only a little darker than itself.
    const float shade = style.tint.shade * (1 - 0.6f * here.walked);
    const float out = std::max(-edge, 0.0f), dark = 1 - shade + shade * std::min(out * (1 / 1.1f), 1.0f), dirt = here.dirt();
    if (joint.full || joint.metal > 0) {
        // Where one walks they are full of dust.
        const float dust = joint.full ? 1.0f : 0.0f;
        texel.high = joint.high * (1 - 0.65f * dust * here.walked) + joint.rough * here.rough + 0.10f * dust * dirt;
        texel.gloss = joint.metal > 0 ? 0.80f - 0.3f * dirt : joint.gloss;
        texel.metal = joint.metal;
        texel.paint(mixed(joint.dark, joint.light, 0.40f + 0.30f * here.rough + dust * (0.15f * dirt + 1.10f * here.walked)), dark);
        return texel;
    }
    const float moss = cover_at(here, style.cover), rise = std::min(out * (1 / 2.2f), 1.0f);
    // Where one walks earth and dust have been trodden into them.
    texel.high = joint.high * (1 - 0.55f * here.walked) + 0.24f * rise * (1 - here.walked) + style.cover.high * moss + joint.rough * here.rough * (1 - 0.5f * here.walked) + 0.07f * here.fine;
    texel.gloss = std::max(0.70f * (1 - moss) * damp_at(here, style), 0.03f) + style.cover.gloss * moss;
    texel.paint(mixed(mixed(joint.dark, joint.light, 0.5f + 0.40f * here.rough + 0.35f * here.fine + 0.75f * here.walked), cover_tone(here, style.cover), moss), dark);
    const float hot = heat_at(here) * soft_step(0.26f, 0.85f, out + 0.10f * here.rough);
    // In the middle of a wide one it has a crust.
    const float crust = 1 - 0.7f * soft_step(1.1f, 2.4f, out);
    texel.cover(mixed(0x96260e, 0xe2622a, hot * crust), std::min(1.6f * hot, 1.0f) * crust);
    texel.glow = 0.8f * hot * crust;
    return texel;
}

// What the drawing shows in earth without a joint: low stones that look out of it
void GroundLooks::carve(const GroundPlace& here, const Style& style, float worn, GroundTexel& texel) const {
    if (style.shape.carved == 0) return;
    const float much = left_of(mark_at(here), worn, here);
    texel.high += style.shape.carved * much;
    texel.darken(1 + style.tint.line * much);
}

// Outdoors: that of a garden, a path that people and wheels have trodden into it, and what lies between the stones of a pavement. Their edges are
// no lines but places where both are mixed. In a cave the path ends in clay, and in a mine in the joints of the rock.
GroundTexel GroundLooks::shade_earth(const GroundPlace& here, float edge) const {
    constexpr float kReach = 1.6f;
    constexpr Paint kDark = 0x6a6055, kLight = 0x8f8576;
    const Style& pavement = style_of(Style::kPavement);
    const float uneven = 1.1f * here.wide + 0.6f * here.rough, in = here.path + uneven, on = here.paved + 1.4f * here.wide - 0.8f * here.rough;
    if (on >= kReach) return shade_joint(here, edge, pavement);
    GroundTexel texel;
    if (in < kReach) texel = beside_->outdoors ? shade_soil(here, *beside_) : beside_->sort == Style::kStones ? shade_joint(here, edge, *beside_) : shade_path(here, *beside_);
    if (in > -kReach) texel.mix(shade_path(here, style_of(Style::kTrodden)), in >= kReach ? 1 : soft_step(-kReach, kReach, in));
    add_pebbles(here, 0.012f + soft_step(-14, 5, here.path) * (0.03f + 0.07f * std::max(here.blotch, 0.0f)), kDark, kLight, texel);
    if (on > -kReach) texel.mix(shade_joint(here, edge, pavement), soft_step(-kReach, kReach, on));
    // Around a stone that lies alone it is pressed down and damp.
    const float beside = soft_step(-1.6f, 0, edge) * (1 - soft_step(-kReach, kReach, on)) * (beside_->outdoors ? 1 : soft_step(-kReach, kReach, in));
    texel.high -= 0.22f * beside;
    texel.darken(1 - 0.34f * beside);
    return texel;
}

// Where a roof ends over nothing: a row of light round stones, one for each of the scales that hang there. So one sees from afar where one falls.
void GroundLooks::add_verge(const GroundPlace& here, float wide, GroundTexel& texel) const {
    constexpr Paint kStone = 0x92929c, kJoint = 0x141418;
    const int column = here.column / kTile, row = here.row / kTile;
    const float x = here.at_x - static_cast<float>(column * kTile), y = here.at_y - static_cast<float>(row * kTile);
    float drop = kTile, along = 0;
    const auto beside = [&](int right, int down, float far, float at) {
        if (far < drop && ground_.drops_at(column + right, row + down)) drop = far, along = at;
    };
    beside(-1, 0, x, y), beside(1, 0, kTile - x, y), beside(0, -1, y, x), beside(0, 1, kTile - y, x);
    if (drop >= wide) return;
    constexpr float kRound = 0.9f, kGap = 0.22f, kHalf = kTile / 2.0f;
    const float half = (wide - 0.2f) / 2, off_x = std::max(std::fabs(along - kHalf) - (kHalf - kGap - kRound), 0.0f), off_y = std::max(std::fabs(drop - half) - (half - kRound), 0.0f);
    const float in = kRound - std::hypot(off_x, off_y) + 0.20f * here.rough + 0.15f * here.wide;
    texel.darken(1 - 0.55f * soft_step(-0.7f, 0, in));
    const float much = soft_step(-0.15f, 0.15f, in);
    if (much <= 0) return;
    GroundTexel stone;
    stone.high = 0.55f - 0.60f * square(1 - std::min(in / kRound, 1.0f)) + 0.05f * here.rough;
    stone.gloss = 0.42f;
    stone.paint(mixed(kJoint, kStone, 0.55f + 0.45f * soft_step(0, 0.7f, in)), 1 + 0.16f * here.wide + 0.10f * here.rough + 0.08f * here.fine);
    texel.mix(stone, much);
}

// --- Spikes ----------------------------------------------------------------------------------------------------------

// The bed of them: a thin frame, and in it a plate that lies deep and is darker than any floor, so that one sees the points from far away. The blades
// stand on it as bodies (relief_builder.h), each in a round foot, and right above that is the pixel with the colour of their steel.
GroundTexel GroundLooks::shade_teeth(const GroundPlace& here) const {
    constexpr float kFrame = 1.0f, kFootWide = 1.7f, kFootDeep = 1.2f;
    constexpr Paint kSteel = 0xe8e8e8, kFoot = 0x4c4e56, kPlate = 0x0b0b0f, kIron = 0x46444b;
    GroundTexel texel;
    const float x = here.at_x - kTile * std::floor(here.at_x / kTile), y = here.at_y - kTile * std::floor(here.at_y / kTile);
    const float deep = soft_step(kFrame, 2.6f, here.teeth);
    texel.high = -0.30f - 0.55f * deep + 0.04f * here.wide;
    texel.gloss = 0.10f;
    texel.paint(kPlate, 1 + 0.30f * here.wide + 0.20f * here.rough);
    for (const GroundForm::Blade& blade : GroundForm::kBlades) {
        if (static_cast<int>(x) == static_cast<int>(blade.across) && static_cast<int>(y) == blade.row()) {
            texel.paint(kSteel, 1);
            return texel;
        }
        const float across = (x - blade.across) / kFootWide, down = (y - blade.down) / kFootDeep, off = std::sqrt(square(across) + square(down));
        if (off >= 1) continue;
        // Rounded, with the light on its left side
        const float round = 1 - square(1 - std::min((1 - off) / 0.45f, 1.0f));
        texel.high += 0.40f * round;
        texel.gloss = 0.55f;
        texel.metal = 0.4f;
        texel.paint(kFoot, (0.35f + 0.65f * round) * (0.85f - 0.40f * across + 0.10f * here.fine));
        return texel;
    }
    if (here.teeth < kFrame) {
        const float in = std::min(here.teeth, kFrame - here.teeth) / 0.4f;
        texel.high = 0.12f - 0.18f * square(1 - std::clamp(in, 0.0f, 1.0f)) + 0.03f * here.rough;
        texel.gloss = 0.40f;
        texel.metal = 0.5f;
        texel.paint(kIron, 1 + 0.10f * here.rough + 0.06f * here.fine);
    }
    return texel;
}

// --- What the drawing shows ------------------------------------------------------------------------------------------

void GroundLooks::read(int top, int bottom) {
    const int width = ground_.width(), height = ground_.height();
    for (int y = std::max(top - 1, 0); y < std::min(bottom + 1, height); y++) {
        if (std::exchange(read_[static_cast<size_t>(y)], uint8_t{1})) continue;
        const size_t line = static_cast<size_t>(y * width);
        for (size_t at = line; at < line + static_cast<size_t>(width);) {
            const uint8_t ground = ground_.grounds[at];
            const GroundPlan::Kind& kind = ground_.kinds[ground];
            const float each = 255.0f / static_cast<float>(std::max(kind.brightest - kind.darkest, 1));
            // Many of the same kind lie side by side.
            for (; at < line + static_cast<size_t>(width) && ground_.grounds[at] == ground; at++) {
                if (ground >= Style::kKerbs) marks_[at] = kerb_piece(ground - Style::kKerbs, ground_.drawn[at]);
                else if (ground != Style::kNothing) marks_[at] = static_cast<uint8_t>(std::clamp(static_cast<float>(GroundPlan::bright_of(ground_.drawn[at]) - kind.darkest) * each, 0.0f, 255.0f));
            }
        }
    }
    for (int y = std::max(top, 1); y < std::min(bottom, height - 1); y++) {
        const uint8_t* const own = &ground_.grounds[static_cast<size_t>(y * width)];
        uint8_t* const inner = &inner_[static_cast<size_t>(y * width)];
        for (int x = 1; x + 1 < width; x++) {
            int other = 0;
            for (const uint8_t* const row : {own - width, own, own + width}) other |= (row[x - 1] ^ own[x]) | (row[x] ^ own[x]) | (row[x + 1] ^ own[x]);
            inner[x] = !other;
        }
    }
}

void GroundLooks::weigh(const GroundPlace& here, float (&votes)[kKerbPieces]) const {
    const float *const across = weights_[here.right], *const down = weights_[here.below];
    const int column = here.column, row = here.row, own = ground_.ground(column, row);
    for (int i = 0; i < 9; i++) {
        int x = std::clamp(column + i % 3 - 1, 0, ground_.width() - 1), y = std::clamp(row + i / 3 - 1, 0, ground_.height() - 1);
        if (ground_.ground(x, y) != own) x = column, y = row;
        votes[marks_[static_cast<size_t>(y * ground_.width() + x)]] += across[i % 3] * down[i / 3];
    }
}

float GroundLooks::mark_at(const GroundPlace& here) const {
    const float *const across = weights_[here.right], *const down = weights_[here.below];
    const int column = here.column, row = here.row, own = ground_.ground(column, row), width = ground_.width();
    const size_t at = static_cast<size_t>(row * width + column);
    if (inner_[at]) {
        const auto line = [&](const uint8_t* marks) { return across[0] * static_cast<float>(marks[-1]) + across[1] * static_cast<float>(marks[0]) + across[2] * static_cast<float>(marks[1]); };
        const uint8_t* const marks = &marks_[at];
        return (down[0] * line(marks - width) + down[1] * line(marks) + down[2] * line(marks + width)) * (1 / 255.0f);
    }
    float sum = 0;
    for (int i = 0; i < 9; i++) {
        int x = std::clamp(column + i % 3 - 1, 0, width - 1), y = std::clamp(row + i / 3 - 1, 0, ground_.height() - 1);
        if (ground_.ground(x, y) != own) x = column, y = row;
        sum += static_cast<float>(marks_[static_cast<size_t>(y * width + x)]) * across[i % 3] * down[i / 3];
    }
    return sum / 255;
}

}  // namespace beyond
