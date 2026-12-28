// Several sheets that show more of a room than the picture and lie still in it while the camera goes on (structure.h). Before it has gone past the end of
// one, that is painted anew further on. A sheet costs as much as two textures for every pixel of a small screen, so not all of them may end in the same
// picture.
//
// Plain numbers, so it can be tested by itself.
#pragma once

namespace beyond {

// How the camera goes, across or down
struct SheetWay {
    // How far a sheet may begin before or after the picture, left and right or up and down
    struct Slack {
        float before, after;
    };
    float now = 0, step = 0;             // where the picture begins, and how much further that is than in the last one
    float speed = 0;                     // the same, but even: the picture begins only at every second pixel (atlas.h)
    Slack slack{};

    void go_to(float next, Slack around);
    bool jumps() const;
    bool is_past(float begins) const { return begins < now - slack.before || begins > now + slack.after; }
    // Of a new sheet. Where the camera goes on as it does it lasts longest, and for a way of `back` if that turns round
    float begin(float back) const;
    float lasts(float begins) const;     // the camera goes on as it does for so many pictures until that one has to be painted
};

// So many of these sheets have to be painted in this picture, the one that ends first before all others. With 0 all of them can wait, because one in each
// picture is enough later on. `ends` says for how many pictures each lasts, and is in order afterwards.
int sheets_due(float* ends, int count);

// The same for a single sheet that is painted in parts, of which so many are `left`, while the old one lasts for so many pictures more. In the first picture after
// that the new one has to be there. Mostly one part comes in each picture, and none where that `is_busy` and there is time.
int parts_due(int left, float lasts, bool is_busy);

}  // namespace beyond
