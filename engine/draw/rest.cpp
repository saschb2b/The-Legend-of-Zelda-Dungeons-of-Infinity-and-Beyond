// The part of Graphics that draws the last part of a picture once more.
#include "draw/graphics.h"

namespace beyond {

void Graphics::keep_rest() {
    rest_.clear();
    rest_goes_ = kIsBeingDrawn;
    rest_from_ = barrier_ = commands_.size();
}

void Graphics::add_to_rest() {
    rest_.insert(rest_.end(), commands_.begin() + static_cast<ptrdiff_t>(rest_from_), commands_.end());
    rest_from_ = 0;
}

void Graphics::end_rest() {
    if (rest_goes_ != kIsBeingDrawn) return;
    submit();
    rest_goes_ = kIsKept;
}

void Graphics::tie(const Shift& by) {
    ties_.push_back(by);
    tie_ = static_cast<int>(ties_.size());
    barrier_ = noted().size();
}

void Graphics::untie() {
    tie_ = 0;
    barrier_ = noted().size();
}

// What is painted on a surface for it stays where it is.
void Graphics::move_tied() {
    for (Command& command : commands_) {
        if (command.tie == 0 || command.state.target != 0) continue;
        const Shift& by = ties_[index(command.tie - 1)];
        for (Area* const area : {&command.state.port, &command.state.clip}) {
            area->x += by.across;
            area->y += by.down;
        }
    }
}

void Graphics::draw_rest(const std::vector<Shift>& ties) {
    if (ties.size() == ties_.size()) ties_ = ties;
    commands_.insert(commands_.end(), rest_.begin(), rest_.end());
    barrier_ = commands_.size();
}

void Graphics::forget_rest() {
    ties_.clear();
    tie_ = 0;
    if (rest_goes_ == kNoRest) return;
    rest_goes_ = kNoRest;
    rest_.clear();
    release_recordings();
    submit();
}

size_t Graphics::rest_memory() const {
    return (rest_.size() + recorded_.size()) * sizeof(Command) + used_ * sizeof(Vertex) + matrices_.size() * sizeof(Matrices) +
           (uniform_values_.size() + uniform_places_.size()) * sizeof(uint32_t);
}

}  // namespace beyond
