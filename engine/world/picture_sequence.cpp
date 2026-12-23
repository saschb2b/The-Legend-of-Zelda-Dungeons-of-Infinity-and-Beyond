// The sequences on layers: the title and the game over screen. World moves them on, here the pictures of one moment are drawn.
#include <algorithm>
#include <cmath>
#include <string_view>

#include "world/picture.h"
#include "world/world.h"

namespace beyond {

namespace {

using Key = Game::Key;
using Track = Game::Track;

const Track* find_track(const Track& of, std::string_view name) {
    for (const Track& track : of.tracks) {
        if (track.name == name && !track.keys.empty()) return &track;
    }
    return nullptr;
}

const Game::Channel* find_channel(const Key& key, int number) {
    for (const Game::Channel& channel : key.channels) {
        if (channel.number == number) return &channel;
    }
    return nullptr;
}

// The two keys around a time and how far it is from the first to the second. Before the first and after the last key the same
// one twice.
struct Between {
    const Key* first;
    const Key* second;
    float part;
};
Between find_keys(const Track& track, float time) {
    size_t next = 0;
    while (next < track.keys.size() && track.keys[next].time <= time) next++;
    const Key& second = track.keys[std::min(next, track.keys.size() - 1)];
    const Key& first = track.keys[next > 0 ? next - 1 : 0];
    const float length = second.time - first.time;
    return {&first, &second, length > 0 && track.interpolation == 1 ? (time - first.time) / length : 0.0f};
}

float number_at(const Track* track, int channel, float time, float otherwise) {
    if (!track) return otherwise;
    const Between keys = find_keys(*track, time);
    const Game::Channel* first = find_channel(*keys.first, channel);
    const Game::Channel* second = find_channel(*keys.second, channel);
    if (!first || !second) return otherwise;
    return first->real + (second->real - first->real) * keys.part;
}

struct Tint {
    int colour = 0xffffff;
    double alpha = 1;
};
Tint tint_at(const Track* track, float time) {
    if (!track) return {};
    const Between keys = find_keys(*track, time);
    const Game::Channel* first = find_channel(*keys.first, 0);
    const Game::Channel* second = find_channel(*keys.second, 0);
    if (!first || !second) return {};
    float parts[4];  // red, green, blue, alpha
    for (int i = 0; i < 4; i++) {
        const float from = static_cast<float>(first->colour >> (8 * i) & 0xff), to = static_cast<float>(second->colour >> (8 * i) & 0xff);
        parts[i] = from + (to - from) * keys.part;
    }
    return {static_cast<int>(parts[0]) | static_cast<int>(parts[1]) << 8 | static_cast<int>(parts[2]) << 16, parts[3] / 255.0};
}

// How far the pictures of a sprite have gone since the key began, in frames of the sequence at the full speed: the area under
// the line that its speed makes.
float run_since(const Track* speed, float start, float time) {
    if (!speed) return time - start;
    float sum = 0, from = start;
    for (const Key& key : speed->keys) {
        const float to = std::min(key.time, time);
        if (to <= from) continue;
        sum += (number_at(speed, 0, from, 1) + number_at(speed, 0, to, 1)) / 2 * (to - from);
        from = to;
    }
    return sum + number_at(speed, 0, from, 1) * (time - from);
}

}  // namespace

// The tracks lie in the file from the nearest to the farthest. This game never turns or scales a whole sequence.
void Picture::draw_sequence(const Layer& layer, const SequenceThing& thing) {
    if (thing.sequence < 0 || static_cast<size_t>(thing.sequence) >= world_.game.sequences.size()) return;
    const Game::Sequence& sequence = world_.game.sequences[static_cast<size_t>(thing.sequence)];
    // One that has finished goes on to show its last frame. Keys that last until the end would be over at the end itself.
    const float time = std::min(static_cast<float>(thing.time), std::nextafter(sequence.length, 0.0f));
    const float x = layer.x + thing.x - static_cast<float>(sequence.origin_x);
    const float y = layer.y + thing.y - static_cast<float>(sequence.origin_y);
    for (auto track = sequence.tracks.rbegin(); track != sequence.tracks.rend(); ++track) {
        if (track->kind != Track::kGraphic) continue;
        for (const Key& key : track->keys) {
            const Game::Channel* channel = find_channel(key, 0);
            if (!channel || key.disabled || time < key.time || time >= key.time + key.length) continue;
            const SpriteFacts* sprite = world_.sprites.find(channel->asset);
            if (!sprite) continue;
            const Track* position = find_track(*track, "position");
            const Track* scale = find_track(*track, "scale");
            const Track* origin = find_track(*track, "origin");
            const Tint tint = tint_at(find_track(*track, "blend_multiply"), time);
            const float picture = run_since(find_track(*track, "image_speed"), key.time, time) * sprite->speed / sequence.speed;
            drawing_.sprite_around(channel->asset, picture, x + number_at(position, 0, time, 0), y + number_at(position, 1, time, 0),
                                   number_at(origin, 0, time, 0), number_at(origin, 1, time, 0), number_at(scale, 0, time, 1),
                                   number_at(scale, 1, time, 1), number_at(find_track(*track, "rotation"), 0, time, 0), tint.colour,
                                   tint.alpha);
        }
    }
}

}  // namespace beyond
