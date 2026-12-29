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
    bool is_small = false;   // whether the picture below has few colours
};

const FirstUses::Way FirstUses::kWays[] = {
    {kTitle, 3, "", "ground of the grove|light of the relief"},
    {kTitle, 3, "2426", "shade of bodies|shade of plants|touch"},
    {kTitle, 3, "2612", "body|ground of the grove|meadow|plant|relief|threads of water"},
    {kTitle, 3, "2626", "blades|leaves|mirrored bodies|mirrored meadow|mirrored plants|pictures of the grove"},
    {kTitle, 3, "26m6", "body|far castle|grove|plant"},
    {kTitle, 3, "26m6", "body", 8},
    {kTitle, 2, "", "air|back|colours of figures|far lens|far soft across|glow|heights of figures|lens|light of a floor|picture of the clouds"},
    {kTitle, 2, "", "shd_NovaBlur|shd_NovaFigure|shd_NovaMap|shd_NovaPlan|shore|shore across|shore down|slopes of figures|soft across|soft down"},
    {kTitle, 2, "", "storm|storm, small|wide shore"},
    {kTitle, 2, "2412", "glow of a moment"},
    {kTitle, 2, "2426", "shape|touch"},
    {kTitle, 2, "2612", "card|fog|mist|particles|rain|shd_PixelRender|torch"},
    {kTitle, 2, "2626", "shd_NovaLogo|shd_NovaLogoGate|shd_NovaSpark"},
    {kTitle, 2, "2626", "shd_PixelRender", 8},
    {kTitle, 2, "26m6", "bank of clouds|bank of clouds, small|card"},
    {kTitle, 2, "5252", "shd_NovaSoft"},
    {kTitle, 2, "5612", "figure"},
    {kTitle, 2, "5626", "shd_NovaGlyph|shd_NovaHeart|shd_NovaInk|shd_NovaLetters|shd_NovaLight|shd_NovaPanel|shd_NovaParchment|shd_NovaSerif"},
    {kTitle, 2, "5626", "shd_NovaShade|shd_NovaSprite|shd_PixelRender"},
    {kTitle, 2, "5656", "shd_NovaGlyph|shd_NovaHeart|shd_NovaLetters|shd_NovaLight|shd_NovaPanel|shd_NovaSerif|shd_NovaShade|shd_NovaSoft"},
    {kTitle, 2, "5656", "shd_NovaSprite|shd_NovaStage|shd_PixelRender"},
    {kTitle, 2, "5656", "shd_NovaLight|shd_NovaSerif|shd_NovaShade", 7},
    {kTitle, 2, "56m6", "figure"},
    {kRooms, 3, "", "stairwell"},
    {kRooms, 3, "", "rows of the rooms", 8},
    {kRooms, 3, "2412", "shaft of light"},
    {kRooms, 3, "2426", "shade of boughs|shade of walls"},
    {kRooms, 3, "2612", "body inside|relief inside"},
    {kRooms, 3, "2612", "balls and cues|pool table|table of ice"},
    {kRooms, 3, "26m6", "body inside"},
    {kRooms, 3, "26m6", "balls and cues|pool table|table of ice"},
    {kRooms, 3, "26m6", "body inside", 8},
    {kRooms, 3, "2612", "body of light|ember|fall|storey|tall window|way|window"},
    {kRooms, 3, "2616", "what lies around"},
    {kRooms, 3, "2626", "mirrored walls"},
    {kRooms, 3, "9112", "soot on walls"},
    {kRooms, 2, "", "enlarged|far reduced|light from the floors|outlines of figures|reduced|shade of lamps that stand still|shade on the floors"},
    {kRooms, 2, "", "shd_NovaWrittenLight|shd_mosaic|skin of finer drawings|spread light|staged lens|things without lines"},
    {kRooms, 2, "1412", "glow of a moment"},
    {kRooms, 2, "2212", "light of a screen|light that turns|stars"},
    {kRooms, 2, "2222", "light from windows"},
    {kRooms, 2, "2412", "light below a window|light that turns"},
    {kRooms, 2, "2426", "marks on the floor|shade of who moves|shadow of a lamp (box)|shadow of a lamp (round)|shadow of a lamp (figure)|shadow of a lamp (box, window)|shadow of a lamp (round, window)|shadow of a lamp (figure, window)"},
    {kRooms, 2, "2612", "flame|fog on the ground|lava|light that turns|mist at the edges|signs|what drifts in it"},
    {kRooms, 2, "5612", "game figure"},
    {kRooms, 2, "5626", "figure|figure on its page|game figure|tiles"},
    {kRooms, 2, "5656", "shd_NovaWritten"},
    {kRooms, 2, "56m6", "game figure"},
    {kRooms, 2, "9212", "glow of a moment|light of a screen|light that turns"},
    {kRooms, 2, "9316", "prints of feet"},
    {kRooms, 2, "most", "shade of lamps that go about|shadow of a lamp (box)|shadow of a lamp (round)|shadow of a lamp (figure)"},
    {kRooms, 2, "9191", "shade on the skins", 15, true},
};

std::vector<std::string_view> FirstUses::names_of(const Way& way) {
    std::vector<std::string_view> names;
    for (std::string_view rest = way.names; !rest.empty();) {
        const size_t end = std::min(rest.find('|'), rest.size());
        names.push_back(rest.substr(0, end));
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
    return names;
}

std::vector<std::string_view> FirstUses::names() {
    std::vector<std::string_view> all;
    for (const Way& way : kWays) {
        for (const std::string_view name : names_of(way)) all.push_back(name);
    }
    return all;
}

void FirstUses::find(Quality quality, Place place, const std::vector<int>& shaders) {
    is_found_ = true;
    quality_ = quality, place_ = place;
    uses_.clear();
    next_ = 0;
    for (const Way& way : kWays) {
        if (way.place != place) continue;
        for (const std::string_view name : names_of(way)) {
            for (const int shader : shaders) {
                if (graphics_.shader_name(shader) == name) uses_.push_back({&way, shader});
            }
        }
    }
}

bool FirstUses::work(Quality quality, Place place, const std::vector<int>& shaders, double seconds) {
    if (!is_found_ || quality != quality_ || place != place_) find(quality, place, shaders);
    if (next_ == uses_.size()) return false;
    constexpr int kSide = 16;  // pixels
    if (!canvas_) canvas_ = graphics_.add_surface(kSide, kSide), small_ = graphics_.add_small_surface(kSide, kSide);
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
    const int canvas = way.is_small ? small_ : canvas_, white = graphics_.plain().texture;
    const auto factor = [&](size_t i) { return way.mixes[i] - '0'; };
    graphics_.set_target(canvas);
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
    graphics_.reset_target();
    uint8_t pixel[4];
    graphics_.read(canvas, {0, 0, 1, 1}, pixel);
}

void FirstUses::stop() {
    if (canvas_) graphics_.remove_texture(canvas_), graphics_.remove_texture(small_);
    if (mesh_) graphics_.remove_block(mesh_);
    canvas_ = small_ = mesh_ = 0;
    is_found_ = false;
}

}  // namespace beyond
