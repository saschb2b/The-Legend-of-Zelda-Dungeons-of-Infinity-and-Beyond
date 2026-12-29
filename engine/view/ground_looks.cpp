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

float swell_at(const GroundPlace& here, const Style::Shape& shape) { return shape.swells * (0.6f * here.blotch + 0.4f * here.warp); }

// Water comes through the floor of a cellar in some places and stays along its walls. From 0 to 1.
float damp_at(const GroundPlace& here, const Style& style) {
    return style.damp > 0 ? style.damp * soft_step(-0.10f, 0.65f, 0.75f * here.warp + 0.45f * here.dirt() + 0.10f * here.wide) : 0;
}

// Where there is much of it, it fills the joints first, then what lies low, and in a few places it stands over the stones: a puddle. What is wet is
// darker, but water shows what little light there is: a black one would be a hole in the floor. A line around it would look like a crack.
void flood(const GroundPlace& here, const Style& style, float on_stone, GroundTexel& texel) {
    constexpr Paint kDeep = 0x344452;
    if (style.pools <= 0) return;
    // What runs along a wall stays between the stones.
    const float runs = style.trickle > 0 ? style.trickle * bell((here.near - 7 - 2.5f * here.warp) * (1 / 3.5f)) * soft_step(-0.35f, 0.15f, here.blotch) : 0;
    const float stands = here.hollow + 0.15f * here.dirt() - 0.6f * (1 - style.pools);
    if (stands <= 0 && runs <= 0) return;
    // Between tiles with a glaze it stays in the joints, below their edges, however low one of them lies. All that stood over them would have a shore.
    const float glaze = soft_step(0.45f, 0.85f, style.gloss);
    const float level = std::min(-1.05f + std::max(1.80f * soft_step(0, 0.55f, stands), 1.05f * std::min(runs * 1.6f, 1.0f)), 0.75f - 0.80f * glaze);
    // Round stones stick out of it. Flat ones are not equally high, but no edge of the water goes from one to the next in steps. It lies on long waves as it
    // does on flat ground: where they rise it would end in a line.
    const float wave = swell_at(here, style.shape), high = texel.high - wave, deep = level - std::min((style.shape.dome > 0.2f ? 1.0f : 0.35f) * high, high + 0.35f) - glaze * on_stone;
    if (deep <= 0) return;
    const float much = soft_step(0, 0.22f, deep), pool = soft_step(-0.30f, 0.05f, level);
    // The stones below are seen by their joints. What has a glaze does not soak it up, and stays nearly as light.
    const float soaks = 1 - 0.80f * glaze;
    texel.darken(1 - much * soaks * std::min(0.16f + 0.14f * deep, 0.28f));
    texel.cover(mixed(style.tint.colour, kDeep, 0.5f), (0.24f + 0.22f * pool) * much * soaks);
    texel.high += (level + wave - texel.high) * soft_step(0, 0.55f, deep);  // It creeps up what stands out: a step there would be a dark line around it.
    texel.gloss += (0.96f - texel.gloss) * much, texel.ridge *= 1 - much;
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

// Rock breaks into faces. On each splinter three of them meet, and every one leans another way.
struct Face {
    float high = 0;  // pixels, below 0 anywhere but where they meet
    float lit = 0;   // from -1 to 1: how much it turns to the upper left, from where light falls in the drawing
    float edge = 9;  // about so far from the next one
};
Face face_at(const Slab& slab, float across, float down) {
    constexpr int kWays = 16;
    constexpr float kEast[kWays] = {1, 0.924f, 0.707f, 0.383f, 0, -0.383f, -0.707f, -0.924f, -1, -0.924f, -0.707f, -0.383f, 0, 0.383f, 0.707f, 0.924f};
    // They meet somewhere around its middle, so that all three are seen.
    constexpr float kAside = 0.32f;
    across -= kAside * slab.wide * (static_cast<float>(slab.grit_y & 63) * (1 / 31.5f) - 1), down -= kAside * slab.tall * (static_cast<float>(slab.grit_y >> 2 & 63) * (1 / 31.5f) - 1);
    Face face{9, 0, 9};
    for (int i = 0; i < 3; i++) {
        const int way = (slab.grit_x >> 4) + 5 * i + (slab.grit_x >> i & 1);
        const float east = kEast[way % kWays], south = kEast[(way + 12) % kWays], high = -(across * east + down * south) * (0.7f + 0.2f * static_cast<float>(slab.grit_x >> (i + 1) & 3));
        face.edge = std::min(face.edge, std::fabs(high - face.high));
        if (high >= face.high) continue;
        face.high = high, face.lit = -0.7071f * (east + south);
    }
    return face;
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

GroundLooks::GroundLooks(const GroundPlan& ground, const Grit& grit, int fine) : ground_(ground), grit_(grit), fine_(fine), calm_(fine > 2 ? 1 : 0.5f), beside_(nullptr), weights_(), traces_(ground) {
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
    if (const GroundPlan::Kind& woven = ground.kinds[Style::kWoven]; woven.is_there) carving_ = std::make_unique<GroundCarving>(ground, style_of(Style::kWoven), woven.phase, fine);
    if (ground.kinds[Style::kSewers].is_there || ground.kinds[Style::kDrains].is_there) silt_ = std::make_unique<GroundSilt>();
    if (ground.kinds[Style::kWoodenKerb].is_there) border_ = std::make_unique<BorderBoards>(ground);
    for (int kind = 0; kind < Style::kKinds; kind++) {
        if (ground.kinds[static_cast<size_t>(kind)].is_there && !dusty_ && style_of(kind).dust.any()) dusty_ = &style_of(kind);
    }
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
    float on_stone = 0;  // so much of the texel lies on one
    switch (style.sort) {
        case Style::kStones: case Style::kWood: case Style::kSand: case Style::kSoil: case Style::kPath: {
            // A stone at the edge of a pavement lies whole, over whatever is beside it. A texel on its outline shows something of both.
            const float kHalf = 0.64f / static_cast<float>(fine_);
            const float much = !slab ? 0 : style.laying.seamless ? 1 : std::clamp(0.5f + edge / (2 * kHalf), 0.0f, 1.0f), out = std::min(edge, 0.0f);
            on_stone = much;
            const bool has_joints = style.sort == Style::kStones || style.sort == Style::kWood, has_earth = style.outdoors || (&style == beside_ && here.path > -4);
            if (much < 1) texel = has_earth ? shade_earth(here, out) : style.sort == Style::kSand ? shade_sand(here) : has_joints ? shade_joint(here, out, style) : shade_path(here, style);
            if (much < 1 && !has_earth && style.sort == Style::kPath) carve(here, style, 0.9f, texel);
            if (much > 0) texel.mix(shade_stone(here, std::max(edge, 0.0f), *slab), much);
            if (much > 0 && slab->sunk > 0 && style_of(slab->ground).outdoors) {
                // Earth covers the low side first. Its grains break up the line across a tilted stone.
                const float fall = (here.at_x - slab->x) * slab->tilt_across + (here.at_y - slab->y) * slab->tilt_down;
                const float over = slab->sunk - 0.76f - fall + 0.22f * here.wide + 0.12f * here.rough - 0.08f * edge;
                // A thin coat left by rain warms the grain without taking the relief away.
                const float dust = slab->sunk * unit(0.54f - fall + 0.22f * here.wide + 0.15f * here.rough);
                texel.cover(style_of(Style::kTrodden).earth.light, dust);
                if (over > -0.15f) texel.mix(shade_earth(here, -1.6f), soft_step(-0.15f, 0.19f, over));
            }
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
            if (ground == Style::kRugHem && !ground_.puddles.empty()) soak_hem(here, ground_, texel);
            if (!ground_.drips.empty()) lay_rain(rain_at(here, ground_.drips), true, texel);
            return texel;
        case Style::kKerb: {
            float votes[kKerbPieces] = {};
            weigh(here, votes);
            texel = shade_kerb(here, ground - Style::kKerbs, ground_.lower, votes);
            if (border_) border_->work(here, grit_, fine_ > 2, texel);
            break;
        }
        case Style::kTeeth: return shade_teeth(here);
        case Style::kPiece: return shade_piece(here, ground);
        default: return texel;
    }
    if (style.verge > 0) add_verge(here, style.verge, texel);
    if (dusty_ && !style.laying.whole) lay_dust(here, dusty_->dust, style.sort == Style::kKerb, texel);  // A plate that says something stays as it is.
    if (traces_.is_near(here.column, here.row)) traces_.lay(here, texel);
    // Of a border three quarters stay free, and of tiles most. On grey ones it is only dust, or they would have yellow veins.
    if (style.sandy && style.sort == Style::kKerb) {
        blow_sand(here, texel, 0.75f, 0.35f);
    } else if (style.sandy) {
        // It has come in along the walls, and lies over all of them alike. One that has sunk and is full of it by itself would be a plate to step on.
        const float plane = slab ? slab->lift + (here.at_x - slab->x) * slab->tilt_across + (here.at_y - slab->y) * slab->tilt_down : 0;
        blow_sand_on(here, texel, 0.46f - 0.30f * soft_step(40, 4, here.near), 0.80f, plane, slab ? edge : 0);
    }
    flood(here, style, on_stone, texel);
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
    // Of what is carved, how much a place belongs to what stands out
    const GroundCarving::Cut cut = shape.ribs > 0 ? carving_->at(here) : GroundCarving::Cut();
    // A field is cut steeply below its upper edge. From there it rises to the next rib, and ends without any line.
    const float rises = shape.ribs > 0 ? soft_step(0.9f, 2.6f, cut.below) : 0;
    const float chips = 0.16f * here.rough + 0.12f * here.fine, mark = shape.ribs > 0 ? 1 - soft_step(-0.28f, 0.24f + 1.1f * rises, cut.in + chips) : shape.carved != 0 ? mark_at(here) : 0;
    const Silt silt = shape.silt > 0 ? silt_->at(here, ground_.kinds[slab.ground].phase) : Silt();
    // Those of one piece have no edge, and what creeps out of joints elsewhere sits in the furrows here.
    const float crept = is_seamless ? 0.8f + 4 * mark + 3 * std::max(silt.high, 0.0f) : edge;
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
    const Face face = shape.faces > 0 ? face_at(slab, across + 0.6f * wide, down - 0.5f * wide) : Face();
    const float broken = 1 - 0.2f * here.walked;  // Feet round off its edges, but they do not make it flat.
    texel.high += shape.faces * broken * face.high;
    // The grain of its rock. Only the crests of it shine, in some places, and all that lies lower is dull. The lighter qualities have too few texels for it.
    float crest = 0;
    if (shape.ridges > 0 && fine_ > 2) {
        const float bare = soft_step(-0.20f, 0.50f, here.blotch + 0.5f * here.wide) * (1 - 0.7f * here.walked);  // In between years have worn it smooth.
        if (bare > 0) {
            const float grain = *grit_.row(Grit::kGrain, grit_x, grit_y);
            texel.high += shape.ridges * bare * grain;
            if (grain > 0.15f) crest = bare * soft_step(0.15f, 0.70f, grain) * soft_step(0.4f, 1.4f, edge);
        }
    }
    const float sort = tint.sorts > 0 ? 1 + tint.sorts * (static_cast<float>(slab.grit_x & 255) * (1 / 127.5f) - 1) : 1;
    float bright = 1 + tint.grain * sort * (0.045f * wide + 0.035f * rough + 0.025f * here.fine + 0.04f * here.blotch);
    if (shape.faces > 0) {
        // Far from a lamp hardly any light falls on them from one side. The lighter qualities paint some on every slope.
        const float own = fine_ > 2 ? 1.4f : 1.0f;
        bright += broken * tint.line * own * face.lit + worn * tint.rim * (1 - unit(face.edge * 2));
        const float below = 0.7f * (across * slab.per_wide + down * slab.per_tall);
        bright *= 1 - shape.cleft * soft_step(0.15f, 0.60f, below) * (1 - soft_step(0.3f, 1.1f, edge + 0.25f * rough));
    }
    if (edge < 1.3f * bevel) {
        const float in = edge / bevel;
        texel.high -= shape.deep * (1 - 0.7f * slab.sunk) * square(1 - std::min(in, 1.0f));  // One that has sunk ends no deeper than the joints around it.
        bright += tint.rim * broad * worn * bell((in - 0.55f) * (1 / 0.75f));
        if (style.glints > 0 && fine_ > 2) crest = std::max(crest, style.glints * bell((in - 0.75f) * 2) * soft_step(0.25f, 0.65f, rough + 0.6f * wide) * (1 - 0.7f * here.walked));
    }
    if (edge < 0.45f) bright *= 1 - tint.shade * worn * (1 - edge * (1 / 0.45f));
    const float feet = style.open > 0 ? std::max(here.walked, style.open * soft_step(3, 16, here.near)) : here.walked;
    texel.gloss = style.gloss + style.polish * feet + (is_wood ? 0.04f : 0.10f) * wide * (1 - style.gloss) + style.crests * crest;
    texel.ridge = unit(2.5f * crest);
    Paint colour = slab.colour;
    if (is_wood) work_board(here, grit_, fine_ > 2, slab, edge, colour, bright, texel);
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
        // From the edge to a third of it or all through it, a little bent, and no darker than a joint. One like a star would be a place for a bomb.
        const float along = across * -slab.ridge.down + down * slab.ridge.across, off = std::fabs(slab.ridge.at(here.at_x, here.at_y) + 0.35f * wide + 0.12f * rough);
        const float much = (1 - soft_step(0.10f, 0.32f, off)) * (slab.halves > 0 ? 1.0f : soft_step(0.5f, 1.6f, along));
        texel.high -= slab.halves * std::max(1 - off * slab.per_wide, 0.0f) + 0.10f * (slab.halves > 0 ? much : 0.0f);
        bright *= 1 - (slab.halves > 0 ? 0.9f : 0.5f) * tint.shade * much;
        dull = std::max(dull, 0.5f * much);
    }
    if (tint.lit > 0) {
        // Light from the upper left, as it is drawn: a line of it on that side, in a colour of its own where a film lies on the stones, and shade on the other one
        const float side = std::clamp(0.62f * (across * slab.per_wide + down * slab.per_tall) + 0.15f * wide, -1.0f, 1.0f);
        bright *= 1 - calm_ * tint.lit * side;
        texel.high *= calm_;
        if (side < -0.10f && edge < 1.6f) colour = mixed(colour, tint.line_of_light, 0.85f * soft_step(0.10f, 0.45f, -side) * (1 - soft_step(0.4f, 1.3f, edge + 0.25f * rough)));
    }
    if (slab.sunk > 0) {
        // Those around it stand higher: they take its light in the upper left, and dirt has gathered there.
        const float under = std::clamp(-0.7f * (across * slab.per_wide + down * slab.per_tall), 0.0f, 1.0f);
        bright *= 1 - calm_ * slab.sunk * (0.05f + 0.22f * under * (1 - soft_step(0.6f, 2.4f, edge)));
    }
    if (tint.pale > 0) {
        const float rubbed = 1 - soft_step(shape.rubbed - 0.35f, shape.rubbed + 0.45f, edge + 0.30f * wide + 0.15f * rough);
        bright *= 1 + tint.pale * std::max(rubbed, 1 - broad);
        const float pit = soft_step(0.50f, 0.85f, -rough - 0.5f * here.fine) * std::max(sort - 0.6f, 0.0f) * (1 - rubbed);
        bright *= 1 - 0.22f * pit;
        texel.high -= 0.16f * pit;
    }
    if (shape.disc > 0) {
        // Light falls on its rim from above, and each corner of the stone has a notch.
        const float off = std::sqrt(square(across) + square(down)) + 0.3f * wide - shape.disc;
        const float notch = bell((slab.wide - std::fabs(across) + slab.tall - std::fabs(down) - 2.9f) * (1 / 0.75f));
        texel.high += 0.22f * (1 - soft_step(-0.5f, 0.5f, off)) - 0.20f * notch;
        bright *= (1 - 0.42f * bell(off * (1 / 0.85f)) * std::clamp(down * (1 / shape.disc), -0.65f, 1.0f)) * (1 - 0.40f * notch);
    }
    if (tint.clouds > 0) colour = mixed(colour, mixed(colour, 0xa9a4ac, 0.6f), tint.clouds * cloud_at(slab, across, down, wide, rough));
    if (shape.ribs > 0) {
        // Two levels, and ribs whose tops feet have rounded. Below the upper edge of a field lies its shade, as it is drawn, but a joint is darker: it is what one sees
        // first of a plate. Moss and damp dust are down there, the more the further from feet.
        const float grown = 0.90f + 0.10f * here.rough - 0.12f * here.walked, deep = 1 - soft_step(0.35f, 1.25f, cut.below + chips), top = soft_step(0, 0.9f, std::min(-cut.in, cut.joint - 0.35f));
        const float gap = 1 - soft_step(0.24f, 0.58f, cut.joint + chips);
        // Rounder than the paint shows them, and dark where they are steep: else a lamp far away draws a wire along each. In the lighter qualities their light is
        // painted, so half of that is as much there.
        const float side = 1 - soft_step(-0.55f, 0.50f + 1.2f * rises, cut.in + chips), bed = 1 - soft_step(0.15f, 0.95f, cut.joint + chips);
        texel.high += shape.ribs * (fine_ > 2 ? 1.0f : 0.5f) * ((0.15f + 0.20f * top) * side - 0.65f * (1 - side) - 0.75f * bed) + 0.10f * (1 - mark) * grown * here.rough;
        bright *= (1 - 0.8f * side * (1 - side) * (1 - rises)) * (1 - 0.2f * bed * (1 - bed));
        colour = mixed(colour, mixed(tint.hollow, tint.line_of_shade, 0.40f * deep), (1 - mark) * grown);
        colour = mixed(colour, mixed(tint.line_of_shade, style.joint.light, 0.4f * here.walked), 0.92f * gap);
        bright *= 1 + 0.05f * mark * (1 - gap) * here.walked;
        texel.gloss *= 0.4f + 0.6f * mark;
        const GroundCarving::Plate& plate = carving_->plate_of(here, cut);
        colour = colour * plate.kin;
        texel.high -= plate.across * static_cast<float>(cut.right) + plate.down * static_cast<float>(cut.down);
    } else if (shape.silt > 0) {
        // Smooth and dull, and only where water is left in the furrows it gleams. A pebble has a tone of its own.
        texel.high += shape.silt * silt.high + swell_at(here, shape);
        colour = mixed(colour, mixed(tint.hollow, style.joint.light, silt.own), 0.75f * silt.stone);
        bright *= 1 + tint.line * silt.light + 0.04f * std::max(silt.high, 0.0f);
        texel.gloss += 0.55f * soft_step(0.25f, 0.70f, silt.wet * (0.7f + 0.6f * here.hollow + 0.3f * wide)) + 0.10f * silt.stone;
    } else if (shape.carved != 0) {
        const float much = left_of(mark, slab.worn, here);
        texel.high += shape.carved * much;
        bright *= 1 + tint.line * much;
    }
    const float dirt = here.dirt();
    const float edges = tint.reach > 20 ? soft_step(0, 1, 1 - here.near / tint.reach) * (1 - 0.6f * here.walked) : dirt;
    bright *= (1 - tint.edges * edges * (1 + 0.5f * rough)) * (1 + tint.trodden * here.walked);
    texel.gloss *= (1 - 0.55f * dirt) * (1 - dull);
    if (style.track > 0 && here.track > 0) {
        // What crawls there has only touched what stands highest: of each splinter the side that is tilted up, and most of all its edge. It is smooth and a little paler.
        const float up = across * slab.tilt_across + down * slab.tilt_down + 0.05f * wide, line = bell((edge - 0.9f) * (1 / 0.9f));
        const float much = style.track * here.track * soft_step(-0.02f, 0.13f, up) * (0.55f + 0.45f * line);
        texel.gloss += (0.92f - texel.gloss) * much;
        texel.high -= shape.rough * (0.7f * wide + 0.3f * rough) * much;
        bright *= 1 + 0.30f * much;
    }
    if (style.damp > 0) {
        const float damp = damp_at(here, style);
        bright *= 1 - 0.20f * damp;
        // Damp or dry, of rock with ridges only these shine.
        const float shines = style.crests > 0 ? 0.26f + 0.40f * texel.ridge : 0.66f;
        texel.gloss += (std::max(shines, texel.gloss) - texel.gloss) * damp;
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
    // Where one walks earth and dust have been trodden into them, and what crawls has ground the stones themselves to powder.
    const float ground = style.track * here.track, trodden = std::max(here.walked, ground);
    texel.high = joint.high * (1 - joint.fills * trodden) + 0.24f * rise * (1 - trodden) + style.cover.high * moss + joint.rough * here.rough * (1 - 0.5f * trodden) + 0.07f * here.fine;
    texel.gloss = std::max((style.crests > 0 ? 0.35f : 0.70f) * (1 - moss) * damp_at(here, style), 0.03f) + style.cover.gloss * moss;
    const Paint filled = mixed(mixed(joint.dark, joint.light, 0.5f + 0.40f * here.rough + 0.35f * here.fine + 0.75f * here.walked), style.tint.colour, 0.55f * ground);
    texel.paint(mixed(filled, cover_tone(here, style.cover), moss), dark);
    // Bits of the same stone, only where nobody pushes them aside
    constexpr float kNoFeet = 0.3f;
    if (joint.crumbs > 0 && trodden < kNoFeet) add_pebbles(here, joint.crumbs * (1 - trodden * (1 / kNoFeet)), joint.light, mixed(joint.light, style.tint.colour, 0.7f), texel);
    if (style.tint.lit > 0) texel.high *= calm_;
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
    add_pebbles(here, often_outdoors(here.path, here.blotch), kDark, kLight, texel);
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
        if (carving_) carving_->prepare(y);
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
