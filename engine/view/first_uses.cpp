#include "view/first_uses.h"

#include <algorithm>

#include "core/stopwatch.h"

namespace beyond {

// One way to draw, and who does it.
struct FirstUses::Way {
    Place place;
    int numbers;             // of a corner's place: 2 on the screen, 3 in space
    std::string_view mixes;  // the four factors of Graphics::set_blend_factors, with an m where alpha gets a mark, "most" for the greater one, or "" for none
    std::string_view names;  // of the shaders, with a | between them
    unsigned writes = 15;    // of a colour: 1 red, 2 green, 4 blue, 8 alpha
    // The scene and its light use half floats with HDR. Some passes draw on both kinds of canvas.
    enum Canvas { kPlain, kSmall, kScene, kBoth, kWindow } canvas = kPlain;
};

const FirstUses::Way FirstUses::kWays[] = {
    {kTitle, 3, "", "light of the relief"},
    {kTitle, 3, "", "ground of the grove", 15, Way::kScene},
    {kTitle, 3, "2426", "shade of bodies|shade of plants|touch"},
    {kTitle, 3, "2612", "body|ground of the grove|meadow|relief|relief (floor)|threads of water", 15, Way::kScene},
    {kTitle, 3, "2626", "blades|leaves|mirrored bodies|mirrored meadow|mirrored plants|pictures of the grove"},
    {kTitle, 3, "26m6", "body|far castle|grove|plant", 15, Way::kScene},
    {kTitle, 3, "12m6", "body", 15, Way::kScene},
    {kTitle, 2, "", "soft down", 15, Way::kBoth},
    {kTitle, 2, "", "air|colours of figures|far soft across|glow|heights of figures|light of a floor|picture of the clouds|shd_NovaBlur|shd_NovaFigure|shd_NovaMap|shd_NovaPlan|shore|shore across|shore down|slopes of figures|soft across|wide shore"},
    {kTitle, 2, "", "back|far lens|storm|storm, small|bright light", 15, Way::kScene},
    {kTitle, 2, "2212", "glow of a moment", 15, Way::kScene},
    {kTitle, 2, "2412", "glow of a moment", 15, Way::kScene},
    {kTitle, 2, "2426", "shape|touch"},
    {kTitle, 2, "2612", "card", 15, Way::kScene},
    {kTitle, 2, "2612", "fog|mist|particles|rain|torch", 15, Way::kScene},
    {kTitle, 2, "2626", "shd_NovaLogo|shd_NovaLogoGate|shd_NovaSpark", 15, Way::kScene},
    {kTitle, 2, "26m6", "bank of clouds|bank of clouds, small|card", 15, Way::kScene},
    {kTitle, 2, "5252", "shd_NovaSoft"},
    {kTitle, 2, "5612", "figure", 15, Way::kScene},
    {kTitle, 2, "5626", "shd_NovaGlyph|shd_NovaInk|shd_NovaLetters|shd_NovaLight|shd_NovaPanel|shd_NovaParchment|shd_NovaSerif|shd_NovaSprite"},
    {kTitle, 2, "5656", "shd_NovaLight", 15, Way::kWindow},
    {kTitle, 2, "5656", "shd_NovaLight", 7, Way::kBoth},
    {kTitle, 2, "5656", "shd_NovaGlyph|shd_NovaSoft|shd_NovaSprite|shd_NovaStage"},
    {kTitle, 2, "5656", "shd_NovaSerif|shd_NovaShade", 7},
    {kTitle, 2, "56m6", "figure", 15, Way::kScene},
    {kForest, 3, "", "stairwell", 15, Way::kScene},
    {kForest, 3, "2426", "shade of walls"},
    {kForest, 3, "2612", "plant", 15, Way::kScene},
    {kForest, 2, "", "reduced"},
    {kForest, 2, "", "lens|staged lens", 15, Way::kScene},
    {kForest, 2, "2612", "shd_PixelRender"},
    {kForest, 2, "2612", "fog on the ground", 15, Way::kScene},
    // A direct start can show the status display without having used the ink and parchment of a menu.
    {kForest, 2, "", "shd_NovaPlan"},
    {kForest, 2, "5626", "shd_NovaHeart|shd_NovaShade|shd_PixelRender|figure on its page|shd_NovaPanel|shd_NovaSprite|shd_NovaLetters|shd_NovaLight|shd_NovaParchment|shd_NovaInk"},
    // By the bushes a mesh writes only alpha to an ordinary surface via blending (1226), even with HDR.
    {kForest, 3, "1226", "shd_PixelRender"},
    {kForest, 3, "5626", "shd_PixelRender"},
    {kForest, 2, "5656", "shd_NovaHeart|shd_NovaLetters|shd_NovaPanel|shd_NovaSerif|shd_NovaShade", 15, Way::kWindow},
    {kForest, 2, "5656", "shd_PixelRender", 15, Way::kBoth},
    {kForest, 2, "56m6", "game figure", 15, Way::kScene},
    {kForest, 2, "9316", "prints of feet"},
    {kRooms, 3, "", "rows of the rooms", 8, Way::kScene},
    {kRooms, 3, "2412", "shaft of light", 15, Way::kScene},
    {kRooms, 3, "2426", "shade of boughs"},
    {kRooms, 3, "2612", "body inside|relief (floor, dry)|relief (wall)|relief (wall, dry)|relief inside|balls and cues|pool table|table of ice|body of light|ember|fall|storey|tall window|way|window|drain|silt", 15, Way::kScene},
    {kRooms, 3, "2616", "what lies around", 15, Way::kScene},
    {kRooms, 3, "2626", "mirrored walls"},
    {kRooms, 3, "12m6", "body inside", 15, Way::kScene},
    {kRooms, 3, "26m6", "body inside|balls and cues|pool table|table of ice|painted things", 15, Way::kScene},
    {kRooms, 3, "9112", "soot on walls", 15, Way::kScene},
    {kRooms, 2, "", "enlarged|far reduced|light from the floors|outlines of figures|shade of lamps that stand still|shade on the floors|shd_NovaWrittenLight|shd_mosaic|skin of finer drawings|spread light|things without lines"},
    {kRooms, 2, "1412", "glow of a moment", 15, Way::kScene},
    {kRooms, 2, "2112", "stars", 15, Way::kScene},
    {kRooms, 2, "2212", "light of a screen|light that turns|stars", 15, Way::kScene},
    {kRooms, 2, "2222", "light from windows", 15, Way::kScene},
    {kRooms, 2, "2412", "light below a window|light that turns", 15, Way::kScene},
    {kRooms, 2, "2426", "marks on the floor|shade of who moves|shadow of a lamp (box)|shadow of a lamp (round)|shadow of a lamp (figure)|shadow of a lamp (box, window)|shadow of a lamp (round, window)|shadow of a lamp (figure, window)|shade of who moves in the light of a window"},
    {kRooms, 2, "2612", "flame|lava|light that turns|mist at the edges|signs|what drifts in it", 15, Way::kScene},
    {kRooms, 2, "5612", "game figure|stars", 15, Way::kScene},
    {kRooms, 2, "5626", "tiles"},
    {kRooms, 2, "5626", "figure|game figure", 15, Way::kScene},
    {kRooms, 2, "5656", "shd_NovaWritten"},
    {kRooms, 2, "56m6", "figure", 0, Way::kScene},
    {kRooms, 2, "9191", "shade on the skins", 15, Way::kSmall},
    {kRooms, 2, "9212", "glow of a moment|light of a screen|light that turns", 15, Way::kScene},
    {kRooms, 2, "most", "shade of lamps that go about|shadow of a lamp (box)|shadow of a lamp (round)|shadow of a lamp (figure)"},
    // Shaders and thinning depth-only passes used by the eye behind Link (AROUND).
    {kAround, 2, "", "air around him"},
    {kAround, 2, "", "dark around a room|lens behind him|staged lens behind him|sky around|sky around, small", 15, Way::kScene},
    {kAround, 3, "", "land around", 15, Way::kScene},
    {kAround, 3, "2426", "shade of plants from all sides"},
    {kAround, 3, "2612", "trees around|plant from all sides|meadow from all sides", 15, Way::kScene},
    {kAround, 3, "2626", "trees from the side"},
    {kAround, 3, "26m6", "plant from all sides", 15, Way::kScene},
    {kAround, 3, "2612", "body|body inside|plant|plant from all sides|relief|relief inside", 0, Way::kScene},
    {kAround, 2, "2612", "card", 0, Way::kScene},
    {kAround, 2, "5612", "figure|game figure", 0, Way::kScene},
};

namespace {

bool is_around_shader(const Graphics& graphics, int shader) {
    const std::string_view fragment = graphics.fragment_text(shader);
    return fragment.find("uniform float CutAt;") != std::string_view::npos || fragment.find("#define AROUND") != std::string_view::npos;
}

bool uses_depth(const Graphics& graphics, FirstUses::Place place, int shader) {
    const std::string_view name = graphics.shader_name(shader);
    if (name == "lens behind him" || name == "staged lens behind him" || name == "dark around a room") return false;
    return place == FirstUses::kAround || is_around_shader(graphics, shader);
}

}  // namespace

std::vector<std::string_view> FirstUses::names_of(const Way& way) {
    std::vector<std::string_view> names;
    for (std::string_view rest = way.names; !rest.empty();) {
        const size_t end = std::min(rest.find('|'), rest.size());
        names.push_back(rest.substr(0, end));
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
    return names;
}

std::vector<std::string_view> FirstUses::names(bool title_only) {
    std::vector<std::string_view> all;
    for (const Way& way : kWays) {
        if (!title_only || way.place == kTitle) for (const std::string_view name : names_of(way)) all.push_back(name);
    }
    return all;
}

void FirstUses::find(Quality quality, Place place, const std::vector<int>& shaders) {
    if (!is_found_) done_ = {};
    is_found_ = true;
    quality_ = quality, place_ = place;
    uses_.clear();
    next_ = 0;
    for (const Way& way : kWays) {
        if (way.place != place) continue;
        for (const std::string_view name : names_of(way)) {
            for (const int shader : shaders) {
                if (graphics_.shader_name(shader) != name) continue;
                // Only AROUND shaders draw depth-only thinning passes.
                if (place == kAround && way.writes == 0 && !is_around_shader(graphics_, shader)) continue;
                if (way.canvas == Way::kWindow) {
                    uses_.push_back({&way, shader, bright_});
                    continue;
                }
                if (!bright_ || way.canvas != Way::kScene) uses_.push_back({&way, shader, false});
                if (bright_ && (way.canvas == Way::kScene || way.canvas == Way::kBoth)) uses_.push_back({&way, shader, true});
            }
        }
    }
    // If the opening light has to give up on the helper, the stairs should only have the short drawings left.
    if (place == kRooms) {
        std::stable_partition(uses_.begin(), uses_.end(), [&](const Use& use) {
            const std::string_view name = graphics_.shader_name(use.shader);
            return name == "body inside" || name == "relief inside" || name == "window" || name == "tall window" ||
                   name == "relief (floor, dry)" || name == "relief (wall)" || name == "relief (wall, dry)";
        });
    }
}

bool FirstUses::work(Quality quality, Place place, const std::vector<int>& shaders, double seconds, bool bright) {
    if (!is_found_ || quality != quality_ || place != place_ || bright != bright_) {
        bright_ = bright;
        find(quality, place, shaders);
    }
    if (next_ == uses_.size()) return false;
    constexpr int kSide = 16;  // pixels
    if (!canvas_) canvas_ = graphics_.add_surface(kSide, kSide), small_ = graphics_.add_small_surface(kSide, kSide);
    if (bright && !light_) {
        light_ = graphics_.add_surface(kSide, kSide);
        graphics_.set_bright(light_, true);
    }
    if (!mesh_) {
        const Corner corners[4];
        mesh_ = graphics_.add_mesh(corners, 1);
    }
    const Graphics::Settings before = graphics_.settings();
    const size_t first = next_;
    const double begun = Stopwatch::now();
    for (double now = begun, last = begun; next_ < uses_.size() && (next_ == first || now - begun < seconds); last = now) {
        draw(uses_[next_++]);
        now = Stopwatch::now();
        done_.count++;
        done_.seconds += now - last;
        done_.longest = std::max(done_.longest, now - last);
    }
    graphics_.set_settings(before);
    return next_ < uses_.size();
}

// All corners are in one place, so there is nothing to see. The driver has to get ready for it all the same, and is through when it gives a pixel back.
void FirstUses::draw(const Use& use) {
    const Way& way = *use.way;
    // With HDR the window too is a half-float framebuffer. Under SDR only the helper has a real window that nobody sees.
    const bool window = hidden_window_ && !use.bright && way.canvas == Way::kWindow;
    const bool with_depth = !window && way.canvas == Way::kScene && uses_depth(graphics_, way.place, use.shader) && graphics_.has_depths();
    constexpr int kSide = 16;
    if (with_depth) {
        if (use.bright && !depth_light_) {
            depth_light_ = graphics_.add_surface(kSide, kSide);
            graphics_.set_bright(depth_light_, true);
            graphics_.add_depth(depth_light_);
        } else if (!use.bright && !depth_canvas_) {
            depth_canvas_ = graphics_.add_surface(kSide, kSide);
            graphics_.add_depth(depth_canvas_);
        }
    }
    const int canvas = window ? 0 : with_depth ? (use.bright ? depth_light_ : depth_canvas_) : use.bright ? light_ : way.canvas == Way::kSmall ? small_ : canvas_;
    const int white = graphics_.plain().texture;
    const auto factor = [&](size_t i) { return way.mixes[i] - '0'; };
    if (!window) graphics_.set_target(canvas);
    graphics_.set_depth(with_depth ? Graphics::kTested | Graphics::kHiding : 0);
    graphics_.set_blending(!way.mixes.empty());
    if (way.mixes == "most") graphics_.set_blend_most();
    else if (!way.mixes.empty()) graphics_.set_blend_factors(factor(0), factor(1), factor(2), factor(3));
    if (way.mixes.size() == 4 && way.mixes[2] == 'm') graphics_.set_alpha_mark(0.5f);
    graphics_.set_colour_writes(way.writes & 1, way.writes & 2, way.writes & 4, way.writes & 8);
    graphics_.set_shader(use.shader);
    // Every picture that it reads is there, as later. Browsers warn of those that are not.
    for (int stage = 1; stage < Shader::kStages; stage++) graphics_.set_stage(stage, white, Graphics::kFiltered);
    if (way.numbers == 3) graphics_.draw_mesh(mesh_, 0, 1, white);
    else std::fill_n(graphics_.quads(1, white), 4, Vertex{});
    if (!window) graphics_.reset_target();
    uint8_t pixel[4];
    graphics_.read(canvas, {0, 0, 1, 1}, pixel);
}

void FirstUses::stop() {
    if (canvas_) graphics_.remove_texture(canvas_), graphics_.remove_texture(small_);
    if (light_) graphics_.remove_texture(light_);
    if (depth_canvas_) graphics_.remove_texture(depth_canvas_);
    if (depth_light_) graphics_.remove_texture(depth_light_);
    if (mesh_) graphics_.remove_block(mesh_);
    canvas_ = small_ = light_ = depth_canvas_ = depth_light_ = mesh_ = 0;
    is_found_ = false;
}

}  // namespace beyond
