// What one sees of the thin lines that glow in an upper storey (StoreyMason::glow) from one place of the game's camera: how long each piece of them is that hangs
// together in the picture. What is drawn later lies over what was drawn before it, as in the game. Of one that is as thin everywhere as where it runs out one sees nothing.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/camera.h"
#include "view/solids.h"
#include "view/upper_storey.h"

namespace beyond {

struct Glint {
    double x = 0, y = 0;     // its middle in the picture, in pixels of the game's
    double wide = 0;         // from one end of it to the other
    bool is_whole = true;    // It does not end at the edge of the picture, where it goes on outside.
};

inline std::vector<Glint> glints(const std::vector<Corner>& corners, double left, double top) {
    struct InPicture {
        double x, y;
    };
    struct Face {
        InPicture at[4];
        double left, top, right, bottom;
    };
    constexpr double kStep = 0.5, kTogether = 2, kEdge = 1, kThin = 0.2;  // the last: what is thinner than that is not even one pixel of a screen with 1280 of them
    TiltedCamera camera;
    camera.aim(1);
    camera.look_at(left, top);
    const double eye_y = static_cast<double>(camera.eye().y), eye_z = static_cast<double>(camera.eye().z);
    std::vector<Face> faces;
    std::vector<size_t> lines;
    for (size_t i = 0; i + 3 < corners.size(); i += 4) {
        Face face{{}, 1e9, 1e9, -1e9, -1e9};
        bool is_before = true;  // the eye
        for (size_t k = 0; k < 4; k++) {
            const double x = static_cast<double>(corners[i + k].x), y = static_cast<double>(corners[i + k].y), z = static_cast<double>(corners[i + k].z);
            is_before = is_before && (eye_y - y) * camera.sine() + (eye_z - z) * camera.cosine() > 30;
            const TiltedCamera::Point at = camera.project(x, y, z);
            face.at[k] = {at.x, at.y};
            face.left = std::min(face.left, at.x), face.right = std::max(face.right, at.x), face.top = std::min(face.top, at.y), face.bottom = std::max(face.bottom, at.y);
        }
        if (!is_before || face.right < 0 || face.bottom < 0 || face.left > TiltedCamera::kWidth || face.top > TiltedCamera::kHeight) continue;
        const uint32_t colour = corners[i].colour >> 24;
        if ((colour & 31) == Matter::kFire && (colour & kBeats) && !(colour & kSteady)) lines.push_back(faces.size());
        faces.push_back(face);
    }
    const auto covers = [](const Face& face, const InPicture& at) {
        if (at.x < face.left || at.x > face.right || at.y < face.top || at.y > face.bottom) return false;
        for (int half = 0; half < 2; half++) {
            const InPicture &a = face.at[0], &b = face.at[half + 1], &c = face.at[half + 2];
            const double one = (b.x - a.x) * (at.y - a.y) - (b.y - a.y) * (at.x - a.x), two = (c.x - b.x) * (at.y - b.y) - (c.y - b.y) * (at.x - b.x), three = (a.x - c.x) * (at.y - c.y) - (a.y - c.y) * (at.x - c.x);
            if ((one >= 0 && two >= 0 && three >= 0) || (one <= 0 && two <= 0 && three <= 0)) return true;
        }
        return false;
    };
    // Along the middle of each line, from the end that comes first to the other one: 0 and 1 are there, and 2 and 3 around the face.
    std::vector<InPicture> seen;
    std::vector<bool> shows;
    for (const size_t line : lines) {
        const Face& face = faces[line];
        const InPicture from{(face.at[0].x + face.at[1].x) / 2, (face.at[0].y + face.at[1].y) / 2}, to{(face.at[2].x + face.at[3].x) / 2, (face.at[2].y + face.at[3].y) / 2};
        const double upper = std::hypot(face.at[1].x - face.at[0].x, face.at[1].y - face.at[0].y), lower = std::hypot(face.at[2].x - face.at[3].x, face.at[2].y - face.at[3].y);
        const int count = std::max(static_cast<int>(std::ceil(std::hypot(to.x - from.x, to.y - from.y) / kStep)), 1);
        for (int k = 0; k < count; k++) {
            const double part = (k + 0.5) / count;
            const double wide = upper + (lower - upper) * part;
            const InPicture at{from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part};
            if (at.x < 0 || at.y < 0 || at.x > TiltedCamera::kWidth || at.y > TiltedCamera::kHeight) continue;
            bool is_open = true;
            for (size_t later = line + 1; later < faces.size() && is_open; later++) is_open = !covers(faces[later], at);
            if (is_open) seen.push_back(at), shows.push_back(wide > kThin);
        }
    }
    std::vector<Glint> all;
    std::vector<char> is_taken(seen.size());
    for (size_t i = 0; i < seen.size(); i++) {
        if (is_taken[i]) continue;
        std::vector<size_t> piece{i};
        is_taken[i] = 1;
        for (size_t k = 0; k < piece.size(); k++) {
            for (size_t j = 0; j < seen.size(); j++) {
                if (is_taken[j] || std::hypot(seen[j].x - seen[piece[k]].x, seen[j].y - seen[piece[k]].y) > kTogether) continue;
                is_taken[j] = 1, piece.push_back(j);
            }
        }
        if (std::none_of(piece.begin(), piece.end(), [&](size_t a) { return shows[a]; })) continue;
        Glint glint;
        for (const size_t a : piece) {
            const InPicture& at = seen[a];
            glint.x += at.x / static_cast<double>(piece.size()), glint.y += at.y / static_cast<double>(piece.size());
            glint.is_whole = glint.is_whole && at.x > kEdge && at.y > kEdge && at.x < TiltedCamera::kWidth - kEdge && at.y < TiltedCamera::kHeight - kEdge;
            for (const size_t b : piece) glint.wide = std::max(glint.wide, std::hypot(seen[b].x - at.x, seen[b].y - at.y));
        }
        all.push_back(glint);
    }
    return all;
}

}  // namespace beyond
