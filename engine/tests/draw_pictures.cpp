// Draws the pictures of the test script pictures.gml with our functions and compares them with GameMaker's, pixel by pixel.
//
//   test_draw_pictures REFERENCE [ONLY] [OUT]
//
// REFERENCE is the folder that docs/TESTS.md describes, ONLY the name of one group ("sprites", "text" …), OUT a folder for our pictures.
// All of it is drawn twice: with the texture pages of the game apart, as GameMaker has them, and together, as the program draws. In
// the first round every pixel has to be the same, but for a few whose reason stands with them. In the second round a channel may
// differ by 1, because the driver chooses how fine the colours of textures are, and so may pixels whose middle lies exactly between
// two pixels of a texture.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "data/game.h"
#include "draw/drawing.h"
#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

constexpr int kWhite = 0xffffff, kBlack = 0, kRed = 0x0000ff, kBlue = 0xff0000, kYellow = 0x00ffff;

// A colour as scripts write it after a #, with red first.
constexpr int rgb(int colour) { return (colour & 0xff) << 16 | (colour & 0xff00) | colour >> 16; }

class Pictures {
public:
    Pictures(const Game& game, std::string reference, std::string out, bool together)
        : game_(game), reference_(std::move(reference)), out_(std::move(out)), together_(together) {}
    bool start(std::string& error) { return draw.start(game_, test::find, error, together_); }
    void stop() { draw.stop(); }

    void sprites();
    void parts();
    void nine();
    void self();
    void shapes();
    void text();
    void fading();
    void surfaces();
    void made();
    void many();
    void shaders();

    int different_pictures = 0;

private:
    std::vector<int> make_fonts();
    int pattern(int width, int height);
    int find(const char* name) const {
        for (size_t i = 0; i < game_.sprites.size(); i++) {
            if (game_.sprites[i].name == name) return static_cast<int>(i);
        }
        printf("there is no sprite %s\n", name);
        return -1;
    }

    void begin(int width, int height, int colour = kBlack, double alpha = 0) {
        surface_ = draw.graphics.add_surface(width, height);
        draw.graphics.set_target(surface_);
        draw.graphics.clear((static_cast<uint32_t>(colour) & 0xffffff) | static_cast<uint32_t>(alpha * 255) << 24);
        draw.set_colour(kWhite);
        draw.set_alpha(1);
    }

    // `allowed` pixels may differ by more than `margin`, for a reason that stands there. `between` more lie between two pixels of a
    // texture.
    void end(const char* group, const std::string& name, int allowed = 0, int margin = 0, int between = 0) {
        draw.graphics.reset_target();
        const int width = draw.graphics.width(surface_), height = draw.graphics.height(surface_);
        std::vector<uint8_t> ours(static_cast<size_t>(width * height) * 4);
        draw.graphics.read(surface_, {0, 0, width, height}, ours.data());
        draw.graphics.remove_texture(surface_);
        const std::string file = "pic-" + name + "-" + std::to_string(width) + "x" + std::to_string(height) + ".rgba";
        if (!out_.empty()) write_file(out_ + "/" + file, ours);
        const std::vector<uint8_t> theirs = read_file(reference_ + "/cases/pictures/" + group + "/expected/" + file);
        if (theirs.size() != ours.size()) {
            printf("%-12s there is no recording\n", name.c_str());
            different_pictures++;
            return;
        }
        if (together_) margin = std::max(margin, 1);
        int different = 0, most = 0;
        for (size_t i = 0; i < ours.size(); i += 4) {
            int apart = 0;
            for (size_t channel = 0; channel < 4; channel++) apart = std::max(apart, std::abs(ours[i + channel] - theirs[i + channel]));
            different += apart > margin;
            most = std::max(most, apart);
        }
        const bool good = different <= allowed + (together_ ? between : 0);
        different_pictures += !good;
        printf("%-12s %6d pixels differ, by up to %3d%s\n", name.c_str(), different, most, good ? "" : "   WRONG");
    }

    const Game& game_;
    std::string reference_, out_;
    bool together_;
    Drawing draw;
    int surface_ = 0;
};

void Pictures::sprites() {
    const int bomb = find("sBomb"), soldier = find("sEnemy_Soldier_Simple_Down"), window = find("sMenuWin");
    begin(256, 256, rgb(0x204060), 1);
    draw.sprite(bomb, 0, 20, 20);
    draw.sprite(bomb, 1, 40.5, 20.5);
    draw.sprite(bomb, 0, 60.25, 20.75);
    draw.sprite(bomb, 1.9, 80.49, 20.51);
    draw.sprite(bomb, 5, 100, 20);  // The script says -1, the picture of the instance that draws
    draw.sprite(bomb, 7, 120, 20);
    for (int i = 0; i < 3; i++) draw.sprite(soldier, i, 150 + 30 * i, 30);
    const double angles[] = {0, 30, 45, 90, 135, 180, 270, 359, -20};
    for (int i = 0; i < 9; i++) draw.sprite_ext(window, 0, 14 + i * 27, 70, 1, 1, angles[i], kWhite, 1);
    for (int i = 0; i < 9; i++) draw.sprite_ext(bomb, 0, 14 + i * 27, 100, 1.5, 0.75, angles[i], kWhite, 1);
    draw.sprite_ext(soldier, 0, 30, 140, -1, 1, 0, kWhite, 1);
    draw.sprite_ext(soldier, 0, 60, 140, 1, -1, 0, kWhite, 1);
    draw.sprite_ext(soldier, 0, 100, 140, 2, 2, 0, kRed, 0.5);
    draw.sprite_ext(soldier, 0, 150, 140, 0.5, 0.5, 0, kWhite, 1);
    draw.sprite_ext(soldier, 0, 180, 140, 1.3, 1.7, 0, rgb(0x80ff40), 0.25);
    draw.set_colour(kRed);
    draw.set_alpha(0.5);
    draw.sprite(bomb, 0, 20, 200);
    draw.sprite_ext(bomb, 0, 45, 200, 1, 1, 0, kWhite, 1);
    draw.sprite_part(soldier, 0, 4, 4, 10, 10, 70, 190);
    draw.sprite_stretched(bomb, 0, 100, 190, 30, 20);
    draw.set_alpha(1);
    draw.sprite(bomb, 0, -3, 230);
    draw.sprite(bomb, 0, 254, 230);
    end("sprites", "sprites", 0, 0, 16);  // in the windows that are turned by 45 and 135 degrees
}

void Pictures::parts() {
    const int items = find("sHUD_Items"), link = find("sLinkCharacter_Link");
    begin(256, 256, kBlack, 0);
    draw.sprite(items, 0, 0, 0);
    draw.sprite_part(items, 0, 0, 0, 22, 24, 0, 60);
    draw.sprite_part(items, 0, 5, 5, 200, 200, 60, 60);
    draw.sprite_part(link, 0, 16, 0, 16, 16, 10, 130);
    draw.sprite_part(link, 0, 48, 16, 16, 16, 10.5, 138.5);
    draw.sprite_part(link, 0, 10.4, 2.6, 16.5, 15.5, 40, 130);
    draw.sprite_part(link, 0, -8, -8, 32, 32, 70, 130);
    draw.sprite_part(link, 0, 120, 440, 32, 32, 110, 130);
    draw.sprite_part_ext(link, 0, 16, 0, 16, 16, 10, 180, 3, 3, kWhite, 1);
    draw.sprite_part_ext(link, 0, 48, 16, 16, 16, 70, 180, -2, 2, rgb(0xff8080), 0.7);
    draw.sprite_part_ext(link, 0, 48, 16, 16, 16, 100, 180, 1.5, 0.5, kWhite, 1);
    end("sprites", "parts", 0, 0, 100);
}

void Pictures::nine() {
    const int window = find("sMenuWin"), buttons = find("sNovaButtons");
    begin(256, 256, rgb(0x204060), 1);
    const double sizes[][2] = {{60, 40}, {16, 16}, {10, 10}, {5, 30}, {33.5, 21.25}, {100, 13}};
    double at = 4;
    for (const auto& [width, height] : sizes) {
        draw.sprite_stretched(window, 0, at, 4, width, height);
        at += width + 3;
    }
    draw.sprite_stretched(find("sHUD_Window_DialogueBox"), 0, 4, 50, 70, 40);
    draw.sprite_stretched(find("sMap"), 0, 80, 50, 50, 41);
    draw.sprite_stretched(find("sWindow_Thin"), 0, 140, 50, 21, 9);
    draw.sprite_stretched(find("sInventory_Selection"), 0, 170, 50, 24, 24);
    draw.sprite_stretched(find("sHUD_Window_Curse"), 0, 200, 50, 50, 40);
    draw.sprite_ext(window, 0, 4, 100, 3, 2, 0, kWhite, 1);
    draw.sprite_ext(window, 0, 60, 100, 2.5, 1.5, 0, kYellow, 0.5);
    draw.sprite_ext(find("sGemPondWater"), 1, 110, 100, 3, 2, 0, kWhite, 1);
    draw.sprite_ext(find("sMovingFloorUp"), 3, 170, 100, 2, 2.5, 0, kWhite, 1);
    draw.sprite_ext(find("sWaterfall"), 1, 215, 100, 2, 1.4, 0, kWhite, 1);
    draw.sprite_ext(find("sCoal"), 0, 10, 160, 1, 2, 0, kWhite, 1);
    draw.sprite_ext(find("sEnemy_RollingSpikes_H"), 0, 40, 170, 1, 2.5, 0, kWhite, 1);
    draw.sprite_ext(find("sEnemy_RollingSpikes_V"), 1, 100, 160, 3, 1, 0, kWhite, 1);
    draw.sprite_ext(window, 0, 170, 170, 2, 2, 30, kWhite, 1);
    draw.sprite_ext(window, 0, 240, 180, -2, 1, 0, kWhite, 1);
    draw.sprite_ext(find("sSwitchBlock"), 1, 20, 230, 2, 1.5, 0, kWhite, 1);
    draw.sprite_stretched_ext(window, 0, 60, 215, 40, 30, rgb(0x80a0ff), 0.6);
    draw.sprite_stretched_ext(buttons, 3, 110, 215, 14, 14, kWhite, 1);
    draw.sprite_stretched_ext(buttons, 5, 130, 215, 30, 30, kWhite, 0.5);
    draw.sprite_stretched(find("sHUD_MagicMeterLiquid"), 0, 170, 215, 8, 30);
    draw.sprite_stretched(find("sBomb"), 0, 200, 215, 40, 30);
    end("nine", "nine");
}

// draw_self is sprite_ext with the variables of the instance.
void Pictures::self() {
    const char* names[] = {"sBomb", "sEnemy_Soldier_Simple_Down", "sMenuWin", "sCoal"};
    begin(256, 128, rgb(0x204060), 1);
    for (int i = 0; i < 4; i++) {
        const int sprite = find(names[i]);
        draw.sprite_ext(sprite, i, 30 + i * 60, 30, 1, 1, 0, kWhite, 1);
        draw.sprite_ext(sprite, i, 30 + i * 60, 80, 1.5, i == 3 ? 2 : -1, i * 20, rgb(0xffa0a0), 0.7);
    }
    end("self", "self");
}

void Pictures::shapes() {
    begin(256, 256, rgb(0x204060), 1);
    draw.set_colour(kYellow);
    draw.rectangle(4, 4, 20, 14, false);
    draw.rectangle(30, 4, 46, 14, true);
    draw.rectangle(56.5, 4.5, 72.5, 14.5, false);
    draw.rectangle(80.5, 4.5, 96.5, 14.5, true);
    draw.rectangle(120, 14, 104, 4, false);
    draw.rectangle(144, 14, 128, 4, true);
    draw.rectangle(150, 4, 150, 14, false);
    draw.rectangle(156, 4, 156, 14, true);
    draw.rectangle(162, 4, 178, 4, false);
    draw.rectangle(184, 4, 200, 4, true);
    draw.rectangle(206, 4, 206, 4, false);
    draw.rectangle(212, 4, 212, 4, true);
    draw.rectangle(220.3, 4.7, 235.2, 13.9, false);
    draw.rectangle(240, 4, 240.4, 14, false);
    draw.set_alpha(0.5);
    draw.rectangle(4, 20, 40, 40, false);
    draw.rectangle(20, 25, 60, 45, false);
    draw.rectangle(70, 20, 100, 45, true);
    draw.set_alpha(1);
    for (int i = 0; i < 12; i++) draw.circle(12 + i * 20, 60, i * 0.75 + 0.5, false);
    for (int i = 0; i < 12; i++) draw.circle(12 + i * 20, 82, i * 0.75 + 0.5, true);
    draw.circle(40, 125, 28, false);
    draw.circle(100, 125, 28, true);
    draw.circle(150.5, 125.5, 20.25, false);
    draw.circle(200, 125, 1, false);
    draw.circle(205, 125, 2, false);
    draw.circle(212, 125, 2, true);
    draw.circle(220, 125, 0, false);
    draw.ellipse(4, 160, 20, 165, false);
    draw.ellipse(30, 160, 66, 168, false);
    draw.ellipse(70, 160, 106, 168, true);
    draw.ellipse(110.5, 160, 150, 190.5, false);
    draw.ellipse(200, 190, 160, 160, false);
    draw.ellipse(210, 160, 214, 164, false);
    draw.ellipse(220, 160, 221, 161, false);
    draw.ellipse(230, 160, 230, 170, false);
    draw.triangle(4, 200, 30, 200, 17, 220, false);
    draw.triangle(40, 200, 66, 205, 50, 220, true);
    draw.triangle(80, 196, 80, 204, 86, 200, false);
    draw.triangle(100, 206, 108, 206, 104, 201, false);
    draw.triangle(120.5, 200, 140, 210.5, 120, 219, false);
    draw.line(4, 230, 40, 230);
    draw.line(50, 225, 50, 245);
    draw.line(60, 225, 80, 245);
    draw.line(110, 225, 90, 245);
    draw.line(120, 225, 150, 235);
    draw.line(160, 225, 165, 250);
    draw.line(180, 230, 180, 230);
    draw.line(190.5, 230.5, 200.5, 230.5);
    draw.line(230, 240, 210, 240);
    draw.line(240, 250, 240, 240);
    end("shapes", "shapes", 2);  // Mesa 22.3, with which GameMaker was recorded, leaves gaps where two lines meet in the middle of a pixel

    begin(512, 256, kBlack, 1);
    draw.ellipse(256 - 200, 128 - 100, 256 + 200, 128 + 100, false);
    end("shapes", "fade");

    begin(64, 64, kBlack, 0);
    draw.set_colour(rgb(0x102030));
    draw.set_alpha(0.7);
    draw.rectangle(0, 0, 63, 63, false);
    draw.rectangle(10, 10, 20, 20, false);
    draw.ellipse(20, 40, 50, 50, false);
    end("shapes", "shapealpha");
}

// The fonts that the game makes at its start, in the order of the pictures.
std::vector<int> Pictures::make_fonts() {
    const char* arcade = " !'#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_'abcdefghijklmnopqrstuvwxyz{|}";
    return {0, 1, draw.add_sprite_font(find("sHUD_Font"), 32, true, 0),
            draw.add_sprite_font(find("sHUD_Font2"), " .!?':-<>()_0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ", true, 1),
            draw.add_sprite_font(find("sFont_Menu"), 32, true, 0), draw.add_sprite_font(find("sFont_Menu_Innactive"), 32, true, 0),
            draw.add_sprite_font(find("sFont_Menu_Innactive2"), 32, true, 0), draw.add_sprite_font(find("sFont_ItemValues"), "0123456789O-+", true, 0),
            draw.add_sprite_font(find("sHUD_Numbers"), "0123456789", false, 0), draw.add_sprite_font(find("sVideoGame_Font"), arcade, false, 0),
            draw.add_sprite_font(find("sVideoGame_Font2"), arcade, false, 0)};
}

void Pictures::text() {
    const std::vector<int> fonts = make_fonts();
    const char* counting = "one two three four five six seven";
    std::string widths;
    for (size_t f = 0; f < fonts.size(); f++) {
        begin(320, 256, rgb(0x204060), 1);
        draw.set_font(fonts[f]);
        draw.text(4, 4, "Hello, World! 0123 AVAWA");
        draw.text(4.5, 24.5, "ZELDA QUEST 456789");
        draw.text(4, 44, "two\nlines here\n\nand a gap");
        draw.text_ext(160, 44, counting, 12, 60);
        draw.text_ext(230, 44, counting, -1, 80);
        draw.text_transformed(4, 130, "Big 12", 2, 2, 0);
        draw.text_transformed(120, 130, "small text 34", 0.75, 0.75, 0);
        draw.text_transformed(120, 150, "tiny text 56", 0.6, 0.6, 0);
        draw.text_transformed(250, 200, "turn 78", 1, 1, 30);
        draw.text_ext_transformed(4, 170, "wrapped words that do not fit 90", 20, 100, 0.75, 0.75, 0);
        draw.set_colour(kRed);
        draw.set_alpha(0.5);
        draw.text(120, 170, "red half");
        draw.set_alpha(1);
        draw.set_colour(kWhite);
        draw.text(4, 230, "  spaces  between \u00e4\u20ac|");
        draw.text(200, 230, "12.50");
        draw.text(250, 230, "7");
        end("text", "text" + std::to_string(f), 0, 0, 400);

        begin(256, 128, rgb(0x204060), 1);
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 3; j++) {
                draw.set_horizontal_alignment(i);
                draw.set_vertical_alignment(j);
                draw.text(30 + i * 90, 20 + j * 40, "Ab 12\nlonger 3");
            }
        }
        draw.set_horizontal_alignment(0);
        draw.set_vertical_alignment(0);
        end("text", "align" + std::to_string(f));

        const float sizes[] = {draw.text_width("Hello, World! 0123 AVAWA"), draw.text_height("Hello"), draw.text_width("two\nlines here"),
                               draw.text_height("two\nlines here"), draw.text_width_ext(counting, 12, 60), draw.text_height_ext(counting, 12, 60),
                               draw.text_height_ext(counting, -1, 80), draw.text_width(" "), draw.text_width(""), draw.text_height(""), draw.text_width("Z")};
        for (const float& size : sizes) widths += (&size == sizes ? "[ " : ",") + std::to_string(static_cast<int>(size));
        widths += " ]\n";
    }
    const std::vector<uint8_t> file = read_file(reference_ + "/cases/pictures/text/expected/pic-widths.txt");
    std::string wanted(file.begin(), file.end());
    wanted.erase(std::remove(wanted.begin(), wanted.end(), '\r'), wanted.end());
    if (wanted == widths) return void(printf("text sizes   all equal\n"));
    printf("text sizes   WRONG, ours are\n%s", widths.c_str());
    different_pictures++;
}

// The title of a floor fades out in steps of 0.05, which never add up exactly. In GameMaker's picture of it (screens/floor-*, step 620)
// it had an alpha of 102.
void Pictures::fading() {
    double alpha = 1;
    for (int step = 0; step < 12; step++) alpha -= 0.05;
    draw.set_alpha(alpha);
    const bool good = alpha < 0.4 && std::lround(draw.alpha() * 255) == 102;
    draw.set_alpha(1);
    different_pictures += !good;
    printf("%-12s %s\n", "fading", good ? "good" : "WRONG");
}

// Squares with different colours and alphas, and a bomb.
int Pictures::pattern(int width, int height) {
    const int surface = draw.graphics.add_surface(width, height);
    draw.graphics.set_target(surface);
    draw.graphics.clear(0);
    for (int x = 0; x < width; x += 8) {
        for (int y = 0; y < height; y += 8) {
            draw.set_colour(x * 255 / width | y * 255 / height << 8 | (x + y) / 8 % 2 * 255 << 16);
            draw.set_alpha((x / 8 % 4 + 1) / 4.0);
            draw.rectangle(x, y, x + 7, y + 7, false);
        }
    }
    draw.set_alpha(1);
    draw.set_colour(kWhite);
    draw.sprite(find("sBomb"), 0, width / 2.0, height / 2.0);
    draw.graphics.reset_target();
    return surface;
}

void Pictures::surfaces() {
    Graphics& graphics = draw.graphics;
    const int bomb = find("sBomb"), window = find("sMenuWin"), buttons = find("sNovaButtons");
    const int p = pattern(64, 48);
    begin(256, 256, rgb(0x204060), 1);
    draw.surface(p, 4, 4);
    draw.surface(p, 72.5, 4.5);
    draw.surface_ext(p, 140, 4, 1.5, 1.5, 0, kWhite, 1);
    draw.surface_ext(p, 40, 60, 1, 1, 30, rgb(0xff8080), 0.5);
    draw.surface_ext(p, 200, 60, -1, 1, 0, kWhite, 1);
    draw.surface_part(p, 8, 8, 24, 16, 4, 130);
    draw.surface_part(p, 50, 40, 40, 40, 40, 130);
    draw.surface_part_ext(p, 8, 8, 24, 16, 100, 130, 2, 1.5, kWhite, 1);
    draw.surface_part_ext(p, 8, 8, 24, 16, 160, 130, 0.75, 0.75, rgb(0x80ff80), 0.9);
    draw.surface_stretched(p, 4, 190, 100, 30);
    draw.surface_stretched(p, 110, 190, 32, 24);
    draw.surface_stretched_ext(p, 150, 190, 90, 60, rgb(0xffff80), 0.6);
    end("surfaces", "surfaces");

    begin(256, 256, rgb(0x204060), 1);
    graphics.set_filter(true);
    draw.surface_stretched(p, 4, 4, 200, 120);
    draw.surface_ext(p, 4, 130, 0.6, 0.6, 0, kWhite, 1);
    draw.sprite_ext(bomb, 0, 100, 160, 3, 3, 0, kWhite, 1);
    draw.sprite_ext(window, 0, 150, 140, 3, 3, 0, kWhite, 1);
    draw.sprite_stretched_ext(buttons, 3, 10, 200, 14, 14, kWhite, 1);
    draw.sprite_stretched_ext(buttons, 3, 30, 200, 50, 50, kWhite, 1);
    graphics.set_filter(false);
    end("surfaces", "filtered", 0, 3);  // Mesa rounds between two pixels of a texture in one way here, and in another in the recording

    const int target = graphics.add_surface(128, 96);
    graphics.set_target(target);
    graphics.clear(static_cast<uint32_t>(kBlue) | 127u << 24);
    graphics.reset_target();
    graphics.copy(target, 10, 10, p, {0, 0, 64, 48});
    graphics.copy(target, 80, 10, p, {8, 8, 24, 16});
    graphics.copy(target, 100, 70, p, {0, 0, 64, 48});
    graphics.copy(target, -30, 70, p, {0, 0, 64, 48});
    begin(128, 96);
    graphics.set_blending(false);
    draw.surface(target, 0, 0);
    graphics.set_blending(true);
    end("surfaces", "copied");
    graphics.remove_texture(target);

    begin(256, 256, rgb(0x204060), 0.5);
    for (int i = 0; i < 4; i++) {
        graphics.set_blend_mode(i);
        draw.surface(p, i * 64, 0);
        draw.sprite_ext(bomb, 0, i * 64 + 30, 60, 1, 1, 0, kWhite, 0.5);
    }
    graphics.set_blend_factors(5, 6, 2, 6);
    draw.surface(p, 0, 80);
    draw.sprite_ext(bomb, 0, 30, 140, 1, 1, 0, kWhite, 0.5);
    graphics.set_blend_factors(2, 1, 2, 1);
    draw.surface(p, 70, 80);
    graphics.set_blend_factors(9, 1, 9, 1);
    draw.surface(p, 140, 80);
    graphics.set_blend_mode(0);
    graphics.set_blending(false);
    draw.surface(p, 0, 170);
    draw.set_colour(kWhite);
    draw.set_alpha(0.25);
    draw.rectangle(80, 170, 120, 200, false);
    draw.set_alpha(1);
    graphics.set_blending(true);
    graphics.set_colour_writes(true, false, true, false);
    draw.surface(p, 140, 170);
    graphics.set_colour_writes(true, true, true, true);
    end("surfaces", "blend");

    begin(256, 256, rgb(0x204060), 1);
    const Matrix keep = graphics.matrix(Graphics::kWorld);
    graphics.set_matrix(Graphics::kWorld, build_matrix(10, 20, 0, 0, 0, 0, 2, 2, 1));
    draw.sprite(bomb, 0, 10, 10);
    draw.set_font(make_fonts()[5]);  // which the game had set
    draw.text(20, 0, "M1");
    draw.rectangle(5, 40, 15, 50, false);
    draw.rectangle(25, 40, 35, 50, true);
    draw.circle(50, 45, 6, false);
    draw.line(5, 60, 30, 70);
    graphics.set_matrix(Graphics::kWorld, build_matrix(150, 100, 0, 0, 0, 30, 1, 1, 1));
    draw.sprite(window, 0, 0, 0);
    draw.rectangle(20, 0, 40, 20, false);
    graphics.set_matrix(Graphics::kWorld, keep);
    draw.sprite(bomb, 0, 10, 250);
    end("surfaces", "matrix");
    graphics.remove_texture(p);
}

// Sprites made of a surface.
void Pictures::made() {
    Graphics& graphics = draw.graphics;
    const int s = graphics.add_surface(40, 24);
    graphics.set_target(s);
    draw.set_colour(kWhite);
    draw.rectangle(4, 4, 20, 14, false);
    draw.set_alpha(0.5);
    draw.rectangle(24, 10, 35, 20, false);
    draw.set_alpha(1);
    draw.circle(30, 6, 3, false);
    graphics.reset_target();
    const int made = draw.add_sprite(s, {0, 0, 40, 24}, 5, 6), part = draw.add_sprite(s, {10, 5, 20, 12}, 0, 0);
    draw.add_picture(made, s, {10, 0, 40, 24});  // reaches beyond the surface
    // Two displays of the same pose can have their own pixels and disappear independently.
    draw.begin_local(0);
    const int first = draw.add_sprite(s, {0, 0, 40, 24}, 5, 6);
    draw.add_picture(first, s, {10, 0, 40, 24});
    draw.end_local();
    draw.begin_local(1);
    const int second = draw.add_sprite(s, {10, 5, 20, 12}, 0, 0);
    draw.end_local();
    Pixels local, original;
    const bool copied = draw.find_sprite(first) && draw.find_sprite(first)->pictures.size() == 2 &&
                        draw.read_picture(first, 1, local) && draw.read_picture(made, 1, original) && local.rgba == original.rgba;
    draw.clear_local(0);
    const bool separate = !draw.find_sprite(first) && draw.read_picture(second, 0, local) &&
                          draw.read_picture(part, 0, original) && local.rgba == original.rgba;
    draw.clear_local(1);
    const int next = draw.add_sprite(s, {0, 0, 1, 1}, 0, 0);
    const bool private_ids = copied && separate && !draw.find_sprite(second) && next == part + 1;
    draw.remove_sprite(next);
    different_pictures += !private_ids;
    printf("%-12s %s\n", "local poses", private_ids ? "good" : "WRONG");
    graphics.remove_texture(s);
    begin(128, 128, rgb(0x204060), 1);
    draw.sprite(made, 0, 10, 10);
    draw.sprite(made, 1, 60, 10);
    draw.sprite_ext(part, 0, 10, 50, 2, 2, 0, kWhite, 1);
    draw.sprite_ext(made, 0, 80, 70, 1, 1, 45, kRed, 0.8);
    end("made", "made");

    // What GameMaker tells about the two, the box last. The box holds every pixel that is not empty.
    std::string told;
    for (const int number : {made, part}) {
        const Drawing::Sprite& sprite = *draw.find_sprite(number);
        int left = sprite.width, top = sprite.height, right = -1, bottom = -1;
        for (size_t i = 0; i < sprite.pictures.size(); i++) {
            Pixels pixels;
            draw.read_picture(number, static_cast<double>(i), pixels);
            for (int at = 0; at < pixels.width * pixels.height; at++) {
                if (pixels.rgba[static_cast<size_t>(at) * 4 + 3] == 0) continue;
                left = std::min(left, at % pixels.width);
                right = std::max(right, at % pixels.width);
                top = std::min(top, at / pixels.width);
                bottom = std::max(bottom, at / pixels.width);
            }
        }
        char line[200];
        snprintf(line, sizeof line, "[ %d,%d,%d,%d,%d,%d,%d,%d,%d ]\n", sprite.width, sprite.height, static_cast<int>(sprite.pictures.size()),
                 sprite.origin_x, sprite.origin_y, left, top, right, bottom);
        told += line;
    }
    std::vector<uint8_t> theirs = read_file(reference_ + "/cases/pictures/made/expected/pic-made.txt");
    std::string recorded(theirs.begin(), theirs.end());
    recorded.erase(std::remove(recorded.begin(), recorded.end(), '\r'), recorded.end());
    const bool good = recorded.compare(0, told.size(), told) == 0;
    different_pictures += !good;
    printf("%-12s %s\n", "made sizes", good ? "all equal" : "WRONG");

    // A copy keeps its pictures when the first one goes.
    const int twin = draw.duplicate_sprite(made);
    Pixels before, after;
    draw.read_picture(made, 1, before);
    draw.remove_sprite(made);
    draw.read_picture(twin, 1, after);
    const bool kept = !draw.find_sprite(made) && before.rgba == after.rgba && draw.find_sprite(twin)->pictures.size() == 2;
    const int strip = draw.add_sprite(before, 2, 0, 0);
    draw.read_picture(strip, 1, after);
    const int row = after.width * 4;
    const bool halved = after.width == before.width / 2 && std::equal(after.rgba.begin(), after.rgba.begin() + row, before.rgba.begin() + row);
    different_pictures += !kept || !halved;
    printf("%-12s %s\n", "made copies", kept && halved ? "good" : "WRONG");
    for (const int sprite : {part, twin, strip}) draw.remove_sprite(sprite);
}

// Many small sprites, as the hero is made of. They share textures where the pages of the game do, and whichever of them goes, the others
// keep their pixels.
void Pictures::many() {
    Graphics& graphics = draw.graphics;
    const size_t before = graphics.count_surfaces();
    const int source = pattern(64, 48);
    const auto part_of = [](int i) { return Area{i % 20, i % 9, 10 + i % 31, 12 + i % 27}; };
    std::vector<int> made;
    for (int i = 0; i < 100; i++) made.push_back(draw.add_sprite(source, part_of(i), 0, 0));
    const size_t textures = graphics.count_surfaces() - before - 1;
    for (int i = 0; i < 100; i += 3) {
        draw.remove_sprite(made[static_cast<size_t>(i)]);
        made[static_cast<size_t>(i)] = draw.add_sprite(source, part_of(i), 0, 0);
    }
    int wrong = 0;
    for (int i = 0; i < 100; i++) {
        const Area part = part_of(i);
        std::vector<uint8_t> right(static_cast<size_t>(part.width * part.height) * 4);
        graphics.read(source, part, right.data());
        Pixels pixels;
        wrong += !draw.read_picture(made[static_cast<size_t>(i)], 0, pixels) || pixels.rgba != right;
    }
    const int twin = draw.duplicate_sprite(made[50]);
    Pixels one, other;
    wrong += !draw.read_picture(made[50], 0, one) || !draw.read_picture(twin, 0, other) || one.rgba != other.rgba;
    for (const int sprite : made) draw.remove_sprite(sprite);
    draw.remove_sprite(twin);
    graphics.remove_texture(source);
    const bool good = wrong == 0 && graphics.count_surfaces() == before && (together_ ? textures < 20 : textures == 100);
    different_pictures += !good;
    printf("%-12s %s, %d textures\n", "made many", good ? "good" : "WRONG", static_cast<int>(textures));
}

// The game's own shaders.
void Pictures::shaders() {
    Graphics& graphics = draw.graphics;
    const auto shader = [&](std::string_view name) {
        for (size_t i = 0; i < game_.shaders.size(); i++) {
            if (game_.shaders[i].name == name) return static_cast<int>(i);
        }
        return -1;
    };
    const int p = pattern(64, 48);
    begin(192, 112, rgb(0x204060), 1);
    graphics.set_shader(shader("shd_mosaic"));
    draw.surface_stretched(p, 0, 0, 192, 112);
    graphics.set_shader(-1);
    end("shaders", "mosaic");

    begin(192, 112, rgb(0x204060), 1);
    graphics.set_shader(shader("shd_CRT"));
    draw.surface_stretched(p, 0, 0, 192, 112);
    graphics.set_shader(-1);
    end("shaders", "crt");

    begin(128, 112, rgb(0x204060), 1);
    const int render = shader("shd_PixelRender");
    const auto set = [&](const char* name, std::initializer_list<float> values) {
        graphics.set_uniform(graphics.find_uniform(render, name), values.begin(), values.size());
    };
    graphics.set_shader(render);
    set("Alpha", {0.5f});
    draw.surface(p, 0, 0);
    set("Alpha", {1});
    const int on = 1;
    graphics.set_uniform(graphics.find_uniform(render, "Color_Status"), &on, 1);
    set("Color_Tint", {0.8f, 0.2f, 0.1f, 1});
    draw.surface(p, 64, 0);
    set("Color_Tint", {-2, 0, 0, 1});
    draw.surface(p, 0, 56);
    graphics.set_shader(-1);
    draw.surface(p, 64, 56);
    end("shaders", "pixelrender");
    graphics.remove_texture(p);
}

}  // namespace

int main(int count, char** arguments) {
    if (count < 2) return printf("test_draw_pictures REFERENCE [ONLY] [OUT]\n"), 0;
    const std::string reference = arguments[1], only = count > 2 ? arguments[2] : "", out = count > 3 ? arguments[3] : "";
    Game game;
    std::string error;
    if (!load_game(reference + "/game/pictures.droid", game, error)) return printf("%s\n", error.c_str()), 1;
    if (!test::open_context(64, 64)) return 1;
    int wrong = 0;
    for (const bool together : {false, true}) {
        printf("texture pages %s\n", together ? "together" : "apart");
        Pictures pictures(game, reference, together ? "" : out, together);
        if (!pictures.start(error)) return printf("%s\n", error.c_str()), 1;
        const auto run = [&](const char* group, void (Pictures::*draw)()) {
            if (only.empty() || only == "all" || only == group) (pictures.*draw)();
        };
        run("sprites", &Pictures::sprites);
        run("sprites", &Pictures::parts);
        run("nine", &Pictures::nine);
        run("self", &Pictures::self);
        run("shapes", &Pictures::shapes);
        run("text", &Pictures::text);
        run("text", &Pictures::fading);
        run("surfaces", &Pictures::surfaces);
        run("made", &Pictures::made);
        run("made", &Pictures::many);
        run("shaders", &Pictures::shaders);
        wrong += pictures.different_pictures;
        pictures.stop();
    }
    test::close_context();
    printf("%s\n", wrong ? "FAILED" : "good");
    return wrong ? 1 : 0;
}
