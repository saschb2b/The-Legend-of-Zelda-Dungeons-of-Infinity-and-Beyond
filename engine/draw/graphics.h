// The lower half of the drawing: textures, surfaces, shaders and triangles. It knows nothing of sprites, fonts or tiles.
//
// Drawing is only noted down here. submit() sends all of it to OpenGL: one buffer with every vertex that was collected, then
// the commands, each with just the state that differs from the command before. What is drawn with the same state as the thing
// before it becomes one command with it. So the graphics processor gets few and large pieces, and nothing ever waits for a
// buffer that the last picture still uses.
//
// Setting state costs nothing until something is drawn with it, and changing it back in between leaves no trace. So callers
// may set everything they need each time.
//
// Textures have numbers above 0, and a surface is a texture that can be drawn on. In place of a surface 0 means the window.
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#if defined(BEYOND_SDL_FLAT)
#include <functional>
#include <memory>
#endif
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/png.h"
#include "core/stopwatch.h"
#include "draw/gl.h"
#include "draw/matrix.h"
#include "draw/shader.h"

namespace beyond {

// A rectangle of pixels, y grows downwards.
struct Area {
    int x = 0, y = 0, width = 0, height = 0;
};

// The same with parts of pixels.
struct Rectangle {
    float left = 0, top = 0, right = 0, bottom = 0;
};

struct Vertex {
    float x = 0, y = 0;
    uint32_t colour = 0xffffffff;  // red in the lowest byte, then green, blue, alpha
    float u = 0, v = 0;            // 0 to 1 over the whole texture
};

// The same with a place in space, for shaders whose in_Position has three numbers. What they make of the colour and of u and v is
// up to them.
struct Corner {
    float x = 0, y = 0, z = 0;
    uint32_t colour = 0xffffffff;
    float u = 0, v = 0;
};

class Graphics {
public:
    // Needs a current OpenGL context, and so does stop(). False with a reason in `error` if something is missing.
    bool start(OpenGL::Find find, std::string& error, bool fine_colours = false);  // see OpenGL
    void stop();

    // --- When the context is lost ------------------------------------------------------------------------------------
    // The system of a phone and a browser may take the context away with all that is in it, mostly while nobody sees the program, and give a new
    // one. Here everything keeps its number then. What was made of pixels, corners or texts comes back by itself as soon as something is drawn
    // with it. That needs a copy of it, so where it can happen this comes before start().
    void keep_copies() { keeps_ = true; }
    // Some of what is drawn on may be a canvas for HDR, or stand for the window as one (set_bright, set_window_framebuffer). Also before start(), or renew().
    void expect_bright() { gl_.has_bright_canvases = true; }
    bool keeps_copies() const { return keeps_; }
    // The new context is current. Surfaces come back with nothing on them: who keeps something there asks is_blank() before he goes on with it.
    bool renew(OpenGL::Find find, std::string& error);
    // Whether nobody has drawn on it, since it was made or since then. Also if it does not exist
    bool is_blank(int surface) const { return slot_of(surface) == 0 || textures_[slot_of(surface)].is_blank; }
    // Some surfaces lose more than their picture, or less:
    enum class Fate : uint8_t {
        kBlank,
        kGone,   // The number names nothing any more. That is how scripts know it from GameMaker (surface_exists)
        kSaved,  // The picture comes back as well, as it was when save_pictures() has seen it
    };
    void set_fate(int surface, Fate fate);
    // Reads the pictures of these that have changed, until it has so many bytes. That waits for the graphics processor. False if there was none.
    bool save_pictures(size_t bytes);
    // Goes on preparing the shaders that the last pictures before the loss were drawn with. False if all of them are there.
    bool prepare_again();
    void not_again(const std::vector<int>& shaders);  // The next pictures have others in place of these.

    // -----------------------------------------------------------------------------------------------------------------
    void set_window(int width, int height);  // its size in pixels, whenever it changes
    // Where it begins in the framebuffer, counted from the left and from below, if that has more than this window.
    void set_window_place(int left, int below);
    // Something else stands for it from now on than what was bound in start(): a canvas on its way to the display (app/screen.h).
    void set_window_framebuffer(uint32_t framebuffer);
    void submit();                           // sends everything. By itself where it must be
    void end_picture();                      // the same once a picture is complete. Then nothing is left of its recordings either

    // Lets other code use OpenGL. suspend() sends everything before and leaves the present target bound with its port, but
    // blending, clipping, buffers and arrays of vertices off. The other code may then change what it likes, except for our textures
    // and buffers themselves. resume() sets everything anew.
    void suspend();
    void resume();
    uint32_t open_gl_texture(int texture) const { return textures_[slot_of(texture)].name; }
    uint32_t open_gl_framebuffer(int surface) const { return textures_[slot_of(surface)].framebuffer; }

    // --- Textures and surfaces ---------------------------------------------------------------------------------------
    int largest_texture() const { return largest_texture_; }  // side length in pixels
    size_t memory() const;  // bytes that all pictures have in the graphics chip, by their sizes
    size_t corners_memory() const;  // and the corners of everything that is drawn
    bool corners_read() const { return corners_read_; }       // whether the first half of a shader can have textures, too
    int add_texture(const Pixels& picture);
#if defined(BEYOND_SDL_FLAT)
    // Keep only the pages that have been drawn lately. The source outlives Drawing.
    int add_page(int width, int height, std::function<bool(Pixels&)> decode);
#endif
    // One with half of the memory: 5 bits for red, the highest ones, 6 for green and 5 for blue. All of it is there.
    int add_small_texture(int width, int height, const uint16_t* pixels);
    // One that is made a part at a time, because all of it at once would hold up a picture. Nobody may draw with it before the last part.
    // `comes_again`: whoever makes it does that once more after renew(), so nobody needs a copy.
    int add_empty_texture(int width, int height, bool small, bool comes_again = false);
    void fill_texture(int texture, const Area& part, const void* pixels);
    void fill_texture(int texture, int first, int rows, const void* pixels) { fill_texture(texture, {0, first, width(texture), rows}, pixels); }
    // This texture has a white pixel at this place. Plain colours use that, and so they need no change of the texture.
    void set_white(int texture, int x, int y);
    // From now on there are copies of it in half its size, in half of that and so on, so nothing shimmers where it is shown small and filtered.
    // Its sides must be powers of two. Those of a surface show what lies on it now.
    void add_smaller(int texture);
    void remove_texture(int texture);  // also a surface, unless it is set as target. What was drawn with it before stays
    int width(int texture) const { return textures_[slot_of(texture)].width; }  // 0 if it does not exist
    int height(int texture) const { return textures_[slot_of(texture)].height; }

    int add_surface(int width, int height);  // transparent black
    int add_small_surface(int width, int height);  // black, with as few colours as a small texture
    bool is_surface(int texture) const { return textures_[slot_of(texture)].framebuffer != 0; }
    void resize_surface(int surface, int width, int height);  // empties it
    // How many pixels a surface has in a row and in a column for each one that its size names. Whoever draws on it or with it notices
    // nothing. For a picture that is not as large as the place on the screen where it is shown.
    struct Detail {
        float across = 1, down = 1;
        bool operator==(const Detail& other) const { return across == other.across && down == other.down; }
        bool operator!=(const Detail& other) const { return !(*this == other); }
        Area pixels(const Area& area) const;  // where an area of the surface lies among them
    };
    void set_detail(int surface, Detail detail);  // empties it
    Detail detail(int surface) const { return textures_[slot_of(surface)].detail; }
    // Colours on a surface can be brighter than white, for a display with HDR: its numbers go on above 1 then, and below 0. They have 16 bits each,
    // so it takes twice the memory. Empties it if that changes. Where the device cannot do it, it stays as it is.
    void set_bright(int surface, bool is_bright);
    bool is_bright(int surface) const { return textures_[slot_of(surface)].bright; }
    // From now on a surface knows how far away everything on it is (set_depth). Gives the texture that says so, from 0 to 1, for whoever draws with the
    // finished picture. It goes with the surface.
    int add_depth(int surface);
    bool has_depths();  // whether there are any here. The first question tries it
    // Where a part of a texture begins and ends in it, from 0 to 1. What a view has drawn in its port is found again to the pixel.
    Rectangle share(int texture, const Rectangle& part) const;
    // Copies all four channels of a part of a texture as they are. The part must lie within it, here as in read().
    void copy(int surface, int x, int y, int source, const Area& part);
    // Gives the pixels of a part, 4 bytes each, row by row from the top. Waits for the graphics processor, so not in every picture.
    void read(int surface, const Area& part, uint8_t* rgba);
#if defined(__3DS__)
    void read_tile(int texture, const Area& part, uint32_t* pixels);
#endif
    // The same as it was after the last submit(). What has been noted down since then waits, so no target has to be entered again.
    void read_sent(int surface, const Area& part, uint8_t* rgba);

    // --- Where the drawing goes --------------------------------------------------------------------------------------
    // Draws on a surface from now on, whose pixels are the coordinates. reset_target() goes back to the one before and its view.
    bool set_target(int surface);
    bool reset_target();
    int target_count() const { return static_cast<int>(targets_.size()); }  // how many reset_target could take back
    int target() const { return number_of(state_.target); }
    // Shows this part of the room in the port, a rectangle of the target. Nothing outside of the port is drawn on. The world
    // matrix changes nothing any more afterwards.
    void set_view(float x, float y, float width, float height, const Area& port);

    // Draws only on this part of the target, until the view or the target changes. An empty one is all of it.
    void set_clip(const Area& part);
    // Bound all views and clips on this target until an empty area releases it. For two cameras sharing a canvas.
    void limit_view(const Area& part);

    const Area& port() const { return state_.port; }
    Rectangle visible() const;  // what the port shows of the coordinates. If the matrices turn them, a box around it
    // Whether nothing can be seen between these corners, because all of them lie past the same edge of the view. Never while something
    // is being recorded, which another view may show later.
    bool is_beside(const Vertex* corners, int count);

    enum MatrixKind { kView = 0, kProjection = 1, kWorld = 2 };  // GameMaker's numbers
    const Matrix& matrix(MatrixKind kind) const { return matrix_[kind]; }
    void set_matrix(MatrixKind kind, const Matrix& matrix);

    // --- State -------------------------------------------------------------------------------------------------------
    // GameMaker's numbers: modes 0 normal, 1 add, 2 max, 3 subtract. Factors 1 zero, 2 one, 3 source colour, 4 its inverse,
    // 5 source alpha, 6, 7 target alpha, 8, 9 target colour, 10, 11 source alpha saturate.
    void set_blend_mode(int mode);
    void set_blend_factors(int source, int target, int source_alpha, int target_alpha);
    // Until factors are set again the greater one of what is drawn and what is there stays, in each of the four numbers for itself. A system that cannot do that
    // adds them so that nothing gets above 1.
    void set_blend_most();
    void set_blending(bool on);
    bool blending() const { return state_.blending != 0; }
    void set_colour_writes(bool red, bool green, bool blue, bool alpha);
    // The alpha channel is not needed for blending where everything behind is opaque, so it can keep another number for each pixel:
    // what is drawn from now on leaves this one there, from 0 to 1, as far as it covers what is behind it.
    void set_alpha_mark(float mark);
    // On a surface with depths: what lies behind something that is there already is left out, and what is drawn hides whatever comes later behind it.
    // What lies right on something else comes a little nearer for that. One-sided is what has nothing behind its faces: from there one sees through it.
    // The same is what has left its depths before: of all its faces each pixel gets the first one only, so it can shine through as one thing.
    static constexpr uint32_t kTested = 1, kHiding = 2, kNearer = 4, kOneSided = 8, kSameDepth = 16;
    void set_depth(uint32_t how);
    uint32_t depth() const { return state_.depth; }
    void clear_depth();
    void set_filter(bool on);
    bool filter() const { return filter_; }

    // All of that, with the target, the view, the matrices, the shader and its textures: everything that drawing depends on, except
    // for the values of the uniforms. For code that draws something of its own in between and then puts everything back.
    struct Settings;
    Settings settings() const;
    void set_settings(const Settings& settings);

    // --- Shaders -----------------------------------------------------------------------------------------------------
    // Gives its number. Those of the game file come first, so that scripts find them. The texts must stay. They are translated when
    // they are first used, which takes a while.
    int add_shader(std::string_view name, std::string_view vertex, std::string_view fragment);
    // A shader that was made by adding something to another one. A recording that was drawn with that other one can be drawn with
    // this, and keeps the values of all uniforms and samplers that both have.
    int add_variant(int original, std::string_view name, std::string_view vertex, std::string_view fragment);
    std::string_view shader_name(int shader) const { return shaders_[index(shader)].name; }
    std::string_view vertex_text(int shader) const { return shaders_[index(shader)].vertex; }
    std::string_view fragment_text(int shader) const { return shaders_[index(shader)].fragment; }
    int find_shader(std::string_view name) const;  // -1 if there is none
    std::vector<int> find_shaders(std::string_view begin) const;  // all whose names begin like this
    bool shader_works(int shader) { return working_shader(shader) != nullptr; }
    // For who knows early which shader he will need: does a part of the work, a third of it or so. False if there is none to do now, either
    // because it is prepared, or because the system still translates it while the program goes on.
    bool prepare_shader(int shader);
    // Hand a shader to the driver without asking for the result of this one or any other.
    bool send_ahead(int shader);
    bool sends_together() const;
    bool is_prepared(int shader) const { return shader < 0 || (shaders_[index(shader)].is_done() && (!gl_.mixes_uniforms || are_settled(shader))); }
    bool was_kept(int shader) const { return shaders_[index(shader)].was_kept; }  // from the last start, so that nobody had to translate it now
    // Whether the system translates on the side while the program goes on, and how many it has there now, as far as it says.
    bool translates_on_the_side() const { return gl_.on_the_side; }
    int count_under_way() const;
    // Goes on with all that somebody has begun to prepare, and begins no others. False if nothing is left of them.
    bool finish_shaders();
    // All its uniforms are 0 again, as in the beginning.
    void clear_uniforms(int shader);
    // From now on every translated program is noted for the next start of the program, and `file` has those that programs_to_keep() gave to the
    // last one. `version` is ours: another one begins anew. Only for systems that give programs out and do not keep them by themselves, as
    // Mesa and Android do, unless `anyway`.
    enum class Keeping { kHere, kBySystem, kNowhere };
    Keeping keep_programs(std::vector<uint8_t> file, std::string_view version, bool anyway);
    // It ends when the driver turns out to be quicker without it, because it keeps them itself.
    bool keeps_programs() const { return programs_.is_open(); }
    int count_kept() const { return programs_.count(); }  // so many of them it has now
    // Takes all programs that another one has translated in the same context. Whoever has the same texts here finds them ready.
    void take_over(Graphics& other);
    // Whoever wanted them has them now: nothing is kept any more, and the others are gone.
    void forget_programs();
    // So many shaders are prepared, and so many of them came from the last start.
    struct Prepared {
        int all = 0, kept = 0;
    };
    Prepared count_prepared() const;
    // For the next start, if there is something new since the last question, and after the first start what `file` had. nullptr if not.
    const std::vector<uint8_t>* programs_to_keep() { return programs_.has_news() ? &programs_.take() : nullptr; }
    // Shaders used in a new way since the last picture reached the display. Only needed for the start.
    void note_first_drawings(bool on) { notes_ways_ = on || tells_ways_; }
    const std::vector<std::string_view>& first_drawings() const { return first_drawings_; }
    void clear_first_drawings() { first_drawings_.clear(); }
    // The names of all shaders that somebody has used before they were prepared, so that the picture had to wait for them.
    const std::vector<std::string_view>& late_shaders() const { return late_shaders_; }
    Stopwatch late_time, driver_time;  // so long for these, and until the system had taken what was sent to it and had given pixels back
    void set_shader(int shader);  // -1 for normal drawing
    int shader() const { return state_.shader; }
    int find_uniform(int shader, std::string_view name);  // -1 if there is none
    int find_sampler(int shader, std::string_view name);  // the number of its stage, -1 if there is none
    // Uniforms of the present shader. They keep their values. An unknown number is ignored.
    template <typename Number>
    void set_uniform(int uniform, const Number* values, size_t count) {
        if (state_.shader < 0) return;
        shaders_[index(state_.shader)].set(uniform, values, count);
        changed_ = true;
    }
    // The texture that a sampler other than gm_BaseTexture reads. `sampling` 0 does as set_filter says.
    static constexpr uint32_t kFiltered = 1, kRepeated = 2;
    void set_stage(int stage, int texture, uint32_t sampling = 0);

    // --- Drawing -----------------------------------------------------------------------------------------------------
    // Clears the target, or only the present view's port.
    void clear(uint32_t colour);

    // Room for this many quads of 4 vertices each, or lines of 2, to be filled at once: at least 1, at most kMostQuads. A quad's
    // corners go around it, from the top left as the picture sees it.
    static constexpr int kMostQuads = 16384;
    Vertex* quads(int count, int texture) { return collect(Command::kQuads, texture, 4 * static_cast<uint32_t>(count)); }
    Vertex* lines(int count, int texture) { return collect(Command::kLines, texture, 2 * static_cast<uint32_t>(count)); }

    // The texture and the place in it to use for plain colours.
    struct Plain {
        int texture;
        float u, v;
    };
    Plain plain() const;

    // A piece of quads with a buffer of its own, for what stays the same from picture to picture.
    int add_block();
    void remove_block(int block);
    bool is_waiting(int block) const;  // whether it is still to be sent. Then remove_block sends everything
    void fill_block(int block, const Vertex* vertices, int quads);
    void draw_block(int block, int texture);

    // The same in space: a block of quads that never changes, of which parts can be drawn. The two triangles of a quad meet between
    // its first and its third corner. Corners that several quads have in common are sent once (shared_corners.h). remove_block takes it away again.
    int add_mesh(const Corner* corners, size_t quads, bool one_sided = false);  // so if parts of it are drawn that way
    void draw_mesh(int mesh, uint32_t first_quad, uint32_t quads, int texture);
    void fill_mesh(int mesh, const Corner* corners, size_t quads);  // For one that does change: it has these from now on
    size_t bytes_of(int block) const;  // that the graphics processor keeps of it
    size_t count_blocks() const;  // also meshes. For tests: whoever made some takes them away again
    size_t count_surfaces() const;

    // --- Keeping a drawing for later ---------------------------------------------------------------------------------
    // What is drawn from begin_recording() to end_recording() is kept and not sent. draw_recording() draws it, as often as needed,
    // with the present target, port, view, projection and colour writes. Only a view or a projection that was set after
    // begin_recording() stays, and so does what goes to other surfaces. A recording can lie within another one and belongs to both
    // then. All of them are gone after end_picture(). Whoever needs his no longer may call release_recordings() before. One that is gone is empty.
    struct Recording {
        uint32_t first = 0, count = 0;  // commands
        uint32_t matrices = 0;          // at the beginning
        int target = 0;
        uint32_t releases = 0;          // so often had all of them gone before
    };
    void begin_recording();
    Recording end_recording();
    void release_recordings();
    // What is different from the first time.
    struct Retouch {
        int shader = -1;             // in place of normal drawing
        int variant = -1;            // made by add_variant, in place of its original
        enum Blending {
            kSame,                   // as it was
            kNewAlpha,               // but what it leaves in the alpha channel as set now
            kNew,                    // as set now
        } blending = kSame;
        bool only_covering = false;  // leaves out what only adds light
    };
    void draw_recording(const Recording& recording, const Retouch& retouch);
    // Only what goes to other surfaces, for whoever does not show the rest.
    void draw_elsewhere(const Recording& recording);
    // Draws only the shapes in a recording, with everything as set now: the quads of what covers something, moved by a matrix that
    // leaves them flat. Each has this colour, all four numbers of it times the alpha that it had in normal drawing. For shadows.
    void draw_shapes(const Recording& recording, const Matrix& move, uint32_t colour);
    // Where the quads of a recording lie in the coordinates in which it was drawn, those that cover something and those that add light.
    // With this shader a uniform says how much they cover, and not their corners.
    struct Extent {
        Rectangle part;                  // around all of them. Empty if there are none
        float grid_x = 0, grid_y = 0;    // the corner of the largest one
        bool whole = true;               // there is nothing but quads with the same view
        bool even = true;                // all show their pictures as they are, on one grid of pixels, neither stretched nor turned
        bool adds = false;               // some add light
        float seen = 0;                  // the most that a quad covers what is behind it, from 0 to 1
    };
    Extent extent_of(const Recording& recording, int shader = -1, int cover = -1) const;
    // The plain colours that a recording lays over all of this part of the room, one after the other, as far as it blends normally.
    void add_covers(const Recording& recording, const Rectangle& part, std::vector<uint32_t>& colours) const;
    // Tells recordings apart by what they show: which parts of which pictures, and where these lie from that place on, in whole pixels.
    struct Mark {
        uint64_t sum = 0;
        bool plain = true;               // all is there, in its own colours
    };
    Mark mark_of(const Recording& recording, double left, double top) const;
    // A number for all that decides what a recording shows, seen from that place on: pictures, places, colours, shaders and their values. With the
    // same number it shows the same. 0 if nobody can say, because it draws from a surface, or something other than quads, or somewhere else.
    uint64_t picture_of(const Recording& recording, double left, double top) const;

    // --- The last part of a picture once more: rest.cpp ----------------------------------------------------------------
    // For pictures between two steps of the game (view/between.h), where only what lies below that part is different. What is drawn from keep_rest()
    // to end_rest() is sent as always, but kept as well, and so are the recordings of this picture. draw_rest() draws it once more, exactly as it was.
    // Where several pictures lie beside each other in one window each of them has such a part, and maybe what lies over all of them has one as well:
    // keep_rest() begins the next one and gives its number. forget_rest() lets go of all that, and has to come before the next picture.
    int keep_rest();
    void end_rest();
    // What is drawn from tie() to untie() stands beside something in what lies below, and goes with that by whole pixels of the window: by so many now, and
    // by others when it is drawn once more, which are given in the order of these calls.
    struct Shift {
        int across = 0, down = 0;
    };
    void tie(const Shift& by);
    void untie();
    void draw_rest(int number, const std::vector<Shift>& ties = {});
    void forget_rest();
    bool has_rest() const { return rest_goes_ == kIsKept; }
    size_t rest_memory() const;  // so many bytes are kept for it

    // --- Pictures that nobody sees: left_out.cpp -----------------------------------------------------------------------
    // A test often looks at one picture of many. The graphics chip need not draw the others: all is noted down as always, and what is drawn on something
    // that stays is drawn. Only what a picture has for itself is left out, which is the window and every fleeting surface. If a later one looks at the
    // last picture after all, as a menu does that lies over it, that one is drawn then, just as it would have been.
    enum class Seen : uint8_t {
        kWhole,  // Somebody looks at it.
        kSoon,   // Somebody looks at one of the next. So what this one takes over from the last one is there for the next one, too.
        kNobody,
    };
    // A picture can have something of the one before it, which has something of the one before that, and each time it is less. After so many nothing can be
    // seen of it any more.
    static const uint32_t kEchoes;
    void begin_picture(Seen seen);  // before anything of a picture is drawn. Without this all of them are whole
    // Every picture draws on this one anew. Its first drawing clears all of it, or `covers` it.
    void set_fleeting(int surface, bool covers = false);
    // Nobody looks at what lies on it until somebody draws on it again.
    void let_go(int surface);
    void draw_last();  // Somebody looks at the window, which still shows the last picture.
    bool has_missed() const { return has_missed_; }  // Somebody needed what is gone. So the pictures since then are not right
    size_t count_left_out() const { return left_out_.size(); }  // for tests: parts of this picture and the last one

    // --- A picture in portions: portions.cpp ---------------------------------------------------------------------------
    // Some drivers do the last work on a shader when something is drawn with it for the first time, and once more for another blending or another kind of
    // surface. On one PC that made three seconds for the first picture of a view. So such a picture can go out in portions, while others show that the
    // program goes on: what is drawn from hold_back() to end_holding() waits. Not on the window, because others draw there in the meantime.
    void hold_back();
    void end_holding();
    // Sends as much of it as the graphics chip gets through with in so many seconds, and at least one drawing. False if nothing is left. Whoever needs
    // something of it before that, or changes what it is drawn with, sends all of it by that.
    bool send_portion(double seconds);
    void send_held();
    bool has_held() const { return !held_.empty(); }
    size_t count_held() const;  // drawings

private:
    // A place for a texture. Its number is made of the place and of how often that was used before, so that the number of a
    // removed texture does not name the next one. Place 0 stays empty and stands for everything that does not exist.
    struct Texture {
        uint32_t name = 0;           // 0 for one that was lost, until somebody needs it
        uint32_t framebuffer = 0;    // only surfaces have one
        int width = 0, height = 0;   // 0 for a free place
        bool small = false;          // it has 2 bytes for a pixel
        bool bright = false;         // or 8
        int depths = 0;              // of a surface: the place of the texture with its depths,
        int depths_of = 0;           // and of that one the place of the surface
        Detail detail;
        Area port;                   // the last one that was a part of it
        uint32_t sampling = 0;       // as OpenGL knows it
        bool has_smaller = false;
        int uses = 0;
        float white_u = -1, white_v = -1;
        std::vector<uint8_t> copy;   // of its pixels
        // Of a surface:
        Fate fate = Fate::kBlank;
        bool is_blank = false;       // Nobody has drawn on it yet,
        bool is_lost = false;        // because its picture has gone with the context.
        bool is_changed = false;     // Somebody has since the copy was made.
        bool is_fleeting = false, is_covered = false;  // see set_fleeting()
        uint32_t begun = 0, removed = 0;  // the last picture that has drawn on it, and the one that has removed it
        uint32_t changed = 0;        // the last pass that lies on it, or when it got other pixels
        uint32_t left_out = 0;       // the last one that should lie there,
        uint32_t forgotten = 0;      // and the last one of those that nobody can draw any more
        uint32_t echoes = kAll;      // of so many pictures before
        bool is_stale() const { return left_out > changed; }
        size_t bytes() const { return static_cast<size_t>(width) * static_cast<size_t>(height) * (small ? 2 : bright ? 8 : 4); }
    };
    static constexpr int kPlaces = 65536;
    static constexpr uint32_t kAll = 0xffffffff, kNoPicture = 0xffffffff;
    static constexpr uint32_t kUnknown = 4;  // for `sampling`

    struct Block {
#if defined(BEYOND_SDL_FLAT)
        std::vector<Vertex> flat;
#endif
        bool exists = false;         // or the number is free
        uint32_t buffer = 0;         // 0 for one that was lost, until somebody needs it, or that has no corners yet
        std::vector<uint8_t> copy;   // of its corners
        uint32_t order = 0;          // the buffer that says which of its corners make a quad, or 0 if each has four of its own
        std::vector<uint16_t> order_copy;
        std::vector<uint32_t> firsts;  // the first corner of each kMostQuads quads, then
        int quads = 0;
        size_t bytes = 0;            // of both buffers
        bool solid = false;          // made of Corners
        uint32_t used = 0;           // number of the submit that draws it next
    };

    // The blend factors of the scripts, and the constant alpha for a mark.
    static constexpr uint32_t kFactors[] = {gl::kZero, gl::kOne, gl::kSourceColour, gl::kOneMinusSourceColour, gl::kSourceAlpha,
                                            gl::kOneMinusSourceAlpha, gl::kTargetAlpha, gl::kOneMinusTargetAlpha, gl::kTargetColour,
                                            gl::kOneMinusTargetColour, gl::kSourceAlphaSaturate, gl::kConstantAlpha};

    // Everything a drawing depends on, compared byte by byte. Textures and the target are places in textures_.
    struct State {
        int target = 0;
        Area port, clip;             // an empty clip is none
        uint32_t matrices = 0;       // place in matrices_
        int shader = -1;
        uint32_t uniforms = 0;       // place in uniform_places_
        int textures[Shader::kStages] = {};
        uint32_t sampling = 0;       // 2 bits for each stage
        uint32_t blending = 1;
        uint32_t factors[4] = {gl::kSourceAlpha, gl::kOneMinusSourceAlpha, gl::kSourceAlpha, gl::kOneMinusSourceAlpha};
        uint32_t most = 0;           // 1: the greater one stays, whatever the factors are
        uint32_t writes = 15;        // bits for red, green, blue, alpha
        uint32_t mark = 0;           // for the factor kConstantAlpha, 0 to 255
        uint32_t depth = 0;          // kTested and so on
    };

    struct Matrices {
        uint32_t number = 0;
        Matrix view, projection, world, world_view, world_view_projection;  // in the order of gm_Matrices
    };

    struct Command {
        enum Kind { kQuads, kLines, kBlock, kClear, kClearDepth, kDone } kind = kQuads;
        bool is_clearing() const { return kind == kClear || kind == kClearDepth; }
        uint32_t first = 0;          // vertex, or the colour
        uint32_t count = 0;          // of vertices
        State state;
        int block = 0;               // that has the vertices
        int tie = 0;                 // place in ties_, from 1 on, or 0 for what is not tied
    };

    // Commands that follow each other on the same target.
    struct Pass {
        int target = 0;
        uint32_t first = 0, count = 0;  // commands
        int next = -1, last = -1;       // of the passes that go on with it. `last` counts only in the first of them
        int reads[32] = {};             // the surfaces that all of them draw from, then 0. Without a 0 there may be more
        uint32_t serial = 0;            // Passes are counted from the start of the program,
        bool begins_anew = false;       // and nothing is left of what lay there before this one.
        bool is_wanted = false, is_drawn = false;
        void read(int surface);
        bool needs(int surface) const;
    };

    // What was noted down for one submit and is not drawn, with all that belongs to it
    struct LeftOut {
        uint32_t picture = 0, began = 0, used = 0;
        std::vector<Pass> passes;
        std::vector<Command> commands;
        std::vector<Block> blocks;      // with the buffers that they had
        std::vector<Vertex> vertices;
        std::vector<Matrices> matrices;
        std::vector<uint32_t> uniform_values, uniform_places;
    };

    // The same for one that goes out in portions
    struct Held {
        LeftOut lists;                  // its commands in the order in which they go
        size_t next = 0;                // of them
        uint32_t buffer = 0;            // with its vertices, from the first portion on
    };

    struct Target {
        int surface = 0;
        Area port, clip;
        Matrix view, projection;
    };

    static size_t index(int number) { return static_cast<size_t>(number); }
    size_t slot_of(int texture) const {
        const size_t slot = index(texture) % kPlaces;
        return texture > 0 && slot < textures_.size() && textures_[slot].uses == texture / kPlaces ? slot : 0;
    }
    int number_of(int slot) const { return slot + textures_[index(slot)].uses * kPlaces; }
    int readable(int texture) {      // its place, or that of a white one if it does not exist
        const size_t slot = slot_of(texture);
        Texture& one = textures_[slot];
        if (slot) bring_back(one);
        if (one.is_lost) tell_lost(one);
        if (one.is_stale() && began_ == kNoPicture) draw_after_all(slot);
        return slot ? static_cast<int>(slot) : white_;
    }

    Shader* working_shader(int shader);
    void end_shader(Shader& shader);
    static void find_switches(Shader& shader);
    void settle(int number);
    bool are_settled(int shader) const;
    bool prepare_settled(int shader);
    void use_settled();
    bool open(OpenGL::Find find, std::string& error);
    std::string maker() const;
    void keep_only_its_own();
    size_t new_place(int width, int height, bool small);
    int add_texture(int width, int height, bool small, const void* pixels);
    void make_texture(Texture& texture, const void* pixels, bool has_room = false);
    void bring_back(Texture& texture) {
        if (!texture.name) make_texture(texture, texture.copy.empty() ? nullptr : texture.copy.data());
    }
    int add_surface(int width, int height, bool small);
    void make_surface(size_t slot, const void* pixels, bool has_room = false);
    void make_room(int surface);
    void set_pixels(const Texture& texture, const void* pixels);
    void delete_texture(size_t slot);
    void empty_surface(size_t slot);
    void give_pixels(size_t slot);
    void give_depths(size_t slot);
    void tell_lost(const Texture& surface);
    void read_coarse(int surface, const Area& part, uint8_t* rgba);
    size_t new_block();
    void fill(Block& block, const void* corners, size_t size);
    void put_in_order(Block& block, const std::vector<uint16_t>& order);
    void delete_buffer(uint32_t buffer);
    void draw_part(int block, uint32_t first, uint32_t count, int texture);
    Target present_target() const;
    void use_target(const Target& target);
    void change_matrices();

    std::vector<Command>& noted() { return recordings_.empty() ? commands_ : recorded_; }
    void send_once(Command& kept);
    void change(int target) {  // Somebody draws on this one.
        Texture& texture = textures_[index(target)];
        texture.is_blank = texture.is_lost = false;
        texture.is_changed = true;
    }
    Command& note(Command::Kind kind, int slot);
    void note_matrices();
    void note_matrices(const Matrix& view, const Matrix& projection, const Matrix& world);
    void note_uniforms(Shader& shader);
    void exchange_shader(State& state, int shader);
    uint32_t end_of(const Recording& recording) const;
    bool have_same_view(uint32_t one, uint32_t other) const;  // places in matrices_
    uint64_t sum_of_uniform(size_t number, uint32_t place, size_t count) const;
    Vertex* collect(Command::Kind kind, int texture, uint32_t count);

    void add_to_rest();
    void move_tied();
    void find_passes();
    void send_passes();
    void send_vertices();
    void order_passes();
    bool join_later(size_t place, int number);
    void send(const Command& command);
    void send_target(const State& state);
    void note_drawing(const Command& command);
    void send_shader(const State& state);
    void send_uniform(const Shader::Uniform& uniform, const uint32_t* values);
    void send_small(const Shader& shader);
    void send_textures(const State& state);
    void send_blending(const State& state);
    void send_depth(const State& state);
    void use_vertices(uint32_t buffer, uint32_t first, bool solid = false);
    void use_order(uint32_t buffer);
    void bind_texture(int stage, uint32_t name);

    void choose_passes();
    void begin_passes();
    bool is_cleared(const Command& command) const;
    int drawn_as(int slot) const;
    bool is_new(const Pass& pass);
    bool is_new(const Command& command);
    void ask(Pass& pass, const std::vector<Command>& commands);
    void note_drawn(Pass& pass, const std::vector<Command>& commands, uint32_t began);
    void put_aside(Pass pass, LeftOut& to) const;
    void keep_aside();
    void catch_up();
    void draw_after_all(size_t slot);
    void draw_left_out(LeftOut& from);
    void exchange_lists(LeftOut& with);
    // The number of the submit tells whose lists of uniforms those are that a shader had last. So what comes later than it was noted down needs one, too.
    // Gives the present one.
    uint32_t begin_older() { return std::exchange(submits_, kCaught + ++catches_); }

    void hold_passes();
    bool send_held(Held& from, double until);
    void wait_for(const Command& command);
    bool is_held(size_t slot, bool but_empties = false) const;
    void submit_for(size_t slot);
    void submit_drawn(size_t slot);

    // What is left out or held back may still need what somebody removes now.
    bool keeps_removed() const { return watches_ || holds_back_ || !held_.empty(); }
    void remove_later(size_t slot, uint32_t buffer) { later_.push_back({picture_, slot, buffer}); }

#if defined(BEYOND_SDL_FLAT)
    friend class SdlFlat;
    std::shared_ptr<class SdlFlat> flat_;
#endif
    OpenGL gl_;
    int largest_texture_ = 0;
    bool tried_depths_ = false, depths_work_ = false;  // has_depths
    bool corners_read_ = false;
    int window_width_ = 0, window_height_ = 0;
    int window_left_ = 0, window_below_ = 0;
    uint32_t window_framebuffer_ = 0;
    bool can_be_bright_ = true;             // as far as anybody knows
    std::vector<Texture> textures_ = std::vector<Texture>(1);
    std::vector<size_t> free_textures_;     // places without a texture
    std::vector<size_t> removed_textures_;  // that the commands may still use
    std::vector<size_t> spare_surfaces_;    // removed ones that wait for a new surface of their size
    std::vector<Block> blocks_ = std::vector<Block>(1);
    std::vector<Shader> shaders_;
    bool notes_ways_ = false, tells_ways_ = false;
    std::vector<std::string_view> late_shaders_, first_drawings_;
    std::deque<std::string> settled_texts_;  // the names and texts of those that settle() has added
    KeptPrograms programs_;
    std::string version_;  // ours, for them
    std::vector<int> again_;                // shaders that have to be prepared once more after a loss
    bool keeps_ = false;                    // copies
    bool told_lost_ = false;                // since the last loss
    int white_ = 0;                         // in place of a texture that does not exist
    int plain_ = 0;                         // the last one with a white pixel

    // What scripts and the drawing functions have set.
    State state_;
    int limited_ = -1;
    Area limit_;
    Matrix matrix_[3];
    bool filter_ = false;
    int stage_textures_[Shader::kStages] = {};
    uint32_t stage_sampling_[Shader::kStages] = {};
    std::vector<Target> targets_;
    bool changed_ = true;           // state_ or a uniform since the last command
    bool matrices_changed_ = true;
    std::optional<Rectangle> seen_;  // what visible() says, if anybody has asked since the last change of the matrices

    // What is noted down until the next submit, or longer as long as there are recordings.
    std::vector<Command> commands_;
    std::vector<Command> recorded_;           // of all recordings
    std::vector<Recording> recordings_;       // that have begun and not ended yet
    uint32_t releases_ = 0;
    size_t barrier_ = 0;                      // the present list's commands before this one are complete
    size_t free_spares_ = 0;                  // of spare_surfaces_ the first ones, which no recording needs
    std::vector<Vertex> vertices_;            // the first used_ of them. It only grows
    uint32_t used_ = 0;
    std::vector<Matrices> matrices_;
    uint32_t matrices_number_ = 0;            // counts up with every change of the matrices
    std::vector<uint32_t> uniform_values_;
    std::vector<uint32_t> uniform_places_;    // lists with the place of each of a shader's uniforms in uniform_values_
    struct Sum {
        uint32_t submit = 0, place = 0;
        uint64_t sum = 0;
    };
    mutable Sum uniform_sums_[32];            // of the uniforms that are long lists, by their numbers. All things in a room share those of its lamps
    std::vector<Pass> passes_;
    std::vector<int> order_;                  // of the passes
    uint32_t submits_ = 1;
    enum { kNoRest, kIsBeingDrawn, kIsKept } rest_goes_ = kNoRest;
    std::vector<Command> rest_;               // of the picture (keep_rest), and of those beside it
    struct Rest {
        size_t command = 0, tie = 0;
    };
    std::vector<Rest> rests_;                 // where each of these parts begins in rest_ and in ties_
    size_t rest_from_ = 0;                    // the first of commands_ that belongs to the present one
    std::vector<Shift> ties_;                 // of this picture
    int tie_ = 0;                             // the one that is being drawn

    // Pictures that nobody sees
    bool watches_ = false, has_missed_ = false;
    Seen audience_ = Seen::kWhole;
    uint32_t picture_ = 0, serial_ = 0;       // the numbers of this one and of the last pass
    uint32_t began_ = kNoPicture;             // the last pass of the picture before, while one is being drawn
    static constexpr uint32_t kCaught = 0x80000000;
    uint32_t catches_ = 0;                    // so often something was drawn later, with a number from kCaught on in place of the submit's
    std::vector<uint8_t> needed_;             // for each texture whether a pass that comes later needs what lies on it
    std::vector<uint64_t> tried_;             // the kinds of drawing that the graphics chip has seen
    std::vector<int> echoes_;                 // fleeting surfaces of the last picture that this one has drawn with
    std::vector<LeftOut> left_out_;           // of the last picture and of this one
    std::vector<LeftOut> spare_left_out_;     // older ones, for their memory
    LeftOut aside_;                           // of the present submit
    struct Removed {
        uint32_t picture;
        size_t slot;
        uint32_t buffer;                      // 0 for a texture
    };
    std::vector<Removed> later_;              // what is left out may still need it
    void delete_removed(std::vector<Removed>::iterator from);  // to the end
    bool holds_back_ = false;
    std::deque<Held> held_;
    struct {
        double last = 0;                      // when the graphics chip was through with everything,
        int missing = 0, after = 1;           // so many new kinds of drawing since then, and after how many somebody waits for it again
    } looks_;

    // What OpenGL has been told, so that nothing is told twice.
    static constexpr int kNoTarget = -1;      // in place of the target after another part has used OpenGL's
    struct Sent {
        bool nothing = true;                  // is known, so everything has to be sent
        State state;
        uint32_t program = 0;
        int stage = -1;
        uint32_t textures[Shader::kStages] = {};
        uint32_t buffer = 0, first = 0, order = 0;
        bool clipping = false;
    } sent_;
    // The order of the corners for quads that have nothing in common. Their triangles go around in different ways in the first one, and in the same way in the other.
    uint32_t indices_ = 0, turning_ = 0;
    static constexpr int kBuffers = 4;        // taken in turns, so that a picture never waits for the one before
    uint32_t buffers_[kBuffers] = {};
    size_t buffer_sizes_[kBuffers] = {};
    int buffer_ = 0;
    uint32_t own_program_ = 0;                // for normal drawing
    int own_matrix_ = -1;
    uint32_t own_matrices_sent_ = 0;
};

struct Graphics::Settings {
private:
    friend class Graphics;
    State state;
    Matrix matrix[3];
    bool filter = false;
    int stage_textures[Shader::kStages] = {};
    uint32_t stage_sampling[Shader::kStages] = {};
};

}  // namespace beyond
