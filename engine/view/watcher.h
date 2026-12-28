// Who stands behind a window of the fortress while it flashes far away (Opening::haunted): one sees his head and two horns through the glass. He never comes in, and the
// game knows nothing of him.
//
// In every flash he is at one window only, or two of him would be a pair of ornaments. It is one in the north whose glass the picture shows as far up as his horns reach.
// Where it ends below their tips he stands lower, and where that is not enough he stays away: without them he would be a bell.
//
// Plain numbers, so it can be tested by itself.
#pragma once

namespace beyond {

class Rare;
class TiltedCamera;
struct RoomWindow;
struct Sunlight;

class Watcher {
public:
    // Before a picture: the storm far away and how bright it is now, the windows of the room where that has begun, and what looks at them.
    void update(const Rare& storm, float flash, const Sunlight& light, const TiltedCamera& camera);
    // How much one sees of him in this room, from 0 to 1, and in one of its windows
    float seen(int room) const { return room == room_ ? seen_ : 0; }
    float seen(int room, const RoomWindow& window) const;
    float lower() const { return lower_; }  // so far below his usual place he stands
    int window() const { return window_; }  // the place of his among Sunlight::panes, or -1

private:
    void come(int storm, const Sunlight& light, const TiltedCamera& camera);
    bool is_his(const RoomWindow& window) const;

    bool has_chosen_ = false, comes_ = false;  // for this flash
    int room_ = -1, window_ = -1;
    double x_ = 0, y_ = 0;  // the middle of his window
    float seen_ = 0, lower_ = 0;
};

}  // namespace beyond
