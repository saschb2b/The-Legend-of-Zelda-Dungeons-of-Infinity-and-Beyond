#include "view/shown_before.h"

#include <algorithm>
#include <cmath>

#include "view/shown_part.h"

namespace beyond {

void ShownBefore::clear() {
    begin();
    last_shown_.clear();
    last_pieces_.clear();
    particles_.clear();
    were_.clear();
    are_.clear();
    from_.clear();
}

void ShownBefore::begin() {
    std::swap(shown_, last_shown_);
    std::swap(pieces_, last_pieces_);
    shown_.clear();
    pieces_.clear();
}

void ShownBefore::tag(int id, size_t count, std::vector<Tag>& tags) {
    int number = 0;
    // Nobody of the game shows something more than once.
    if (!tags.empty() && tags.back().id == id) number = tags.back().number + 1;
    while (tags.size() < count) tags.push_back({id, number++});
}

void ShownBefore::belongs(int id, const std::vector<Particle>& shown, const std::vector<Piece>& pieces) {
    tag(id, shown.size(), shown_);
    tag(id, pieces.size(), pieces_);
}

size_t ShownBefore::find(const Tag& tag, size_t at, const std::vector<Tag>& tags) {
    if (tag.id == kNobody) return tags.size();
    const auto is_it = [&](const Tag& one) { return one.id == tag.id && one.number == tag.number; };
    if (at < tags.size() && is_it(tags[at])) return at;
    return static_cast<size_t>(std::find_if(tags.begin(), tags.end(), is_it) - tags.begin());
}

void ShownBefore::learn(std::vector<Particle>& shown, const std::vector<Piece>& pieces, int passed) {
    passed_ = std::max(passed, 1);
    const float steps = static_cast<float>(passed_);
    for (size_t i = 0; i < shown.size() && i < shown_.size(); i++) {
        Particle& now = shown[i];
        if (now.goes) continue;
        const size_t before = find(shown_[i], i, last_shown_);
        if (before >= particles_.size()) continue;
        const Particle& last = particles_[before];
        const float x = now.x - last.x, y = now.y - last.y, z = now.z - last.z;
        if (last.shape != now.shape || last.light != now.light || std::hypot(x, y, z) > kFurthestStep * steps) continue;
        now.came_x = x / steps;
        now.came_y = y / steps;
        now.came_z = z / steps;
    }
    particles_ = shown;
    std::swap(were_, are_);
    are_ = pieces;
    from_.assign(pieces.size(), -1);
    for (size_t i = 0; i < pieces.size() && i < pieces_.size(); i++) {
        const size_t before = find(pieces_[i], i, last_pieces_);
        if (before >= were_.size()) continue;
        const Piece::Point &a = were_[before].points[0], &b = pieces[i].points[0];
        if (std::hypot(a.x - b.x, a.y - b.y, a.z - b.z) <= kFurthestStep * steps) from_[i] = static_cast<int>(before);
    }
}

ShownBefore::Piece ShownBefore::before(const Piece& piece, size_t number, float steps) const {
    if (number >= from_.size() || from_[number] < 0) return piece;
    const Piece& last = were_[static_cast<size_t>(from_[number])];
    const float part = steps / static_cast<float>(passed_);
    Piece past = piece;
    for (int i = 0; i < 4; i++) {
        past.points[i].x += (last.points[i].x - piece.points[i].x) * part;
        past.points[i].y += (last.points[i].y - piece.points[i].y) * part;
        past.points[i].z += (last.points[i].z - piece.points[i].z) * part;
    }
    return past;
}

size_t ShownBefore::memory() const {
    return (shown_.size() + last_shown_.size() + pieces_.size() + last_pieces_.size()) * sizeof(Tag) + particles_.size() * sizeof(Particle) +
        (were_.size() + are_.size()) * sizeof(Piece) + from_.size() * sizeof(int);
}

}  // namespace beyond
