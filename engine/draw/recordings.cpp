// The part of Graphics that keeps what is drawn for later.
#include <algorithm>
#include <cstring>

#include "draw/graphics.h"

namespace beyond {

void Graphics::begin_recording() {
    if (matrices_changed_) note_matrices();
    recordings_.push_back({static_cast<uint32_t>(recorded_.size()), 0, state_.matrices, state_.target});
    barrier_ = recorded_.size();
    if (recorded_.empty()) free_spares_ = spare_surfaces_.size();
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
    recorded_.clear();
    free_spares_ = spare_surfaces_.size();
}

void Graphics::draw_recording(const Recording& recording, const Retouch& retouch) {
    if (matrices_changed_) note_matrices();
    const uint32_t present = state_.matrices;
    const auto same_view = [&](const Matrices& a, const Matrices& b) {
        return std::memcmp(&a.view, &b.view, sizeof a.view) == 0 && std::memcmp(&a.projection, &b.projection, sizeof a.projection) == 0;
    };
    for (uint32_t i = recording.first; i < recording.first + recording.count; i++) {
        Command& kept = recorded_[i];
        if (kept.kind == Command::kDone) continue;
        if (kept.state.target != recording.target) {
            // What it draws somewhere else is needed only once.
            commands_.push_back(kept);
            kept.kind = Command::kDone;
            continue;
        }
        if (kept.kind == Command::kClear || (retouch.only_covering && kept.state.factors[1] == gl::kOne)) continue;
        Command command = kept;
        State& state = command.state;
        state.target = state_.target;
        state.port = state_.port;
        state.clip = state_.clip;
        state.writes = state_.writes;
        state.mark = state_.mark;
        if (retouch.blending == Retouch::kNew) {
            state.blending = state_.blending;
            std::copy_n(state_.factors, 4, state.factors);
        } else if (retouch.blending == Retouch::kNewAlpha) {
            std::copy_n(state_.factors + 2, 2, state.factors + 2);
        }
        if (same_view(matrices_[state.matrices], matrices_[recording.matrices])) {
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
    for (uint32_t i = recording.first; i < recording.first + recording.count; i++) {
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

}  // namespace beyond
