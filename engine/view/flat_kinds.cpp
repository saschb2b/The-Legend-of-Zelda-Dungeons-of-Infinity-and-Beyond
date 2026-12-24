#include "view/flat_kinds.h"

#include "view/shaders.h"
#include "world/world.h"

namespace beyond {

namespace {

constexpr const char* kPixels = R"(
precision mediump float;
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;
void main() { gl_FragColor = tint * texture2D(gm_BaseTexture, place); }
)";

// What the tiles of a layer are, by a part of its name. What is missing here is painted by nobody.
constexpr struct {
    const char* part;
    PixelKind::Kind kind;
} kTiles[] = {
    {"Floor", PixelKind::kGround}, {"Decor", PixelKind::kGround}, {"Stair", PixelKind::kGround}, {"Walls", PixelKind::kWall}, {"High", PixelKind::kThing},
    {"Ceiling", PixelKind::kTop}, {"Water", PixelKind::kLiquid}, {"Lava", PixelKind::kLiquid},
};

}  // namespace

FlatKinds::FlatKinds(World& world, Drawing& drawing, Picture& picture, const Things& things, const Kinds& kinds)
    : world_(world), drawing_(drawing), graphics_(drawing.graphics), picture_(picture), things_(things), kinds_(kinds) {
    texts_[0] = Kinds::painting(kPixels);
    shader_ = graphics_.add_shader("kinds of flat pixels", kPlainVertex, texts_[0]);
    const int original = graphics_.find_shader("shd_PixelRender");
    if (original < 0) return;
    texts_[1] = Kinds::painting(graphics_.fragment_text(original));
    game_shader_ = graphics_.add_variant(original, "kinds of the game's pixels", graphics_.vertex_text(original), texts_[1]);
}

Picture::Other FlatKinds::other() {
    Picture::Other other;
    other.self = this;
    other.begin = [](void* self) { return static_cast<FlatKinds*>(self)->begin(); };
    other.before = [](void*, Layer&) {};
    other.after = [](void*, Layer&) {};
    other.end = [](void* self) { static_cast<FlatKinds*>(self)->graphics_.release_recordings(); };
    other.element = [](void* self, Layer& layer, const Element& element) { return static_cast<FlatKinds*>(self)->paint(layer, element); };
    return other;
}

bool FlatKinds::begin() {
    constexpr int kView = 1;  // the one that shows the room
    if (world_.room.current_view != kView) return false;
    const PixelKind& around = kPixelKinds[PixelKind::kAround];
    graphics_.clear(0xff000000u | static_cast<uint32_t>(around.blue << 16 | around.green << 8 | around.red));
    return true;
}

// Much is there that is only light, or does something without being seen.
PixelKind::Kind FlatKinds::kind_of(const Layer& layer, const Element& element) const {
    if (element.kind == Element::kTileMap) {
        for (const auto& [part, kind] : kTiles) {
            if (layer.name.find(part) != std::string::npos) return kind;
        }
    }
    if (element.kind != Element::kInstance) return PixelKind::kNone;
    const Instance& instance = *element.instance;
    const ThingType& type = things_.type_of(instance);
    return kinds_.knows(instance.object) || type.hero || type.solid || type.casts ? kinds_.kind_of(instance.object, type) : PixelKind::kNone;
}

bool FlatKinds::paint(Layer& layer, const Element& element) {
    if (inside_) return false;
    if (element.kind == Element::kInstance && things_.type_of(*element.instance).kind == ThingType::kSorter) {
        // It has others draw themselves, who come here one by one.
        picture_.draw_element(layer, element);
        return true;
    }
    inside_ = true;
    drawing_.filter = {[](void* self, int sprite, double, double) {
        double half = 0;
        return static_cast<FlatKinds*>(self)->things_.is_shadow(sprite, half);
    }, this};
    graphics_.begin_recording();
    picture_.draw_element(layer, element);
    const Graphics::Recording drawing = graphics_.end_recording();
    drawing_.filter = {};
    inside_ = false;
    const PixelKind::Kind kind = kind_of(layer, element);
    if (kind == PixelKind::kNone) return true;
    const int before = graphics_.shader();
    for (const int shader : {shader_, game_shader_}) {
        graphics_.set_shader(shader);
        kinds_.put(kind);
    }
    graphics_.set_shader(before);
    graphics_.draw_recording(drawing, {shader_, game_shader_, Graphics::Retouch::kSame, true});
    return true;
}

}  // namespace beyond
