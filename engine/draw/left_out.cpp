// The part of Graphics that leaves out what nobody sees.
//
// submit() knows all passes that come next. choose_passes() goes through them from the last one to the first and finds out which of them somebody needs:
// those on a surface that stays, those that such a one draws with, and so on. The others are put aside with everything that was noted down with them, and
// kept until the end of the next picture. Whoever needs one of them by then gets it from catch_up(), in the old order and before anything newer.
//
// Every pass has a number, and so has every change of a texture. So it is known whether a pass still finds all as it was. If it does not, or if it begins
// with an older picture that is gone, then what it draws has no echoes of it, and when somebody looks at that has_missed() says so.
#include <algorithm>
#include <iterator>
#include <utility>

#include "draw/graphics.h"

namespace beyond {

const uint32_t Graphics::kEchoes = 4;

void Graphics::begin_picture(Seen seen) {
    send_held();
    watches_ = true;
    audience_ = seen;
    picture_++;
    began_ = serial_;
    textures_[0].is_covered = true;  // Every picture covers the window, because nobody knows what is left there after it has been shown.
    echoes_.clear();
    const auto old = std::stable_partition(left_out_.begin(), left_out_.end(), [&](const LeftOut& one) { return one.picture + 1 >= picture_; });
    for (auto one = old; one != left_out_.end(); ++one) {
        for (const Pass& pass : one->passes) {
            uint32_t& forgotten = textures_[index(pass.target)].forgotten;
            if (!pass.is_drawn) forgotten = std::max(forgotten, pass.serial);
        }
    }
    std::move(old, left_out_.end(), std::back_inserter(spare_left_out_));
    left_out_.erase(old, left_out_.end());
    // What was removed in a picture could still be needed by that one and by the one before.
    delete_removed(std::stable_partition(later_.begin(), later_.end(), [&](const Removed& one) { return one.picture + 2 > picture_; }));
}

void Graphics::delete_removed(std::vector<Removed>::iterator from) {
    for (auto one = from; one != later_.end(); ++one) {
        if (one->buffer) delete_buffer(one->buffer);
        else delete_texture(one->slot);
    }
    later_.erase(from, later_.end());
}

void Graphics::set_fleeting(int surface, bool covers) {
    if (!is_surface(surface)) return;
    Texture& texture = textures_[slot_of(surface)];
    texture.is_fleeting = true;
    texture.is_covered = covers;
}

void Graphics::let_go(int surface) {
    Texture& texture = textures_[slot_of(surface)];
    texture.left_out = texture.changed;
    texture.echoes = kAll;
}

// --- Which ones ------------------------------------------------------------------------------------------------------

// Whether nothing is left on the target after this one
bool Graphics::is_cleared(const Command& command) const {
    const State& state = command.state;
    if (command.kind != Command::kClear || state.writes != 15) return false;
    const Area& part = state.clip;
    const Texture& target = textures_[index(state.target)];
    const int width = state.target ? target.width : window_width_, height = state.target ? target.height : window_height_;
    return part.width == 0 || (part.x <= 0 && part.y <= 0 && part.x + part.width >= width && part.y + part.height >= height);
}

// Whoever draws with the depths of a surface needs that.
int Graphics::drawn_as(int slot) const {
    const Texture& texture = textures_[index(slot)];
    return texture.depths_of ? texture.depths_of : slot;
}

// Counts them, and finds those that begin a surface anew and those that draw with one of the last picture.
void Graphics::begin_passes() {
    for (Pass& pass : passes_) {
        pass.serial = ++serial_;
        for (uint32_t i = 0; i < pass.count; i++) {
            const Command& command = commands_[pass.first + i];
            if (command.is_clearing()) continue;
            for (const int texture : command.state.textures) {
                const int slot = drawn_as(texture);
                const Texture& from = textures_[index(slot)];
                if (from.is_fleeting && from.begun != picture_ && std::find(echoes_.begin(), echoes_.end(), slot) == echoes_.end()) echoes_.push_back(slot);
            }
        }
        Texture& target = textures_[index(pass.target)];
        const bool is_first = std::exchange(target.begun, picture_) != picture_;
        pass.begins_anew = is_cleared(commands_[pass.first]) || (is_first && target.is_covered);
    }
}

// Finds out whether somebody needs this pass. Then it needs what it draws with itself, and what lies on its target already.
void Graphics::ask(Pass& pass, const std::vector<Command>& commands) {
    pass.is_wanted = needed_[index(pass.target)] != 0;
    if (!pass.is_wanted) return;
    if (pass.begins_anew) needed_[index(pass.target)] = 0;
    for (uint32_t i = 0; i < pass.count; i++) {
        const Command& command = commands[pass.first + i];
        if (command.is_clearing()) continue;
        for (const int texture : command.state.textures) {
            const int slot = drawn_as(texture);
            if (textures_[index(slot)].framebuffer) needed_[index(slot)] = 1;
        }
    }
}

void Graphics::choose_passes() {
    begin_passes();
    // While something is being recorded, what was noted down has to stay where it is. That is rare, so nothing is left out then.
    const bool are_all = audience_ == Seen::kWhole || !recorded_.empty() || !recordings_.empty() || rest_goes_ != kNoRest;
    needed_.assign(textures_.size(), 0);
    for (const Pass& pass : passes_) {
        const size_t target = index(pass.target);
        const bool is_removed = std::find(spare_surfaces_.begin(), spare_surfaces_.end(), target) != spare_surfaces_.end();
        if (are_all || (target != 0 && !textures_[target].is_fleeting && !is_removed)) needed_[target] = 1;
    }
    if (audience_ == Seen::kSoon) {
        for (const int slot : echoes_) needed_[index(slot)] = 1;
    }
    for (auto pass = passes_.rbegin(); pass != passes_.rend(); ++pass) ask(*pass, commands_);
    catch_up();
    size_t count = 0;
    for (size_t i = 0; i < passes_.size(); i++) {
        Pass& pass = passes_[i];
        if (pass.is_wanted) {
            note_drawn(pass, commands_, began_);
        } else {
            put_aside(pass, aside_);
            Texture& target = textures_[index(pass.target)];
            target.left_out = pass.serial;
            if (!is_new(pass)) continue;
            target.echoes = 0;  // It is only drawn to see how that goes. Nobody can use what lies there now.
        }
        passes_[count++] = pass;
    }
    passes_.resize(count);
}

// Whether the graphics chip has never drawn in one of the ways that this pass has. The first of each kind is not left out. So if something is wrong with
// it, a run in which nobody looks at anything shows that, too.
bool Graphics::is_new(const Pass& pass) {
    bool is_one = false;
    for (uint32_t i = 0; i < pass.count; i++) is_one = is_new(commands_[pass.first + i]) || is_one;
    return is_one;
}

// The same for one of them. It is new only once.
bool Graphics::is_new(const Command& command) {
    const State& state = command.state;
    const Texture& target = textures_[index(state.target)];
    const uint32_t ways[] = {command.kind, static_cast<uint32_t>(state.shader), state.blending, state.factors[0], state.factors[1], state.factors[2], state.factors[3],
                             state.writes, state.depth, state.target == 0 ? 0u : target.small ? 1u : target.bright ? 2u : 3u};
    uint64_t kind = 0;
    for (const uint32_t way : ways) kind = (kind ^ way) * 0x100000001b3;
    const auto place = std::lower_bound(tried_.begin(), tried_.end(), kind);
    if (place != tried_.end() && *place == kind) return false;
    tried_.insert(place, kind);
    return true;
}

// It is on its target from now on, with something of so many pictures before it. `began` is the last pass of the picture before.
void Graphics::note_drawn(Pass& pass, const std::vector<Command>& commands, uint32_t began) {
    Texture& target = textures_[index(pass.target)];
    uint32_t echoes = pass.begins_anew ? kAll : target.echoes;
    for (uint32_t i = 0; i < pass.count; i++) {
        const Command& command = commands[pass.first + i];
        if (command.is_clearing()) continue;
        for (const int texture : command.state.textures) {
            const int slot = drawn_as(texture);
            if (slot == 0) continue;  // none
            const Texture& from = textures_[index(slot)];
            const bool is_echo = from.is_fleeting && from.changed <= began && from.echoes != kAll;
            if (from.changed > pass.serial) echoes = 0;  // It does not look any more as it did.
            else if (from.framebuffer) echoes = std::min(echoes, from.echoes + is_echo);
        }
    }
    target.changed = pass.serial;
    target.echoes = echoes;
    pass.is_drawn = true;
    const bool is_seen = pass.target == 0 ? audience_ == Seen::kWhole : !target.is_fleeting;
    has_missed_ = has_missed_ || (is_seen && echoes < kEchoes);
}

// --- Those that wait -------------------------------------------------------------------------------------------------

// A block that gets other corners later gets another buffer for them, so the old one is still there (fill).
void Graphics::put_aside(Pass pass, LeftOut& to) const {
    const uint32_t first = std::exchange(pass.first, static_cast<uint32_t>(to.commands.size()));
    if (to.blocks.empty()) to.blocks.emplace_back();  // 0 is none
    for (uint32_t i = 0; i < pass.count; i++) {
        Command command = commands_[first + i];
        if (command.kind == Command::kBlock) {
            const Block& block = blocks_[index(command.block)];
            if (to.blocks.back().buffer != block.buffer) {
                to.blocks.emplace_back();
                to.blocks.back().buffer = block.buffer;
                to.blocks.back().solid = block.solid;
                to.blocks.back().order = block.order;
                to.blocks.back().firsts = block.firsts;
            }
            command.block = static_cast<int>(to.blocks.size() - 1);
        }
        to.commands.push_back(command);
    }
    to.passes.push_back(pass);
}

// Those of another submit in place of the present ones, and back
void Graphics::exchange_lists(LeftOut& with) {
    commands_.swap(with.commands);
    blocks_.swap(with.blocks);
    vertices_.swap(with.vertices);
    matrices_.swap(with.matrices);
    uniform_values_.swap(with.uniform_values);
    uniform_places_.swap(with.uniform_places);
    std::swap(used_, with.used);
}

// Comes when the present lists begin anew. What was put aside takes them along and leaves its own, which are empty.
void Graphics::keep_aside() {
    if (aside_.passes.empty()) return;
    aside_.picture = picture_;
    aside_.began = began_;
    aside_.used = used_;
    aside_.vertices.swap(vertices_);
    aside_.uniform_values.swap(uniform_values_);
    aside_.uniform_places.swap(uniform_places_);
    aside_.matrices.swap(matrices_);
    matrices_.clear();
    if (!aside_.matrices.empty()) matrices_.push_back(aside_.matrices.back());
    left_out_.push_back(std::exchange(aside_, {}));
    if (spare_left_out_.empty()) return;
    aside_ = std::move(spare_left_out_.back());
    spare_left_out_.pop_back();
    aside_.passes.clear();
    aside_.commands.clear();
    aside_.blocks.clear();
}

// Draws what was left out before, as far as needed_ asks for it.
void Graphics::catch_up() {
    bool lacks = false;
    for (size_t slot = 0; slot < needed_.size(); slot++) lacks = lacks || (needed_[slot] && textures_[slot].is_stale());
    if (!lacks) return;
    for (auto from = left_out_.rbegin(); from != left_out_.rend(); ++from) {
        for (auto pass = from->passes.rbegin(); pass != from->passes.rend(); ++pass) {
            pass->is_wanted = false;
            if (!pass->is_drawn && textures_[index(pass->target)].changed < pass->serial) ask(*pass, from->commands);  // or what lies there now is newer
        }
    }
    for (size_t slot = 0; slot < needed_.size(); slot++) {
        Texture& texture = textures_[slot];
        if (needed_[slot] && texture.forgotten > texture.changed) texture.echoes = 0;
    }
    for (LeftOut& from : left_out_) draw_left_out(from);
}

// Those of its passes that are wanted
void Graphics::draw_left_out(LeftOut& from) {
    std::vector<Pass> present;
    present.swap(passes_);
    for (Pass& pass : from.passes) {
        if (!std::exchange(pass.is_wanted, false)) continue;
        note_drawn(pass, from.commands, from.began);
        passes_.push_back(pass);
    }
    if (!passes_.empty()) {
        const uint32_t number = begin_older();
        exchange_lists(from);
        send_passes();
        exchange_lists(from);
        submits_ = number;
    }
    passes_.swap(present);
}

void Graphics::draw_last() {
    draw_after_all(0);
    has_missed_ = has_missed_ || textures_[0].echoes < kEchoes;
}

// Before somebody reads its pixels
void Graphics::draw_after_all(size_t slot) {
    if (!textures_[slot].is_stale()) return;
    needed_.assign(textures_.size(), 0);
    needed_[slot] = 1;
    catch_up();
}

}  // namespace beyond
