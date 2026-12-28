// Tries what the HD-2D view needs of Graphics: drawings that are kept and drawn later, shaders that take the place of others, meshes,
// marks in the alpha channel, clipping, and surfaces with less detail.
#include "draw/graphics.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "draw_context.h"
#include "files.h"

using namespace beyond;

namespace {

constexpr uint32_t kRed = 0xff0000ff, kGreen = 0xff00ff00, kBlue = 0xffff0000, kWhite = 0xffffffff, kBlack = 0xff000000;
constexpr int kSize = 16;

constexpr const char* kVertex =
    "attribute vec3 in_Position;\nattribute vec4 in_Colour;\nattribute vec2 in_TextureCoord;\nuniform mat4 gm_Matrices[5];\n"
    "void main() { gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0); }\n";
constexpr const char* kTinted = "precision mediump float;\nuniform vec4 Tint;\nvoid main() { gl_FragColor = Tint; }\n";
constexpr const char* kLit =
    "precision mediump float;\nuniform vec4 Light;\nuniform vec4 Tint;\nvoid main() { gl_FragColor = Tint * Light; }\n";

// The bytes of all vertices that were sent.
ptrdiff_t sent = 0;
decltype(OpenGL::BufferSubData) send_part = nullptr;

void* find(const char* name) {
    void* const found = test::find(name);
    if (std::strcmp(name, "glBufferSubData") != 0) return found;
    send_part = reinterpret_cast<decltype(send_part)>(found);
    const decltype(send_part) counted = [](uint32_t target, ptrdiff_t offset, ptrdiff_t size, const void* data) {
        sent += size;
        send_part(target, offset, size, data);
    };
    return reinterpret_cast<void*>(counted);
}

// Graphics processors may round differently.
bool is_near(uint32_t a, uint32_t b) {
    for (int shift = 0; shift < 32; shift += 8) {
        if (std::abs(static_cast<int>(a >> shift & 255) - static_cast<int>(b >> shift & 255)) > 1) return false;
    }
    return true;
}

struct Tester {
    Graphics graphics;
    Failures failures;
    int canvas = 0;

    // Draws on the canvas and gives its pixels.
    template <typename Draw>
    std::vector<uint32_t> draw(uint32_t ground, Draw&& things) {
        graphics.set_target(canvas);
        graphics.clear(ground);
        things();
        graphics.reset_target();
        return pixels(canvas);
    }
    std::vector<uint32_t> pixels(int surface) {
        std::vector<uint32_t> result(static_cast<size_t>(kSize * kSize));
        graphics.read(surface, {0, 0, kSize, kSize}, reinterpret_cast<uint8_t*>(result.data()));
        return result;
    }
    template <typename Draw>
    Graphics::Recording record(Draw&& things) {
        graphics.begin_recording();
        things();
        return graphics.end_recording();
    }

    void box(float left, float top, float right, float bottom, uint32_t colour) {
        const Graphics::Plain plain = graphics.plain();
        Vertex* corner = graphics.quads(1, plain.texture);
        corner[0] = {left, top, colour, plain.u, plain.v};
        corner[1] = {right, top, colour, plain.u, plain.v};
        corner[2] = {right, bottom, colour, plain.u, plain.v};
        corner[3] = {left, bottom, colour, plain.u, plain.v};
    }
    void everywhere(uint32_t colour) { box(0, 0, kSize, kSize, colour); }

    // Whether the pixels of a rectangle have one colour and all others another.
    void expect(const std::vector<uint32_t>& all, const Area& inside, uint32_t colour, uint32_t around, const char* what) {
        for (int i = 0; i < kSize * kSize; i++) {
            const int x = i % kSize, y = i / kSize;
            const bool in = x >= inside.x && x < inside.x + inside.width && y >= inside.y && y < inside.y + inside.height;
            const uint32_t found = all[static_cast<size_t>(i)], wanted = in ? colour : around;
            if (is_near(found, wanted)) continue;
            char text[200];
            snprintf(text, sizeof text, "%s: %08x instead of %08x at %d,%d", what, found, wanted, x, y);
            failures.check(false, text);
            return;
        }
    }

    void kept();
    void within();
    void forgotten();
    void gone();
    void after();
    void elsewhere();
    void retouched();
    void in_depth();
    void variants();
    void shapes();
    void extents();
    void pictures();
    void meshes();
    void marks();
    void clipped();
    void detail();
    void rest();
};

void Tester::kept() {
    Graphics::Recording recording;
    const Matrix aside = build_matrix(2, 0, 0, 0, 0, 0, 1, 1, 1);
    expect(draw(kBlue, [&] {
        recording = record([&] {
            graphics.set_matrix(Graphics::kWorld, aside);
            box(1, 1, 4, 3, kRed);
            graphics.set_matrix(Graphics::kWorld, {});
        });
    }), {}, 0, kBlue, "what is kept is not drawn yet");
    expect(draw(kBlue, [&] { graphics.draw_recording(recording, {}); }), {3, 1, 3, 2}, kRed, kBlue, "but later, where it was moved to");
    const auto moved = [&] {
        graphics.set_view(-4, -5, kSize, kSize, {0, 0, kSize, kSize});
        graphics.draw_recording(recording, {});
    };
    expect(draw(kGreen, moved), {7, 6, 3, 2}, kRed, kGreen, "once more, and as the view shows it then");
    graphics.release_recordings();
}

void Tester::within() {
    Graphics::Recording whole, part;
    graphics.set_target(canvas);
    whole = record([&] {
        box(0, 0, 4, 4, kRed);
        part = record([&] { box(4, 0, 8, 4, kRed); });
        box(8, 0, 12, 4, kRed);
    });
    graphics.reset_target();
    expect(draw(kBlue, [&] { graphics.draw_recording(whole, {}); }), {0, 0, 12, 4}, kRed, kBlue, "a drawing with another one in it");
    expect(draw(kBlue, [&] { graphics.draw_recording(part, {}); }), {4, 0, 4, 4}, kRed, kBlue, "and only that one");
    graphics.release_recordings();
}

// Nobody has to remember that a recording ends: a picture sends what belongs to it, and nothing of those before.
void Tester::forgotten() {
    ptrdiff_t first = 0, most = 0;
    for (int picture = 0; picture < 300; picture++) {
        sent = 0;
        graphics.draw_recording(record([&] { box(4, 4, 8, 8, kRed); }), {});
        if (picture % 3 == 1) graphics.begin_recording();  // and one that somebody left open
        everywhere(kGreen);
        graphics.end_picture();
        if (picture == 0) first = sent;
        most = std::max(most, sent);
    }
    failures.check(first > 0 && most == first, "a picture sends vertices of the pictures before it: " + std::to_string(most) + " bytes instead of " + std::to_string(first));
}

// Whoever keeps a drawing for longer than its picture has nothing in his hands, and not what was drawn at its place since then. That is a mistake, so a
// build with the sanitizers would end here.
void Tester::gone() {
#ifdef NDEBUG
    const Graphics::Recording before = record([&] { box(0, 0, 4, 4, kRed); });
    graphics.release_recordings();
    const Graphics::Recording now = record([&] { box(8, 8, 12, 12, kGreen); });
    expect(draw(kBlue, [&] { graphics.draw_recording(before, {}); }), {}, 0, kBlue, "nothing is left of a drawing of an earlier picture");
    const Rectangle place = graphics.extent_of(before).part;
    failures.check(place.left == 0 && place.right == 0, "and it lies nowhere");
    expect(draw(kBlue, [&] { graphics.draw_recording(now, {}); }), {8, 8, 4, 4}, kGreen, kBlue, "and that of this one is still there");
    graphics.release_recordings();
#endif
}

// Something was drawn aside, and then everything until then was sent. What comes next still lies where it belongs.
void Tester::after() {
    const Matrix aside = build_matrix(5, 5, 0, 0, 0, 0, 1, 1, 1);
    expect(draw(kBlue, [&] {
        graphics.draw_recording(record([&] {
            graphics.set_matrix(Graphics::kWorld, aside);
            box(0, 0, 2, 2, kBlue);
            graphics.set_matrix(Graphics::kWorld, {});
        }), {});
        graphics.release_recordings();
        graphics.submit();
        box(0, 0, 2, 2, kRed);
    }), {0, 0, 2, 2}, kRed, kBlue, "what comes after a drawing that was moved is not moved");
}

// What goes to another surface meanwhile is painted there once, before it is used.
void Tester::elsewhere() {
    const int other = graphics.add_surface(kSize, kSize);
    graphics.set_target(canvas);
    const Graphics::Recording recording = record([&] {
        graphics.set_target(other);
        everywhere(0x40004000);  // twice would be too much
        graphics.reset_target();
        Vertex* corner = graphics.quads(1, other);
        for (int i = 0; i < 4; i++) {
            const float x = i == 1 || i == 2, y = i > 1;
            corner[i] = {x * 8, y * 8, kWhite, x, y};
        }
    });
    graphics.reset_target();
    const auto twice = [&] {
        graphics.set_blending(false);
        graphics.draw_recording(recording, {-1, -1, Graphics::Retouch::kNew, false});
        graphics.draw_recording(recording, {-1, -1, Graphics::Retouch::kNew, false});
        graphics.set_blending(true);
    };
    const uint32_t painted = pixels(other)[0];
    failures.check(painted == 0, "nothing is painted there before the drawing is used");
    const std::vector<uint32_t> all = draw(kBlue, twice);
    expect(all, {0, 0, 8, 8}, pixels(other)[0], kBlue, "a picture that was made on the way");
    expect(pixels(other), {}, 0, 0x10001000, "it is made once");
    graphics.release_recordings();
    graphics.set_target(canvas);
    const Graphics::Recording unseen = record([&] {
        everywhere(kRed);
        graphics.set_target(other);
        everywhere(kGreen);
        graphics.reset_target();
    });
    graphics.reset_target();
    expect(draw(kBlue, [&] { graphics.draw_elsewhere(unseen); }), {}, 0, kBlue, "whoever does not show a drawing");
    expect(pixels(other), {}, 0, kGreen, "still has what it paints on another surface");
    graphics.release_recordings();
    graphics.remove_texture(other);
}

void Tester::retouched() {
    graphics.set_target(canvas);
    const Graphics::Recording recording = record([&] {
        box(0, 0, 8, 8, 0x80808080);
        graphics.set_blend_mode(1);
        box(8, 0, 16, 8, 0xff404040);
        graphics.set_blend_mode(0);
    });
    graphics.reset_target();
    const auto with = [&](const Graphics::Retouch& retouch) { return draw(kBlack, [&] { graphics.draw_recording(recording, retouch); }); };
    const std::vector<uint32_t> same = with({});
    failures.check((same[0] & 0xff) == 0x40 && (same[8] & 0xff) == 0x40, "both are blended as they were");
    Graphics::Retouch covering;
    covering.only_covering = true;
    const std::vector<uint32_t> covered = with(covering);
    failures.check((covered[0] & 0xff) == 0x40 && covered[8] == kBlack, "without what only adds light");
    graphics.set_blending(false);
    Graphics::Retouch anew;
    anew.blending = Graphics::Retouch::kNew;
    const std::vector<uint32_t> plain = with(anew);
    failures.check(plain[0] == 0x80808080 && plain[8] == 0xff404040, "blended as is set now");
    graphics.set_blending(true);
    const std::vector<uint32_t> red = draw(kBlack, [&] {
        graphics.set_colour_writes(true, false, false, true);
        graphics.draw_recording(recording, {});
        graphics.set_colour_writes(true, true, true, true);
    });
    failures.check((red[0] & 0xffffff) == 0x40, "with the colours that are written now");
    graphics.release_recordings();
}

// Whoever draws something knows nothing of depths. It is hidden, and hides, as is set where it is used.
void Tester::in_depth() {
    if (!graphics.has_depths()) return;
    const int deep = graphics.add_surface(kSize, kSize);
    graphics.add_depth(deep);
    const Matrix nearer = build_matrix(0, 0, -100, 0, 0, 0, 1, 1, 1), further = build_matrix(0, 0, 100, 0, 0, 0, 1, 1, 1);
    const auto placed = [&](const Matrix& where, float left, float right, uint32_t colour) {
        graphics.set_matrix(Graphics::kWorld, where);
        box(left, 0, right, kSize, colour);
        graphics.set_matrix(Graphics::kWorld, {});
    };
    const auto seen = [&](uint32_t depth) {
        graphics.set_target(deep);
        graphics.clear(kBlue);
        graphics.clear_depth();
        const Graphics::Recording recording = record([&] { box(0, 0, 12, kSize, kRed); });
        Matrix projection = graphics.matrix(Graphics::kProjection);
        projection.at[10] = 0.001f;  // that of a flat picture has no depths
        graphics.set_matrix(Graphics::kProjection, projection);
        graphics.set_depth(Graphics::kTested | Graphics::kHiding);
        placed(nearer, 0, 4, kGreen);
        graphics.set_depth(depth);
        graphics.draw_recording(recording, {});
        graphics.set_depth(Graphics::kTested | Graphics::kHiding);
        placed(further, 8, 16, kWhite);
        graphics.set_depth(0);
        graphics.reset_target();
        const std::vector<uint32_t> all = pixels(deep);
        return std::vector<uint32_t>{all[2], all[6], all[10], all[14]};
    };
    failures.check(seen(0) == std::vector<uint32_t>{kRed, kRed, kWhite, kWhite}, "without depths it lies over everything");
    failures.check(seen(Graphics::kTested) == std::vector<uint32_t>{kGreen, kRed, kWhite, kWhite}, "something nearer hides it");
    failures.check(seen(Graphics::kTested | Graphics::kHiding) == std::vector<uint32_t>{kGreen, kRed, kRed, kWhite}, "and it hides what is further away");
    graphics.release_recordings();
    graphics.remove_texture(deep);
}

void Tester::variants() {
    const int tinted = graphics.add_shader("tinted", kVertex, kTinted), lit = graphics.add_variant(tinted, "lit", kVertex, kLit);
    const auto set = [&](int shader, const char* name, float red, float green, float blue) {
        graphics.set_shader(shader);
        const float colour[4] = {red, green, blue, 1};
        graphics.set_uniform(graphics.find_uniform(shader, name), colour, 4);
        graphics.set_shader(-1);
    };
    set(tinted, "Tint", 1, 0.5f, 0);
    graphics.set_target(canvas);
    const Graphics::Recording recording = record([&] {
        graphics.set_shader(tinted);
        box(0, 0, 8, 8, kWhite);
        graphics.set_shader(-1);
        box(8, 0, 16, 8, kWhite);
    });
    graphics.reset_target();
    set(tinted, "Tint", 0, 0, 1);  // too late for the drawing
    set(lit, "Light", 0.5f, 1, 1);
    const std::vector<uint32_t> all = draw(0, [&] { graphics.draw_recording(recording, {tinted, lit, Graphics::Retouch::kSame, false}); });
    failures.check(is_near(all[0], 0xff008080), "a variant has the values of its original, and its own");
    failures.check(all[8] == kBlue, "a shader in place of normal drawing has those that are set now");
    graphics.release_recordings();
}

void Tester::shapes() {
    graphics.set_target(canvas);
    const Graphics::Recording recording = record([&] {
        box(1, 1, 5, 3, 0x80ffffff);
        graphics.set_blend_mode(1);
        box(8, 8, 12, 12, kWhite);
        graphics.set_blend_mode(0);
    });
    graphics.reset_target();
    const Matrix move = build_matrix(3, 4, 0, 0, 0, 0, 1, 2, 1);
    expect(draw(0, [&] {
        graphics.set_blending(false);
        graphics.draw_shapes(recording, move, 0xff00ff40);
        graphics.set_blending(true);
    }), {4, 6, 4, 4}, 0x80008020, 0, "the shape of what covers something, moved and stretched");
    graphics.release_recordings();
}

void Tester::extents() {
    const auto is = [](const Graphics::Extent& extent, float left, float top, float right, float bottom) {
        return extent.part.left == left && extent.part.top == top && extent.part.right == right && extent.part.bottom == bottom;
    };
    const auto turned = [&](double angle) {
        graphics.set_matrix(Graphics::kWorld, build_matrix(6, 6, 0, 0, 0, angle, 1, 1, 1));
        box(-2, -2, 2, 2, 0x60ffffff);
        graphics.set_matrix(Graphics::kWorld, {});
    };
    graphics.set_target(canvas);
    const Graphics::Extent empty = graphics.extent_of(record([] {})), faint = graphics.extent_of(record([&] { box(1, 1, 5, 3, 0x80ffffff); }));
    const Graphics::Extent both = graphics.extent_of(record([&] {
        box(1, 1, 5, 3, 0x80ffffff);
        box(8, 8, 12, 13, kWhite);
    }));
    const Graphics::Extent light = graphics.extent_of(record([&] {
        graphics.set_blend_mode(1);
        box(8, 8, 12, 12, kWhite);
        graphics.set_blend_mode(0);
    }));
    const Graphics::Extent straight = graphics.extent_of(record([&] { turned(0); })), slanted = graphics.extent_of(record([&] { turned(30); }));
    const int veil = graphics.add_shader("veil", kVertex, kTinted), cover = graphics.find_uniform(veil, "Tint");
    const Graphics::Extent veiled = graphics.extent_of(record([&] {
        const float little[4] = {0.25f, 1, 1, 1};
        graphics.set_shader(veil);
        graphics.set_uniform(cover, little, 4);
        box(1, 1, 5, 3, kWhite);
        graphics.set_shader(-1);
    }), veil, cover);
    graphics.reset_target();
    failures.check(veiled.seen == 0.25f, "a uniform may say how much is hidden");
    failures.check(is(empty, 0, 0, 0, 0) && empty.seen == 0, "nothing has no size and hides nothing");
    failures.check(is(faint, 1, 1, 5, 3) && std::abs(faint.seen - 0.5f) < 0.01f, "how large something is, and how much it hides");
    failures.check(is(both, 1, 1, 12, 13) && both.grid_x == 8 && both.grid_y == 8 && both.seen == 1, "two together, with the pixels of the larger one");
    failures.check(both.whole && both.even && !both.adds && light.adds, "whether there is light among it");
    failures.check(is(straight, 4, 4, 8, 8) && straight.even && !slanted.even && slanted.part.left < 4, "and whether its pixels lie straight");
    graphics.release_recordings();
}

void Tester::pictures() {
    const int tinted = graphics.add_shader("tint of a picture", kVertex, kTinted), page = graphics.add_surface(4, 4);
    const auto picture = [&](float left, uint32_t colour, float red, int texture) {
        const Graphics::Recording recording = record([&] {
            const float tint[4] = {red, 1, 1, 1};
            graphics.set_shader(tinted);
            graphics.set_uniform(graphics.find_uniform(tinted, "Tint"), tint, 4);
            box(left, 2, left + 4, 6, colour);
            graphics.set_shader(-1);
            if (texture) std::fill_n(graphics.quads(1, texture), 4, Vertex{left, 2, kWhite, 0, 0});
        });
        return graphics.picture_of(recording, left, 2);
    };
    graphics.set_target(canvas);
    const uint64_t first = picture(1, kRed, 0.5f, 0);
    failures.check(first != 0 && picture(7, kRed, 0.5f, 0) == first, "the same thing at another place is the same picture");
    failures.check(picture(1, kBlue, 0.5f, 0) != first && picture(1, kRed, 0.4f, 0) != first, "in another colour, or with other values of its shader, it is not");
    failures.check(picture(1, kRed, 0.5f, page) == 0, "nobody knows what comes from a surface");
    const Graphics::Recording other = record([&] {
        graphics.set_target(page);
        everywhere(kRed);
        graphics.reset_target();
    });
    failures.check(graphics.picture_of(other, 0, 0) == 0, "and what goes to one has to be drawn");
    graphics.reset_target();
    graphics.release_recordings();
    graphics.remove_texture(page);
}

void Tester::meshes() {
    const size_t blocks = graphics.count_blocks();
    std::vector<Corner> corners;
    for (int i = 0; i < 4; i++) {
        const float left = static_cast<float>(4 * i);
        corners.insert(corners.end(), {{left, 0, 0}, {left + 4, 0, 0}, {left + 4, 4, 0}, {left, 4, 0}});
    }
    const int mesh = graphics.add_mesh(corners.data(), corners.size() / 4), shader = graphics.add_shader("mesh", kVertex, kTinted);
    expect(draw(kBlue, [&] {
        graphics.set_shader(shader);
        const float colour[4] = {1, 0, 0, 1};
        graphics.set_uniform(graphics.find_uniform(shader, "Tint"), colour, 4);
        graphics.draw_mesh(mesh, 1, 1, graphics.plain().texture);
        graphics.draw_mesh(mesh, 2, 1, graphics.plain().texture);
        graphics.set_shader(-1);
    }), {4, 0, 8, 4}, kRed, kBlue, "a part of a mesh");
    failures.check(graphics.count_blocks() == blocks + 1, "a mesh is a block");
    graphics.remove_block(mesh);
    failures.check(graphics.count_blocks() == blocks, "that can be removed");
}

void Tester::marks() {
    const auto marked = [&](uint32_t colour) {
        return draw(kBlue, [&] {
            graphics.set_alpha_mark(0.25f);
            box(2, 2, 6, 6, colour);
            graphics.set_blend_mode(0);
        });
    };
    expect(marked(kRed), {2, 2, 4, 4}, 0x400000ff, kBlue, "alpha has the mark of what covers");
    expect(marked(0x800000ff), {2, 2, 4, 4}, 0x9f7f0080, kBlue, "or a part of it");
}

void Tester::clipped() {
    expect(draw(kBlue, [&] {
        graphics.set_clip({3, 4, 5, 6});
        everywhere(kRed);
    }), {3, 4, 5, 6}, kRed, kBlue, "only a part of the target");
    expect(draw(kBlue, [&] {
        graphics.set_clip({3, 4, 5, 6});
        graphics.set_view(0, 0, kSize, kSize, {0, 0, kSize, kSize});
        everywhere(kRed);
    }), {}, 0, kRed, "until there is another view");
}

void Tester::detail() {
    const size_t surfaces = graphics.count_surfaces();
    const int coarse = graphics.add_surface(kSize, kSize);
    const auto paint = [&] {
        graphics.set_target(coarse);
        box(4, 4, 12, 10, kRed);
        graphics.reset_target();
    };
    paint();
    graphics.set_detail(coarse, {0.5f, 0.5f});
    expect(pixels(coarse), {}, 0, 0, "a surface with other pixels is empty");
    failures.check(graphics.width(coarse) == kSize && graphics.detail(coarse).across == 0.5f, "but it says the same size");
    paint();
    expect(pixels(coarse), {4, 4, 8, 6}, kRed, 0, "and shows everything at the same place");
    expect(draw(kBlue, [&] { graphics.copy(canvas, 0, 0, coarse, {0, 0, kSize, kSize}); }), {4, 4, 8, 6}, kRed, 0, "also as a copy");
    graphics.set_detail(coarse, {2.5f, 1.5f});
    paint();
    expect(pixels(coarse), {4, 4, 8, 6}, kRed, 0, "it can have more pixels, too, and not as many more in both directions");
    // With 1.3 for one the port begins between two pixels, so it is moved to the next, and whoever draws that part finds it there.
    graphics.set_detail(coarse, {1.3f, 1.3f});
    graphics.set_target(coarse);
    graphics.set_view(0, 0, kSize, kSize, {5, 3, 10, 10});
    everywhere(kRed);
    graphics.reset_target();
    const Rectangle port = graphics.share(coarse, {5, 3, 15, 13}), other = graphics.share(coarse, {4, 4, 8, 8});
    failures.check(is_near(port.left * 21, 7) && is_near(port.right * 21, 20) && is_near(port.top * 21, 4) && is_near(port.bottom * 21, 17),
                   "what was drawn in a port has whole pixels");
    failures.check(is_near(other.left, 0.25) && is_near(other.bottom, 0.5), "and any other part its share of the whole");
    graphics.set_detail(coarse, {});
    graphics.remove_texture(coarse);
    failures.check(graphics.count_surfaces() == surfaces, "nothing is left of it");
}

// The last part of a picture lies over another one as well, just as it was. Only what is tied to something below it goes with that.
void Tester::rest() {
    struct Box {
        Area at;
        uint32_t colour;
    };
    const auto look = [&](uint32_t ground, const std::vector<Box>& boxes, const char* what) {
        std::vector<uint32_t> wanted(static_cast<size_t>(kSize * kSize), ground), found(wanted.size());
        for (const Box& one : boxes) {
            for (int i = 0; i < one.at.width * one.at.height; i++) wanted[static_cast<size_t>((one.at.y + i / one.at.width) * kSize + one.at.x + i % one.at.width)] = one.colour;
        }
        graphics.read(0, {0, 0, kSize, kSize}, reinterpret_cast<uint8_t*>(found.data()));
        failures.check(std::equal(wanted.begin(), wanted.end(), found.begin(), is_near), what);
    };
    const int painted = graphics.add_surface(4, 4);
    graphics.set_view(0, 0, kSize, kSize, {0, 0, kSize, kSize});
    graphics.clear(kGreen);
    const int whole = graphics.keep_rest();
    box(1, 1, 4, 3, kRed);
    graphics.tie({2, 1});
    graphics.set_target(painted);
    graphics.clear(kBlack);
    box(0, 0, 2, 4, kWhite);
    graphics.reset_target();
    Vertex* const corner = graphics.quads(1, painted);
    for (int i = 0; i < 4; i++) {
        const float right = i == 1 || i == 2 ? 1.0f : 0.0f, down = i > 1 ? 1.0f : 0.0f;
        corner[i] = {6 + 4 * right, 6 + 4 * down, kWhite, right, down};
    }
    graphics.untie();
    graphics.tie({0, 0});
    graphics.set_clip({12, 0, 2, 16});
    box(10, 2, 16, 4, kBlue);
    graphics.set_view(0, 0, kSize, kSize, {0, 0, kSize, kSize});
    graphics.untie();
    box(0, 15, 16, 16, kRed);
    graphics.end_rest();
    const Box beside{{1, 1, 3, 2}, kRed}, last{{0, 15, 16, 1}, kRed};
    look(kGreen, {beside, {{8, 7, 2, 4}, kWhite}, {{10, 7, 2, 4}, kBlack}, {{12, 2, 2, 2}, kBlue}, last}, "what is tied is drawn where it belongs in this picture");
    failures.check(graphics.has_rest(), "and it is kept");
    graphics.clear(kWhite);
    graphics.draw_rest(whole, {{-3, 4}, {1, 5}});
    look(kWhite, {beside, {{3, 10, 2, 4}, kWhite}, {{5, 10, 2, 4}, kBlack}, {{13, 7, 2, 2}, kBlue}, last}, "once more over another picture: it goes with that, also its clipping, but nothing on its surface does");
    graphics.clear(kBlue);
    graphics.draw_rest(whole, {{0, 0}, {0, 0}});
    look(kBlue, {beside, {{6, 6, 2, 4}, kWhite}, {{8, 6, 2, 4}, kBlack}, last}, "and back, as often as anybody wants");
    graphics.forget_rest();
    failures.check(!graphics.has_rest(), "nothing of it is left");
    graphics.clear(kGreen);
    box(1, 1, 4, 3, kRed);
    look(kGreen, {beside}, "and the next picture knows nothing of it");
    graphics.remove_texture(painted);

    // Two pictures beside each other in one window have one each, and what lies over both of them is a third one
    constexpr int kHalf = kSize / 2;
    int halves[2], over = 0;
    const auto place = [&](int left, int width) {
        graphics.set_window_place(left, 0);
        graphics.set_view(0, 0, static_cast<float>(width), kSize, {0, 0, width, kSize});
    };
    for (int i = 0; i < 2; i++) {
        place(i * kHalf, kHalf);
        box(0, 0, kHalf, kSize, i == 0 ? kGreen : kBlue);
        halves[i] = graphics.keep_rest();
        box(0, 0, 1, 1, kRed);
        graphics.tie({i, 0});
        box(2, 4, 4, 6, i == 0 ? kWhite : kBlack);
        graphics.untie();
        graphics.end_rest();
    }
    place(0, kSize);
    over = graphics.keep_rest();
    box(kHalf - 1, 0, kHalf + 1, kSize, kRed);
    graphics.end_rest();
    const Box right{{kHalf, 0, kHalf, kSize}, kBlue}, seam{{kHalf - 1, 0, 2, kSize}, kRed}, first{{0, 0, 1, 1}, kRed}, second{{kHalf, 0, 1, 1}, kRed};
    look(kGreen, {right, first, second, {{2, 4, 2, 2}, kWhite}, {{kHalf + 3, 4, 2, 2}, kBlack}, seam}, "two pictures beside each other, and something over both");
    for (int i = 0; i < 2; i++) {
        place(i * kHalf, kHalf);
        box(0, 0, kHalf, kSize, i == 0 ? kWhite : kGreen);
        graphics.draw_rest(halves[i], {{i == 0 ? 1 : -1, i == 0 ? 0 : 5}});
    }
    place(0, kSize);
    graphics.draw_rest(over);
    look(kWhite, {{{kHalf, 0, kHalf, kSize}, kGreen}, first, second, {{3, 4, 2, 2}, kWhite}, {{kHalf + 1, 9, 2, 2}, kBlack}, seam}, "once more: each of them in its place, with what is tied to it");
    graphics.forget_rest();
}

}  // namespace

int main() {
    if (!test::open_context(kSize, kSize)) return 1;
    Tester tester;
    std::string error;
    if (!tester.graphics.start(find, error)) return printf("%s\n", error.c_str()), 1;
    tester.graphics.set_window(kSize, kSize);
    tester.canvas = tester.graphics.add_surface(kSize, kSize);
    tester.kept();
    tester.within();
    tester.forgotten();
    tester.gone();
    tester.after();
    tester.elsewhere();
    tester.retouched();
    tester.in_depth();
    tester.variants();
    tester.shapes();
    tester.extents();
    tester.pictures();
    tester.meshes();
    tester.marks();
    tester.clipped();
    tester.detail();
    tester.rest();
    tester.graphics.stop();
    test::close_context();
    printf("%s, %d wrong\n", tester.failures.count ? "FAILED" : "good", tester.failures.count);
    return tester.failures.count ? 1 : 0;
}
