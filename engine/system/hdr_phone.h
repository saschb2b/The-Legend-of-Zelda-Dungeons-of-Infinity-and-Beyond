// The way of a picture to the display of a phone or tablet with HDR, from Android 14 on.
//
// Such a display shows HDR beside everything else. White is as bright there as the player's brightness bar says, and what is brighter gets the light that
// the display has left. How much that is changes from one moment to the next: with the bar, in the sun, when the phone gets warm or saves its battery.
// So a picture says how many times white its largest number stands for, and the system shows it accordingly. If that is more than the display has just
// now, all of the picture gets too dark. So whoever draws it asks before each one (headroom()).
//
// Android takes that word only for memory that a program hands over itself, not for the window that OpenGL draws into. So there is a surface of our own
// over that window. OpenGL draws the finished picture into memory that the system can show as it is, and gives a sign when it is through. The picture has 10
// bits for each colour, 4 bytes for each pixel like the window's. Its numbers are lights of Display P3, on the curve of ordinary pictures (sRGB): that is
// how Android's own programs show HDR, and the colours of the display stay those that the player has chosen for the phone. For ranges with a name of their
// own (scRGB, BT.2020) some phones would show everything on them differently.
//
// All functions are looked for while the program runs, because it also starts on Android 7. Nothing here exists on other systems.
#pragma once

#include <memory>
#include <string>

#include "system/hdr_way.h"

namespace beyond {

class HdrPhone final : public HdrWay {
public:
    HdrPhone();
    ~HdrPhone() override;

    static bool is_possible();  // in this OpenGL context, whatever the display says

    bool open(SDL_Window* window, std::string& reason) override;
    void close() override;
    // The window waits for its display with up to three pictures.
    int pictures_until_closed() const override { return 3; }
    bool is_open() const override { return parts_ != nullptr; }
    bool is_outdated() const override;

    uint32_t begin() override;
    int width() const override;
    int height() const override;
    // Phones are built upright. The picture is turned while it is drawn, or the display's own chip would need a graphics chip for that, in every picture.
    int turn() const override;
    bool show() override;
    bool show_again() override;

    void announce(const HdrDisplay& display, float brightest, float whole) override;
    float headroom() override;

    const std::string& reason() const override { return reason_; }
    std::string description() const override;

private:
    struct Parts;
    bool fail(const std::string& what);

    std::unique_ptr<Parts> parts_;
    std::string reason_;
};

}  // namespace beyond
