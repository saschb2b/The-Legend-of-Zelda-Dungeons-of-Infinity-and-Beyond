#include "welcome.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace beyond::ctr {
namespace {

struct Message {
    const char* heading;
    const char* line;
    const char* detail;
    const char* hint;
};

constexpr const char* kQuit = "START   Quit";
constexpr const char* kRetry = "A   Retry       START   Quit";
constexpr const char* kPath = "/3ds/beyond/zeldadoi.zip";

Message message(Page page) {
    switch (page) {
        case Page::Companion: return {"Touch screen", "", "", ""};
        case Page::Legend: return {"Map key", "", "", ""};
        case Page::Opening: return {"Loading the game", "Your map will appear here.", "The gold diamond marks your spot.", ""};
        case Page::Reading: return {"Setting up from SD", "Reading zeldadoi.zip", "Keep the SD card in place.", "B   Cancel"};
        case Page::Connecting: return {"Getting the game", "Connecting to PortMaster...", "One download, then play offline.", "B   Cancel"};
        case Page::Mirror: return {"Getting the game", "Trying the second download...", "One download, then play offline.", "B   Cancel"};
        case Page::Downloading: return {"Getting the game", "Downloading from PortMaster", "Next time you can play offline.", "B   Cancel"};
        case Page::Checking: return {"Checking the game", "Almost there.", "Keep the SD card in place.", ""};
        case Page::Offline: return {"Check your Wi-Fi", "Retry or copy the unopened", "PortMaster ZIP to your SD card.", kRetry};
        case Page::Clock: return {"Connection failed", "Check the date or put the", "unopened PortMaster ZIP here.", kRetry};
        case Page::WrongZip: return {"Check the ZIP", "Replace the file with the full", "PortMaster ZIP or use Wi-Fi.", "A   Download       START   Quit"};
        case Page::NoSpace: return {"Make room on SD", "Leave 100 MiB free for the game.", "Then start the game again.", kQuit};
        case Page::Card: return {"Check the SD card", "The game could not write to it.", "Check the lock and free space.", kQuit};
        case Page::Model: return {"New 3DS required", "Play on a New Nintendo 3DS,", "New 3DS XL or New 2DS XL.", kQuit};
        case Page::Memory: return {"Low on memory", "Close any other software.", "Then start the game again.", kQuit};
        case Page::MissingPack: return {"Missing game files", "Copy the entire 3ds folder", "from the download to your SD.", kQuit};
        case Page::CannotStart: return {"Could not start", "Check the files on your SD card", "in /3ds/beyond/ and try again.", kQuit};
    }
    return {};
}

constexpr uint32_t kGold = 0xffce73ff, kPaper = 0xfff1d2ff, kBlue = 0xbbd8e0ff, kRim = 0x936b42ff;
constexpr int kMiddle = kBottom / 2;

uint32_t mix(uint32_t from, uint32_t to, unsigned weight) {
    const auto channel = [&](int shift) {
        return ((((from >> shift) & 255) * (255 - weight) + ((to >> shift) & 255) * weight + 127) / 255) << shift;
    };
    return channel(24) | channel(16) | channel(8) | 255;
}

struct Paint {
    Panel& panel;
    const uint8_t* widths;

    void rule(int y, int left, int right, uint32_t colour) {
        std::fill_n(panel.begin() + y * kBottom + left, right - left, colour);
    }

    void jewel(int x, int y, int radius, uint32_t colour) {
        for (int i = -radius; i <= radius; ++i) {
            const int w = radius - std::abs(i);
            rule(y + i, x - w, x + w + 1, colour);
        }
    }

    void line(int y, std::string_view text, uint32_t colour, int size = kBody, int left_edge = -1) {
        const auto* masks = widths + kSigns + (size == kBody ? 0 : kSigns * kBody * kBody);
        int width = 0;
        for (char c : text) width += widths[c - 32] * size;
        // Keep subpixel advances to centre even a long line. The sheet includes a ten pixel bearing.
        int pen = (left_edge < 0 ? (kBottom * 78 - width) / 2 : left_edge * 78) - 10 * size;
        for (char c : text) {
            const int left = (pen + 39) / 78;
            const auto* mask = masks + (c - 32) * size * size;
            for (int j = 0; j < size; ++j) {
                for (int i = 0; i < size; ++i) {
                    const unsigned alpha = *mask++;
                    if (!alpha || left + i < 0 || left + i >= kBottom) continue;
                    auto& pixel = panel[static_cast<size_t>((y + j) * kBottom + left + i)];
                    pixel = mix(pixel, colour, alpha);
                }
            }
            pen += widths[c - 32] * size;
        }
    }
};

}  // namespace

void welcome(Panel& lcd, const uint8_t* art, Page page, int percent) {
    Paint draw{lcd, art + kUpperBytes};
    for (int y = 0; y < kHeight; ++y) {
        const auto shade = mix(0x193443ff, 0x0b1325ff, static_cast<unsigned>(std::min(255, y * 5 / 4)));
        draw.rule(y, 0, kBottom, shade);
    }
    draw.rule(23, 30, 143, kRim);
    draw.rule(23, 178, 291, kRim);
    draw.jewel(kMiddle, 23, 8, kGold);
    draw.jewel(kMiddle, 23, 5, 0x9f542dff);
    draw.jewel(kMiddle, 22, 3, kPaper);
    for (int x : {26, 146, 174, 294}) draw.jewel(x, 23, 2, kGold);
    const auto words = message(page);
    if (page == Page::Companion) {
        draw.line(34, words.heading, kGold, kHeading);
        draw.line(80, "Tap the map to enlarge it.", kPaper);
        draw.line(110, "Tap an item to equip it.", kPaper);
        draw.line(140, "Tap a bag to look inside.", kPaper);
        draw.rule(179, 68, 252, kRim);
        draw.line(188, "Play continues as you choose.", kGold);
        return;
    }
    if (page == Page::Legend) {
        draw.line(34, words.heading, kGold, kHeading);
        const auto row = [&](int y, Symbol icon, const char* text) {
            mark(lcd, icon, 83, y, lcd[static_cast<size_t>(y * kBottom)]);
            draw.line(y - 13, text, kPaper, kBody, 117);
        };
        row(86, Symbol::Position, "You are here");
        row(126, Symbol::Rooms, "Rooms visited");
        row(166, Symbol::Keys, "Small keys");
        row(206, Symbol::Rupees, "Rupees");
        return;
    }
    const int shift = *words.hint ? 0 : 19;
    draw.line(35 + shift, words.heading, kGold, kHeading);
    draw.line(77 + shift, words.line, kPaper);
    draw.line(100 + shift, words.detail, kPaper);
    if (page == Page::Reading || page == Page::Downloading) {
        const int end = 38 + 244 * std::clamp(percent, 0, 100) / 100;
        for (int y = 0; y < 10; ++y) {
            draw.rule(140 + y, 35, 285, (y == 0 || y == 9) ? kRim : 0x060e1cff);
            if (y >= 2 && y < 8) draw.rule(140 + y, 38, end, y < 4 ? kPaper : kGold);
        }
        draw.jewel(end, 145, 6, kGold);
        draw.jewel(end, 145, 3, kPaper);
        char part[12];
        std::snprintf(part, sizeof(part), "%d%%", percent);
        draw.line(155, part, kPaper);
    } else if (page == Page::Offline || page == Page::Clock || page == Page::WrongZip) {
        draw.line(139, kPath, kGold);
    }
    if (page == Page::Opening || page == Page::Connecting || page == Page::Mirror) {
        const int y = page == Page::Opening ? 184 : 155;
        for (int i = 0; i < 5; ++i) {
            const int x = kMiddle + (i - 2) * 23;
            draw.jewel(x, y, 3, 0x456372ff);
            if (i == std::abs(4 - percent % 8)) {
                draw.jewel(x, y, 7, kGold);
                draw.jewel(x, y, 3, 0x193443ff);
            }
        }
    }
    if (*words.hint) {
        draw.rule(191, 30, 290, 0x345060ff);
        draw.line(199, words.hint, kBlue);
    }
}

}  // namespace beyond::ctr
