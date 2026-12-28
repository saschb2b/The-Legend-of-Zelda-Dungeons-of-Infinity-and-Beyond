// The part of Graphics that keeps what is drawn for later.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>

#include "draw/graphics.h"

namespace beyond {

namespace {

void add_to(uint64_t& sum, uint64_t number) {
    sum = (sum ^ number) * 0x9E3779B97F4A7C15u;
    sum ^= sum >> 29;
}

}  // namespace

void Graphics::begin_recording() {
    if (matrices_changed_) note_matrices();
    recordings_.push_back({static_cast<uint32_t>(recorded_.size()), 0, state_.matrices, state_.target, releases_});
    barrier_ = recorded_.size();
    if (recorded_.empty() && rest_goes_ == kNoRest) free_spares_ = spare_surfaces_.size();
}

Graphics::Recording Graphics::end_recording() {
    Recording recording = recordings_.back();
    recordings_.pop_back();
    recording.count = static_cast<uint32_t>(recorded_.size()) - recording.first;
    // Vertices lie one after another. So nothing goes on with a command that was noted down before the recording.
    barrier_ = noted().size();
    return recording;
}

void Graphics::release_recordings() {
    if (rest_goes_ != kNoRest) return;  // the next picture may need them
    releases_++;
    recorded_.clear();
    free_spares_ = spare_surfaces_.size();
}

// The first command after it. Where those of one lay that is gone, there are others now, so it has none. A build with the sanitizers ends here,
// because somebody has kept it for too long.
uint32_t Graphics::end_of(const Recording& recording) const {
    const bool is_gone = recording.count > 0 && recording.releases != releases_;
    assert(!is_gone);
    return recording.first + (is_gone ? 0 : recording.count);
}

bool Graphics::have_same_view(uint32_t one, uint32_t other) const {
    const Matrices &a = matrices_[one], &b = matrices_[other];
    return std::memcmp(&a.view, &b.view, sizeof a.view) == 0 && std::memcmp(&a.projection, &b.projection, sizeof a.projection) == 0;
}

// What a drawing draws somewhere else is needed only once.
void Graphics::send_once(Command& kept) {
    commands_.push_back(kept);
    change(kept.state.target);
    kept.kind = Command::kDone;
}

void Graphics::draw_elsewhere(const Recording& recording) {
    for (uint32_t i = recording.first; i < recording.first + recording.count; i++) {
        Command& kept = recorded_[i];
        if (kept.kind != Command::kDone && kept.state.target != recording.target) send_once(kept);
    }
    barrier_ = noted().size();
    change(state_.target);
}

void Graphics::draw_recording(const Recording& recording, const Retouch& retouch) {
    if (matrices_changed_) note_matrices();
    const uint32_t present = state_.matrices;
    for (uint32_t i = recording.first, stop = end_of(recording); i < stop; i++) {
        Command& kept = recorded_[i];
        if (kept.kind == Command::kDone) continue;
        if (kept.state.target != recording.target) {
            send_once(kept);
            continue;
        }
        if (kept.kind == Command::kClear || (retouch.only_covering && kept.state.factors[1] == gl::kOne)) continue;
        Command command = kept;
        State& state = command.state;
        state.target = state_.target;
        state.port = state_.port;
        state.clip = state_.clip;
        state.writes = state_.writes;
        state.depth = state_.depth;
        state.mark = state_.mark;
        if (retouch.blending == Retouch::kNew) {
            state.blending = state_.blending;
            std::copy_n(state_.factors, 4, state.factors);
        } else if (retouch.blending == Retouch::kNewAlpha) {
            std::copy_n(state_.factors + 2, 2, state.factors + 2);
        }
        if (have_same_view(state.matrices, recording.matrices)) {
            const Matrix view = matrices_[present].view, projection = matrices_[present].projection, world = matrices_[state.matrices].world;
            note_matrices(view, projection, world);
            state.matrices = static_cast<uint32_t>(matrices_.size() - 1);
        }
        if (state.shader < 0) exchange_shader(state, retouch.shader);
        else if (retouch.variant >= 0 && shaders_[index(retouch.variant)].original == state.shader) exchange_shader(state, retouch.variant);
        commands_.push_back(command);
    }
    state_.matrices = present;
    barrier_ = noted().size();
    change(state_.target);
}

// Puts another shader into a command that has been noted down. What the new one has in common with the old one stays.
void Graphics::exchange_shader(State& state, int number) {
    Shader* const shader = working_shader(number);
    if (!shader) return;
    note_uniforms(*shader);
    const uint32_t old = state.uniforms;
    state.uniforms = static_cast<uint32_t>(shader->noted);
    if (state.shader >= 0) {
        const size_t list = uniform_places_.size(), count = shader->uniforms.size();
        uniform_places_.resize(list + count);
        for (size_t i = 0; i < count; i++) {
            const int shared = shader->shared[i];
            uniform_places_[list + i] = shared >= 0 ? uniform_places_[old + index(shared)] : uniform_places_[shader->noted + i];
        }
        state.uniforms = static_cast<uint32_t>(list);
    }
    int textures[Shader::kStages] = {state.textures[0]};
    uint32_t sampling = state.sampling & 3;
    for (size_t stage = 1; stage < shader->samplers.size(); stage++) {
        const int shared = state.shader >= 0 ? shader->shared_stages[stage] : -1;
        textures[stage] = shared >= 0 ? state.textures[shared] : readable(stage_textures_[stage]);
        sampling |= (shared >= 0 ? state.sampling >> (2 * shared) & 3 : stage_sampling_[stage]) << (2 * stage);
    }
    std::copy_n(textures, Shader::kStages, state.textures);
    state.sampling = sampling;
    state.shader = number;
}

void Graphics::draw_shapes(const Recording& recording, const Matrix& move, uint32_t colour) {
    for (uint32_t i = recording.first, stop = end_of(recording); i < stop; i++) {
        const Command kept = recorded_[i];
        if (kept.kind != Command::kQuads || kept.state.target != recording.target || kept.state.factors[1] == gl::kOne) continue;
        const Matrix all = matrices_[kept.state.matrices].world * move;
        const bool coloured = kept.state.shader < 0;  // the game's own shaders do not look at the colours of the corners
        Vertex* to = quads(static_cast<int>(kept.count / 4), number_of(kept.state.textures[0]));
        const Vertex* from = vertices_.data() + kept.first;  // only now, because there may be more room for them since then
        for (const Vertex* const end = from + kept.count; from < end; from++) {
            const uint32_t alpha = coloured ? from->colour >> 24 : 255;
            uint32_t faded = 0;
            for (int shift = 0; shift < 32; shift += 8) faded |= (colour >> shift & 255) * alpha / 255 << shift;
            *to++ = {from->x * all.at[0] + from->y * all.at[4] + all.at[12], from->x * all.at[1] + from->y * all.at[5] + all.at[13], faded,
                     from->u, from->v};
        }
    }
}

Graphics::Extent Graphics::extent_of(const Recording& recording, int shader, int cover) const {
    constexpr float kLittle = 1.0f / 32;
    Extent extent;
    float largest = -1, first_x = 0, first_y = 0;
    const auto are_apart = [](float a, float b) { return std::fabs(a - b - std::round(a - b)) > kLittle; };
    for (uint32_t i = recording.first, stop = end_of(recording); i < stop; i++) {
        const Command& kept = recorded_[i];
        if (kept.kind == Command::kDone || kept.kind == Command::kClear || kept.state.target != recording.target) continue;
        if (kept.kind != Command::kQuads || !have_same_view(kept.state.matrices, recording.matrices)) {
            extent.whole = false;
            continue;
        }
        extent.adds = extent.adds || kept.state.factors[1] == gl::kOne;
        const bool is_veiled = cover >= 0 && kept.state.shader == shader;
        if (is_veiled) {
            float covers;
            std::memcpy(&covers, &uniform_values_[uniform_places_[kept.state.uniforms + index(cover)]], sizeof covers);
            extent.seen = std::max(extent.seen, covers);
        }
        const float* const world = matrices_[kept.state.matrices].world.at;
        const Texture& texture = textures_[index(kept.state.textures[0])];
        const Vertex* const end = vertices_.data() + kept.first + kept.count;
        for (const Vertex* corner = vertices_.data() + kept.first; corner < end; corner += 4) {
            float x[4], y[4];
            if (!is_veiled) extent.seen = std::max(extent.seen, static_cast<float>(corner->colour >> 24) / 255);
            for (int j = 0; j < 4; j++) {
                x[j] = corner[j].x * world[0] + corner[j].y * world[4] + world[12];
                y[j] = corner[j].x * world[1] + corner[j].y * world[5] + world[13];
            }
            const auto [left, right] = std::minmax({x[0], x[1], x[2], x[3]});
            const auto [top, bottom] = std::minmax({y[0], y[1], y[2], y[3]});
            if (largest < 0) {
                extent.part = {left, top, right, bottom};
                first_x = left;
                first_y = top;
            }
            Rectangle& part = extent.part;
            part = {std::min(part.left, left), std::min(part.top, top), std::max(part.right, right), std::max(part.bottom, bottom)};
            // A single pixel of a picture stands for one colour.
            const float across = std::fabs(corner[1].u - corner[0].u) * static_cast<float>(texture.width);
            const float down = std::fabs(corner[3].v - corner[0].v) * static_cast<float>(texture.height);
            const bool coloured = across + down < kLittle, straight = std::fabs(x[0] - x[3]) + std::fabs(y[0] - y[1]) < kLittle;
            const bool as_it_is = coloured || std::fabs(across - right + left) + std::fabs(down - bottom + top) < 2 * kLittle;
            extent.even = extent.even && straight && as_it_is && !are_apart(left, first_x) && !are_apart(top, first_y);
            if ((right - left) * (bottom - top) <= largest) continue;
            largest = (right - left) * (bottom - top);
            extent.grid_x = left;
            extent.grid_y = top;
        }
    }
    return extent;
}

void Graphics::add_covers(const Recording& recording, const Rectangle& part, std::vector<uint32_t>& colours) const {
    constexpr float kLittle = 1;  // scripts often count the last pixel, or leave it out
    for (uint32_t i = recording.first; i < recording.first + recording.count; i++) {
        const Command& kept = recorded_[i];
        const State& state = kept.state;
        if (kept.kind != Command::kQuads || state.target != recording.target || state.shader >= 0 || !state.blending) continue;
        if (state.factors[0] != gl::kSourceAlpha || state.factors[1] != gl::kOneMinusSourceAlpha) continue;
        const float* const world = matrices_[state.matrices].world.at;
        const Texture& texture = textures_[index(state.textures[0])];
        const Vertex* const end = vertices_.data() + kept.first + kept.count;
        for (const Vertex* corner = vertices_.data() + kept.first; corner < end; corner += 4) {
            const auto is_even = [&](const Vertex& one) { return one.colour == corner->colour && one.u == texture.white_u && one.v == texture.white_v; };
            if (corner->colour >> 24 == 0 || !std::all_of(corner, corner + 4, is_even)) continue;
            const float left = corner[0].x * world[0] + corner[0].y * world[4] + world[12], top = corner[0].x * world[1] + corner[0].y * world[5] + world[13];
            const float right = corner[2].x * world[0] + corner[2].y * world[4] + world[12], bottom = corner[2].x * world[1] + corner[2].y * world[5] + world[13];
            if (left <= part.left + kLittle && top <= part.top + kLittle && right >= part.right - kLittle && bottom >= part.bottom - kLittle) colours.push_back(corner->colour);
        }
    }
}

Graphics::Mark Graphics::mark_of(const Recording& recording, double left, double top) const {
    Mark mark;
    const auto add = [&](uint64_t number) { add_to(mark.sum, number); };
    for (uint32_t i = recording.first, stop = end_of(recording); i < stop; i++) {
        const Command& kept = recorded_[i];
        if (kept.kind != Command::kQuads || kept.state.target != recording.target) continue;
        const float* const world = matrices_[kept.state.matrices].world.at;
        add(static_cast<uint64_t>(kept.state.textures[0]));
        for (const Vertex *corner = vertices_.data() + kept.first, *const end = corner + kept.count; corner < end; corner++) {
            const double x = corner->x * world[0] + corner->y * world[4] + world[12] - left, y = corner->x * world[1] + corner->y * world[5] + world[13] - top;
            uint32_t from[2];
            std::memcpy(from, &corner->u, sizeof from);
            add(static_cast<uint64_t>(from[0]) << 32 | from[1]);
            add(static_cast<uint64_t>(std::lround(x) + 4096) << 32 | static_cast<uint32_t>(std::lround(y) + 4096));
            mark.plain = mark.plain && corner->colour == 0xffffffff;
        }
    }
    return mark;
}

uint64_t Graphics::sum_of_uniform(size_t number, uint32_t place, size_t count) const {
    Sum& kept = uniform_sums_[number % std::size(uniform_sums_)];
    if (kept.submit != submits_ || kept.place != place) {
        kept = {submits_, place, 1};
        for (size_t part = 0; part < count; part++) add_to(kept.sum, uniform_values_[place + part]);
    }
    return kept.sum;
}

uint64_t Graphics::picture_of(const Recording& recording, double left, double top) const {
    constexpr size_t kLong = 16;
    uint64_t sum = 1;
    const auto add = [&](uint64_t number) { add_to(sum, number); };
    const auto add_two = [&](uint32_t one, uint32_t other) { add(static_cast<uint64_t>(one) << 32 | other); };
    for (uint32_t i = recording.first, stop = end_of(recording); i < stop; i++) {
        const Command& kept = recorded_[i];
        const State& state = kept.state;
        if (kept.kind == Command::kDone) continue;
        if (state.target != recording.target) return 0;
        if (kept.kind == Command::kClear) continue;  // draw_recording() leaves it out
        if ((kept.kind != Command::kQuads && kept.kind != Command::kLines) || !have_same_view(state.matrices, recording.matrices)) return 0;
        const Shader* const shader = state.shader < 0 ? nullptr : &shaders_[index(state.shader)];
        const size_t stages = shader ? std::max<size_t>(shader->samplers.size(), 1) : 1;
        for (size_t stage = 0; stage < stages; stage++) {
            if (textures_[index(state.textures[stage])].framebuffer) return 0;
            add(static_cast<uint64_t>(number_of(state.textures[stage])));
        }
        add_two(static_cast<uint32_t>(state.shader), state.sampling);
        add_two(static_cast<uint32_t>(kept.kind), state.blending);
        add_two(state.factors[0], state.factors[1]);
        for (size_t number = 0; shader && number < shader->uniforms.size(); number++) {
            const uint32_t place = uniform_places_[state.uniforms + number];
            const size_t count = shader->uniforms[number].count();
            if (count >= kLong) add(sum_of_uniform(number, place, count));
            else for (size_t part = 0; part < count; part++) add(uniform_values_[place + part]);
        }
        const float* const world = matrices_[state.matrices].world.at;
        for (const Vertex *corner = vertices_.data() + kept.first, *const end = corner + kept.count; corner < end; corner++) {
            const double x = corner->x * world[0] + corner->y * world[4] + world[12] - left, y = corner->x * world[1] + corner->y * world[5] + world[13] - top;
            constexpr double kFine = 256;  // no smaller part of a pixel can be seen
            add_two(static_cast<uint32_t>(std::lround(x * kFine)), static_cast<uint32_t>(std::lround(y * kFine)));
            uint32_t from[2];
            std::memcpy(from, &corner->u, sizeof from);
            add_two(from[0], from[1]);
            add(corner->colour);
        }
    }
    return std::max<uint64_t>(sum, 1);
}

}  // namespace beyond
