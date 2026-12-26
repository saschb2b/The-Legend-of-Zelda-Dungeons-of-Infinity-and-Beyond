// Effects in a picture between two steps of the game (between.h). What flies knows how far it came in the last one, and how old it was. A band ends
// where its thing is.
#include "view/effects.h"

namespace beyond {

void Effects::keep(bool on) {
    if (!on && keeps_) before_.clear();
    keeps_ = on;
}

void Effects::look_back(float early) {
    storm_.look_back(early);
    is_back_ = early > 0 && keeps_;
    if (!is_back_) return;
    back_.particles.clear();
    back_.shown.clear();
    back_.pieces.clear();
    for (const Particle& particle : particles_.all()) back_.particles.push_back(particle.before(early));
    for (const Particle& particle : shown_) back_.shown.push_back(particle.before(early));
    const auto add = [&](size_t from, size_t to) {
        for (size_t i = from; i < to; i++) back_.pieces.push_back(before_.before(pieces_[i], i, early));
    };
    add(0, first_band_);
    bands_.cut(early, back_.pieces);
    add(after_bands_, pieces_.size());
}

size_t Effects::memory() const {
    return before_.memory() + (back_.particles.size() + back_.shown.size()) * sizeof(Particle) + back_.pieces.size() * sizeof(ParticleDrawing::Piece);
}

}  // namespace beyond
