#include "view/ground_painter.h"

#include <cmath>
#include <cstring>

#include "view/arcade_carpet.h"
#include "view/cells.h"
#include "view/ground_age.h"
#include "view/ground_soft.h"
#include "view/skin_painter.h"
#include "view/skin_texture.h"

namespace beyond {

GroundPainter::GroundPainter(GroundPlan ground, const Grit& grit, int fine, bool is_lit)
    : ground_(std::move(ground)), grit_(grit), fine_(fine), texels_(ground_.width() * fine), is_lit_(is_lit), fields_(ground_, fine) {
    if (ground_.kinds[GroundStyle::kArcade].is_there) carpet_ = std::make_unique<ArcadeCarpet>(fine);
    if (!ground_.snow.empty()) snow_ = std::make_unique<GroundSnow>(ground_, fine);
    if (ground_.fall) leaves_ = std::make_unique<GroundLeaves>(ground_, fine);
    parts_.push_back({0, ground_.height()});
    // The skin alone shows how such a floor moves. In the lighter qualities the picture does.
    has_highs_ = is_lit;
    for (int kind = 0; !is_lit && kind < GroundStyle::kKinds; kind++) {
        if (!ground_.kinds[static_cast<size_t>(kind)].is_there) continue;
        has_belts_ = has_belts_ || style_of(kind).moves;
        has_highs_ = has_highs_ || style_of(kind).tint.above > 0;
    }
}

GroundPainter::~GroundPainter() = default;

void GroundPainter::begin_with(int top, int bottom) {
    const auto is_seen = [&](const Lines& lines) { return lines.top >= top && lines.top < bottom; };
    // It goes on by itself if the next line is one of them.
    if (top >= bottom || parts_.empty() || (paints() && is_seen(parts_.front()))) return;
    std::vector<Lines> parts;
    for (const Lines& part : parts_) {
        for (const Lines& one : {Lines{std::max(part.top, top), std::min(part.bottom, bottom)}, Lines{std::max(part.top, bottom), part.bottom}, Lines{part.top, std::min(part.bottom, top)}}) {
            if (one.any()) parts.push_back(one);
        }
    }
    const auto rest = std::stable_partition(parts.begin(), parts.end(), is_seen);
    if (rest == parts.begin()) return;
    parts_ = std::move(parts);
    if (paints()) begin_part();
}

GroundPainter::Lines GroundPainter::finished(int top, int bottom) const {
    Lines all = {0, ground_.height()};
    for (const Lines& part : parts_) {
        if (part.top < bottom && part.bottom > top) return {};
        if (part.top < top) all.top = std::max(all.top, part.bottom);
        else all.bottom = std::min(all.bottom, part.top);
    }
    return all;
}

// --- Before the first line is painted --------------------------------------------------------------------------------

// All that has to be known by then, one thing after the other. False if nothing was left to do.
bool GroundPainter::prepare() {
    for (;;) {
        switch (prepared_++) {
            case 0:
                if (!fields_.step()) break;
                prepared_--;
                return true;
            case 1: looks_ = std::make_unique<GroundLooks>(ground_, grit_, fine_); return true;
            case 2:
                remains_ = std::make_unique<GroundRemains>(ground_, fine_);
                find_seen();
                return true;
            case 3: pieces_ = scatter(ground_, fields_.use()); return true;
            case 4: layer_ = std::make_unique<SlabLayer>(ground_); return true;
            case 5:
                if (layer_->step(is_lit_ ? 400 : 1200)) prepared_--;
                return true;
            case 6:
                edges_ = std::make_unique<GroundEdges>(ground_, grit_, fine_, layer_->take());
                layer_.reset();
                return true;
            case 7:
                if (!leaves_ || !leaves_->step()) break;
                prepared_--;
                return true;
            case 8:
#if defined(__3DS__)
                // SlabLayer is gone and GroundLooks::read() is the last reader of ground_.drawn;
                // pre-read all rows and free ground_.drawn before allocating the same-sized picture_.
                if (!ground_.drawn.empty()) {
                    looks_->read(0, ground_.height());
                    ground_.drawn.clear();
                }
#endif
                if (make_room()) prepared_--;
                else begin_part();
                return true;
            default: prepared_ = kPrepared; return false;
        }
    }
}

std::vector<uint8_t> GroundPainter::dust() const {
    std::vector<uint8_t> dust;
    if (!fields_.has_dust()) return dust;
    for (int at = 0; at < ground_.columns * ground_.rows; at++) {
        const int column = at % ground_.columns * kTile + kTile / 2, row = at / ground_.columns * kTile + kTile / 2;
        const GroundStyle::Sort sort = ground_.sort(column, row);
        const bool is_free = !style_of(ground_.ground(column, row)).laying.whole && sort != GroundStyle::kNone && sort != GroundStyle::kCloth && sort != GroundStyle::kHem && sort != GroundStyle::kTeeth && sort != GroundStyle::kPiece;
        dust.push_back(is_free ? static_cast<uint8_t>(255 * fields_.dust_at(static_cast<float>(column), static_cast<float>(row)) + 0.5f) : uint8_t{0});
    }
    return dust;
}

GroundStyle::Dust GroundPainter::dusty() const {
    const GroundStyle* const dusty = looks_ ? looks_->dusty() : nullptr;
    return dusty ? dusty->dust : GroundStyle::Dust{};
}

void GroundPainter::find_seen() {
    shown_ = ground_.grounds;
    spans_.assign(static_cast<size_t>(ground_.rows), {0, ground_.columns});
    for (int at = 0; at < ground_.columns * ground_.rows; at++) {
        const int column = at % ground_.columns, row = at / ground_.columns;
        for (int line = 0; ground_.is_hidden(column, row) && line < kTile; line++) std::fill_n(shown_.begin() + (row * kTile + line) * ground_.width() + column * kTile, kTile, uint8_t{GroundStyle::kNothing});
    }
    for (int row = 0; row < ground_.rows; row++) {
        auto& [first, last] = spans_[static_cast<size_t>(row)];
        while (first < last && ground_.is_hidden(first, row)) first++;
        while (last > first && ground_.is_hidden(last - 1, row)) last--;
    }
}

// The results of a large room have some ten million bytes, and the first touch of each takes its time. False if nothing was left to do.
bool GroundPainter::make_room() {
#if defined(__3DS__)
    // Miniature only reads banded ground pixels. Store them in 32-row bands (~64 KiB each)
    // and skip skin buffers, keeping only a tiny 4-line height ring to fold tile bevel relief directly into the picture.
    if (banded_picture_.empty()) {
        banded_picture_.allocate(ground_.width(), ground_.height());
        sums_.resize(static_cast<size_t>(kRing * ground_.width() * 3));
        if (has_highs_) highs_.resize(static_cast<size_t>(4 * fine_ * texels_), 0.0f);
    }
    return false;
#else
    constexpr size_t kBytes = 1 << 20;
    const size_t all = static_cast<size_t>(texels_) * static_cast<size_t>(ground_.height() * fine_);
    if (picture_.rgba.empty()) {
        for (uint32_t i = 0; i < 256; i++) levels_[i] = small_texel((SkinPainter::kLevel & 0xffffff) | i << 24);
        picture_.width = ground_.width(), picture_.height = ground_.height();
        picture_.rgba.resize(ground_.grounds.size() * 4);
        skin_.width = texels_, skin_.height = ground_.height() * fine_;
        if (is_lit_) skin_.small.reserve(all);
        else skin_.rgba.reserve(all * 4);
        const size_t kept = static_cast<size_t>(kRing * fine_ * texels_);
        bright_.resize(kept);
        if (has_highs_) highs_.resize(kept);
        sums_.resize(static_cast<size_t>(kRing * ground_.width() * 3));
        return true;
    }
    // The middle: as bright as its pixel, and nothing else
    if (is_lit_) skin_.small.resize(std::min(skin_.small.size() + kBytes / 2, all), levels_[128]);
    else skin_.rgba.resize(std::min(skin_.rgba.size() + kBytes, all * 4), 128);
    return skin_.small.size() + skin_.rgba.size() / 4 < all;
#endif
}

// --- Line by line ----------------------------------------------------------------------------------------------------

int GroundPainter::step(int texels) {
    fresh_ = {};
    if (prepare()) return 1;
    if (parts_.empty()) return 0;
    Lines& part = parts_.front();
    fresh_ = {part.top, part.top};
    // About half a millisecond on a PC, or one and a half in the best qualities. Devices with the others are ten times as slow.
    const int all = texels > 0 ? texels : is_lit_ ? 4000 : 13000;
    int left = all;
    while (left > 0 && next_ < last_) {
        const int first = next_, most = std::min(first / GroundEdges::kBand * GroundEdges::kBand + GroundEdges::kBand, last_);
        int end = first;
        while (left > 0 && end < most) left -= cost_of(end++);
        edges_->find(first * fine_, end * fine_);
        while (next_ < end) {
            paint_line(next_++);
            while (part.any() && next_ >= ready_after(part.top)) finish_line(part.top++);
        }
    }
    fresh_.bottom = part.top;
    if (!part.any()) {
        parts_.erase(parts_.begin());
        if (!parts_.empty()) begin_part();
    }
    return all - left;
}

// Its lines are painted from a little before it to a little after it.
void GroundPainter::begin_part() {
    const Lines& part = parts_.front();
    first_ = part.top;
    next_ = std::max(part.top - 1, 0), last_ = std::min(part.bottom + 1, ground_.height());
    if (has_belts_) next_ = next_ / kTile * kTile, last_ = (last_ + kTile - 1) / kTile * kTile;
}

// How many lines have to be painted before this one can be finished: it wants to know the next one, and belts want a whole row of tiles.
int GroundPainter::ready_after(int line) const { return std::min(has_belts_ ? ((line + 1) / kTile + 1) * kTile : line + 2, last_); }

// About so many texels has a line. Where there is no ground is little to do.
int GroundPainter::cost_of(int line) const {
    const int width = ground_.width();
    const auto row = shown_.begin() + line * width;
    return ((width - static_cast<int>(std::count(row, row + width, uint8_t{GroundStyle::kNothing}))) * fine_ + width / 4) * fine_;
}

void GroundPainter::paint_line(int line) {
    std::fill_n(&sums_[slot(line) * 3], ground_.width() * 3, 0.0f);
#if defined(__3DS__)
    if (has_highs_) std::fill_n(&highs_[static_cast<size_t>((line & 3) * fine_ * texels_)], static_cast<size_t>(fine_ * texels_), 0.0f);
#else
    if (has_highs_) std::fill_n(&highs_[slot(line) * static_cast<size_t>(fine_ * fine_)], texels_ * fine_, 0.0f);
#endif
    const auto [begin, end] = spans_[static_cast<size_t>(line / kTile)];
    if (begin < end) {
        looks_->read(line, line + 1);
        for (int y = line * fine_; y < (line + 1) * fine_; y++) {
            fields_.find_row(y, begin, end);
            if (leaves_) leaves_->find_row(y, begin, end);
            if (snow_) snow_->find_row(y, begin, end);
            find_pieces(y);
            paint_row(y);
        }
    }
    if (has_belts_ && line % kTile == kTile - 1) even_out(line / kTile);
}

// What lies there, the last one over the others, and the shadow of one only beside all of them.
void GroundPainter::find_pieces(int y) {
    const float at_y = middle_of(y);
    touched_.clear();
    for (size_t number = 0; number < pieces_.size(); number++) {
        const GroundPiece& piece = pieces_[number];
        if (at_y < piece.top || at_y > piece.bottom) continue;
        const int from = std::max(static_cast<int>(piece.left * static_cast<float>(fine_)), 0), to = std::min(static_cast<int>(piece.right * static_cast<float>(fine_)) + 1, texels_);
        if (touched_.empty()) touched_.resize(static_cast<size_t>(texels_));
        for (int x = from; x < to; x++) {
            const GroundTouch at = touch(piece, middle_of(x), at_y);
            Touched& there = touched_[static_cast<size_t>(x)];
            if (at.in > 0 || at.in > there.at.in) there = {static_cast<int>(number), at};
        }
    }
}

void GroundPainter::paint_row(int y) {
    const float *const wide = grit_.row(Grit::kWide, 0, y), *const rough = grit_.row(Grit::kRough, 0, y), *const fine = grit_.row(Grit::kFine, 0, y);
    const float part = 255.0f / static_cast<float>(fine_ * fine_);
    const float from_x = static_cast<float>(ground_.goes_on ? ground_.left : 0), from_y = static_cast<float>(ground_.goes_on ? ground_.top : 0);
#if !defined(__3DS__)
    const float high = static_cast<float>(fine_) / 2.2f / kBump;
    const auto byte = [](float number) { return static_cast<uint8_t>(unit(number) * 255 + 0.5f); };
#endif
    GroundPlace here;
    here.y = y, here.row = y / fine_, here.below = y % fine_;
    here.at_y = middle_of(y);
    here.far_y = here.at_y + from_y;
    here.carpet = carpet_.get();
    if (carpet_) carpet_->begin_row(y);
    const uint8_t* const kinds = &shown_[static_cast<size_t>(here.row * ground_.width())];
    float* const sums = &sums_[slot(here.row) * 3];
#if defined(__3DS__)
    float* const highs = has_highs_ ? &highs_[static_cast<size_t>(((y / fine_) & 3) * fine_ + y % fine_) * static_cast<size_t>(texels_)] : nullptr;
#else
    uint16_t* const bright = &bright_[slot_of_row(y)];
    float* const highs = has_highs_ ? &highs_[slot_of_row(y)] : nullptr;
    uint8_t* const skin = is_lit_ ? nullptr : &skin_.rgba[static_cast<size_t>(y) * static_cast<size_t>(texels_) * 4];
#endif
    const auto [begin, end] = spans_[static_cast<size_t>(here.row / kTile)];
    const GroundStyle* const dusty = looks_->dusty();
    for (here.column = begin * kTile; here.column < end * kTile; here.column++) {
        const uint8_t ground = kinds[here.column];
        if (ground == GroundStyle::kNothing) continue;
        const GroundStyle& style = style_of(ground);
        const bool has_remains = remains_->is_near(here.column, here.row);
        float* const sum = sums + here.column * 3;
        float bare = 0;
        for (here.right = 0; here.right < fine_; here.right++) {
            const int x = here.x = here.column * fine_ + here.right;
            here.at_x = middle_of(x);
            here.far_x = here.at_x + from_x;
            fields_.put(here);
            here.wide = wide[x & (Grit::kSide - 1)], here.rough = rough[x & (Grit::kSide - 1)], here.fine = fine[x & (Grit::kSide - 1)];
            GroundTexel texel = looks_->shade(here, edges_->edge(x, y), edges_->slab(x, y), ground);
            if (carpet_) lay_mats(here, texel);
            if (has_remains) remains_->lay(here, texel);
            if (!touched_.empty()) {
                const Touched& touched = touched_[static_cast<size_t>(x)];
                if (touched.piece >= 0) lay_piece(pieces_[static_cast<size_t>(touched.piece)], touched.at, here, texel);
            }
            if (leaves_) leaves_->lay(here, texel);
            if (snow_) snow_->lay(here, texel);
            const float red = unit(texel.red), green = unit(texel.green), blue = unit(texel.blue);
            sum[0] += red * part, sum[1] += green * part, sum[2] += blue * part;
            bare += texel.bare;
#if defined(__3DS__)
            if (highs) highs[x] = texel.high;
#else
            bright[x] = static_cast<uint16_t>((0.30f * red + 0.59f * green + 0.11f * blue) * 65535);
            if (highs) highs[x] = texel.high;
            if (is_lit_) continue;
            uint8_t* const to = skin + x * 4;
            // relief_shaders.h reads them. The middle means nothing: it is where other skins say from where the picture is read.
            const float loose = loose_at(style, texel);
            to[0] = byte(style.moves ? 0.1f * style.moves - 0.04f : loose > 0 ? 0.6f - 0.14f * loose : 0.6f + 0.4f * unit(texel.gloss));
            to[1] = byte(texel.glow > 0 ? 0.48f - 0.44f * std::min(texel.glow, 1.0f) : 0.6f + 0.4f * unit(texel.metal) - 0.1f * unit(texel.ridge * texel.bare));
            // skin_shaders.h turns the difference between two texels into a slope.
            to[2] = byte(0.5f + texel.high * high);
#endif
        }
        // Its last row: now everything lies there.
        if (here.below < fine_ - 1) continue;
        bare /= static_cast<float>(fine_);
        if (style.tint.stained > 0) stain(here, style.tint, bare, sum);
        if (dusty) lay_film(here.dust, dusty->dust.colour, bare, sum);
    }
}

// The skin of a floor that moves goes over a picture that stays, so that has no pattern: each line of a tile along the way has one colour.
void GroundPainter::even_out(int row) {
    for (int column = 0; column < ground_.columns; column++) {
        const int moves = style_of(ground_.ground(column * kTile, row * kTile)).moves;
        if (!moves) continue;
        for (int line = 0; line < kTile * 3; line++) {
            float* along[kTile];
            float sum = 0;
            for (int i = 0; i < kTile; i++) {
                const int x = moves > 2 ? i : line / 3, y = moves > 2 ? line / 3 : i;
                along[i] = &sums_[(slot(row * kTile + y) + static_cast<size_t>(column * kTile + x)) * 3 + static_cast<size_t>(line % 3)];
                sum += *along[i];
            }
            for (float* const one : along) *one = sum / kTile;
        }
    }
}

// --- When its neighbours are known, too ------------------------------------------------------------------------------

// How bright the picture is along a line of it, and below 0 where there is none.
void GroundPainter::find_bright(int line, std::vector<float>& to) const {
    const int width = ground_.width();
    to.assign(static_cast<size_t>(width), -1);
    if (line < 0 || line >= ground_.height()) return;
    const uint8_t* const kinds = &shown_[static_cast<size_t>(line * width)];
    const float* sum = &sums_[slot(line) * 3];
    for (int x = 0; x < width; x++, sum += 3) {
        if (kinds[x] != GroundStyle::kNothing) to[static_cast<size_t>(x)] = 0.30f * sum[0] + 0.59f * sum[1] + 0.11f * sum[2];
    }
}

void GroundPainter::finish_line(int line) {
#if !defined(__3DS__)
    if (line == first_) find_bright(line - 1, lines_[1]), find_bright(line, lines_[2]);
    std::swap(lines_[0], lines_[1]);
    std::swap(lines_[1], lines_[2]);
    find_bright(line + 1, lines_[2]);
#endif
    const int width = ground_.width();
    const float* const sums = &sums_[slot(line) * 3];
#if defined(__3DS__)
    uint8_t* const to = banded_picture_.row(line);
    const uint8_t* const kinds = &shown_[static_cast<size_t>(line * width)];
    const int last_row = ground_.height() * fine_ - 1;
    const auto high_row = [&](int ry) -> const float* {
        return &highs_[static_cast<size_t>(((ry / fine_) & 3) * fine_ + ry % fine_) * static_cast<size_t>(texels_)];
    };
    // Hoist per-subrow height pointers out of the horizontal pixel loop (fine_ is 1, 2, or 4).
    const float *h_rows[4]{}, *h_up_rows[4]{}, *h_dn_rows[4]{};
    const int sub_rows = has_highs_ ? std::min(fine_, 4) : 0;
    for (int dy = 0; dy < sub_rows; ++dy) {
        const int ry = line * fine_ + dy;
        h_rows[dy] = high_row(ry);
        h_up_rows[dy] = high_row(ry > 0 ? ry - 1 : 0);
        h_dn_rows[dy] = high_row(ry < last_row ? ry + 1 : last_row);
    }
    const float inv_sub = 1.0f / static_cast<float>(fine_ * fine_);
    const float base_steep = 0.15f * static_cast<float>(fine_);
    for (int x = 0; x < width; x++) {
        const uint8_t kind = kinds[x];
        if (kind == GroundStyle::kNothing) {
            to[x * 4] = 0;
            to[x * 4 + 1] = 0;
            to[x * 4 + 2] = 0;
            to[x * 4 + 3] = 255;
            continue;
        }
        float bevel = 1.0f;
        if (sub_rows > 0) {
            const float steep = is_lit_ ? base_steep : base_steep * style_of(kind).tint.above;
            if (steep > 0.0f) {
                float delta = 0.0f;
                const int rx0 = x * fine_;
                for (int dy = 0; dy < sub_rows; ++dy) {
                    const float* const h = h_rows[dy];
                    const float* const h_up = h_up_rows[dy];
                    const float* const h_dn = h_dn_rows[dy];
                    for (int dx = 0; dx < fine_; ++dx) {
                        const int rx = rx0 + dx;
                        const int before = rx > 0 ? rx - 1 : rx;
                        const int after = rx + 1 < texels_ ? rx + 1 : rx;
                        delta += std::clamp(steep * (h[after] - h[before] + h_dn[rx] - h_up[rx]), -0.26f, 0.20f);
                    }
                }
                bevel = 1.0f + delta * inv_sub;
            }
        }
        for (int part = 0; part < 3; part++) {
            to[x * 4 + part] = static_cast<uint8_t>(std::clamp(sums[x * 3 + part] * bevel, 0.0f, 255.0f) + 0.5f);
        }
        // The game's shader leaves out what has no alpha at all.
        to[x * 4 + 3] = 1;
    }
#else
    uint8_t* const to = &picture_.rgba[static_cast<size_t>(line * width * 4)];
    for (int x = 0; x < width; x++) {
        const bool is_ground = shown_[static_cast<size_t>(line * width + x)] != GroundStyle::kNothing;
        for (int part = 0; part < 3; part++) to[x * 4 + part] = is_ground ? static_cast<uint8_t>(std::min(sums[x * 3 + part], 255.0f) + 0.5f) : uint8_t{0};
        // The game's shader leaves out what has no alpha at all.
        to[x * 4 + 3] = is_ground ? 1 : 255;
    }
    for (int y = line * fine_; y < (line + 1) * fine_; y++) finish_row(y);
#endif
}

// How much brighter each texel is than the picture there.
void GroundPainter::finish_row(int y) {
    const int width = ground_.width(), line = y / fine_, last = ground_.height() * fine_ - 1;
    // From the middle of its pixel to that of a texel, in pixels
    const auto way = [&](int texel) { return middle_of(texel) - 0.5f; };
    const float down = way(y % fine_), below = std::fabs(down);
    const std::vector<float>&own = lines_[1], &next = down < 0 ? lines_[0] : lines_[2];
    const uint8_t* const kinds = &shown_[static_cast<size_t>(line * width)];
    const uint8_t* const next_kinds = &shown_[static_cast<size_t>(std::clamp(line + (down < 0 ? -1 : 1), 0, ground_.height() - 1) * width)];
    const uint16_t* const bright = &bright_[slot_of_row(y)];
    const float *const highs = has_highs_ ? &highs_[slot_of_row(y)] : nullptr, *const above = has_highs_ ? &highs_[slot_of_row(std::max(y - 1, 0))] : nullptr, *const under = has_highs_ ? &highs_[slot_of_row(std::min(y + 1, last))] : nullptr;
    const size_t start = static_cast<size_t>(y) * static_cast<size_t>(texels_);
    uint16_t* const small = is_lit_ ? &skin_.small[start] : nullptr;
    uint8_t* const wide = is_lit_ ? nullptr : &skin_.rgba[start * 4];
    const bool has_way = !ground_.trodden.empty();
    for (int column = 0; column < width; column++) {
        const size_t at = static_cast<size_t>(column);
        if (own[at] < 0) continue;
        // Pieces lie beside each other here and nowhere else (ground_pieces.h). Nor does anybody see where the mud ends that goes on below grass (woodland.h).
        const bool is_piece = kinds[at] >= GroundStyle::kPieces && kinds[at] < GroundStyle::kCloths, is_apart = is_piece || has_way;
        const auto is_other = [&](const uint8_t* ground, int place) {
            const uint8_t other = ground[place];
            return other != kinds[at] && ((other >= GroundStyle::kPieces && other < GroundStyle::kCloths) || (has_way && (other == GroundStyle::kTrodden || kinds[at] == GroundStyle::kTrodden)));
        };
        const bool ends_there = has_way && is_other(next_kinds, column);
        const auto bright_at = [&](const std::vector<float>& row, const uint8_t* ground, int place, float other) {
            return place < 0 || place >= width || row[static_cast<size_t>(place)] < 0 || is_other(ground, place) ? other : row[static_cast<size_t>(place)];
        };
        const float here = own[at], there_below = below > 0.01f ? bright_at(next, next_kinds, column, here) : here;
        const float steep = !has_highs_ ? 0 : 0.15f * static_cast<float>(fine_) * (is_lit_ ? 1.0f : style_of(kinds[at]).tint.above);
        // Halfway down to there, on this pixel and on the one on each side
        const float middle = here + (there_below - here) * below;
        float sides[2];
        for (const int side : {0, 1}) {
            const float beside = bright_at(own, kinds, column + 2 * side - 1, here), slanted = below > 0.01f ? bright_at(next, next_kinds, column + 2 * side - 1, beside + there_below - here) : beside;
            sides[side] = beside + (slanted - beside) * below;
        }
        for (int i = 0; i < fine_; i++) {
            const float right = way(i), there = middle + (sides[right > 0] - middle) * std::fabs(right);
            const int x = column * fine_ + i;
            float light = 1;
            if (steep > 0) {
                // What faces up or to the left is lighter.
                const int before = x > 0 && !(is_apart && i == 0 && is_other(kinds, column - 1)) ? x - 1 : x, after = x + 1 < texels_ && !(is_apart && i == fine_ - 1 && is_other(kinds, column + 1)) ? x + 1 : x;
                const float over = ends_there && down < 0 ? highs[x] : above[x], under_it = ends_there && down > 0 ? highs[x] : under[x];
                light += std::clamp(steep * (highs[after] - highs[before] + under_it - over), -0.26f, 0.20f);
            }
            const float bright_here = static_cast<float>(bright[x]) * (1 / 257.0f) * light;
            const uint8_t brighter = static_cast<uint8_t>(std::min(bright_here / std::max(there, 1.0f) * 128, 255.0f) + 0.5f);
            if (is_lit_) small[x] = levels_[brighter];
            else wide[x * 4 + 3] = brighter;
        }
    }
}

uint32_t GroundSkin::texel(int x, int y) const {
    const size_t at = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
    if (!small.empty()) return wide_texel(small[at]);
    uint32_t texel;
    std::memcpy(&texel, &rgba[at * 4], sizeof texel);
    return texel;
}

}  // namespace beyond
