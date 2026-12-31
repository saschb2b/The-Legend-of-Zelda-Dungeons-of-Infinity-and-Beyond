// The same pose builder as in a local game, with a different destination for its pictures.
#include "library/outfits.h"

#include "core/png.h"
#include "library/engine.h"
#include "view/read.h"

namespace beyond {

namespace {

// No colour hidden in a transparent pixel travels with a picture, or reaches a texture from another player.
bool clean(Pixels& picture) {
    bool visible = false;
    auto& bytes = picture.rgba;
    for (size_t i = 3; i < bytes.size(); i += 4) {
        if (bytes[i]) visible = true;
        else bytes[i - 3] = bytes[i - 2] = bytes[i - 1] = 0;
    }
    return visible;
}

bool read(Drawing& drawing, int sprite, int width, int height, Pixels& picture) {
    if (Drawing::local_sprite(sprite)) return false;
    const auto* source = drawing.find_sprite(sprite);
    return source && source->made && source->pictures.size() == 1 && source->width == width && source->height == height &&
           drawing.read_picture(sprite, 0, picture);
}

// Read the character the guest chose, never a sprite number supplied by a peer. Invitations
// use only the game's sheets. Private pictures still have to come through the two-sided offer.
int guest_sheet(Engine& engine, int who, bool apart) {
    if (!who || !engine.world.party.has(who)) return -1;
    auto& globals = engine.scripts.globals();
    const int choice = read_whole(read_item(globals.find("NovaGuestLooks"), who), -1);
    if (choice < 0) return -1;
    const int sheet = read_whole(read_item(globals.find("LinkCharacterSpr"), choice), -1);
    const auto* source = engine.drawing.find_sprite(sheet);
    if (!source || Drawing::local_sprite(sheet) || (apart && source->made) || source->pictures.size() != 1 ||
        source->width != 128 || source->height != 448) return -1;
    return sheet;
}

}  // namespace

void Outfits::offer(Engine& engine, bool enabled, int sheet, int palette_number) {
    // A visiting copy of the host's game cannot change what this device offers.
    if (engine.shared_time.on() && !engine.session.host()) return;
    enabled_ = enabled;
    offer_ = {};
    Pixels picture;
    if (enabled && read(engine.drawing, sheet, 128, 448, picture) && clean(picture)) {
        offer_ = std::move(picture.rgba);
        if (read(engine.drawing, palette_number, 4, 15, picture)) {
            clean(picture);
            offer_.insert(offer_.end(), picture.rgba.begin(), picture.rgba.end());
        }
    }
    if (auto* packets = engine.session.packets()) packets->share_outfit(enabled_, offer_);
}

void Outfits::connect(Packets* packets) {
    // A new connection can have the same address as the previous one. Its own seat starts empty.
    // Repeating receive-only consent is cheap. A selected sheet is only copied once per connection.
    if (enabled_ && packets && (offer_.empty() || !packets->outfit(packets->place()))) packets->share_outfit(true, offer_);
}

bool Outfits::wearing(int who) const {
    if (static_cast<size_t>(who) >= looks_.size()) return false;
    const Look& look = looks_[static_cast<size_t>(who)];
    return (enabled_ || look.sheet >= 0) && !look.poses.empty();
}

int Outfits::palette(int who) const { return wearing(who) ? looks_[static_cast<size_t>(who)].palette : -1; }

int Outfits::pose(int who, int base) const {
    if (!wearing(who)) return -1;
    const auto& poses = looks_[static_cast<size_t>(who)].poses;
    const auto found = poses.find(base);
    return found == poses.end() ? -1 : found->second;
}

int Outfits::actor(const Instance* instance, int who, int base) const {
    if (!drawing_ || !instance) return -1;
    if (instance->object != death_ && (instance->object != hero_ || instance->sprite != base)) return -1;
    return pose(who, base);
}

void Outfits::clear(Drawing& drawing) {
    for (int who = 0; who < Party::kMost; ++who) {
        Look& look = looks_[static_cast<size_t>(who)];
        if (look.picture || look.sheet >= 0) drawing.clear_local(who);
        look = {};
    }
    stand_ = -1;
    drawing_ = false;
}

void Outfits::prepare(Engine& engine, Packets* packets) {
    static_assert(Party::kMost == Drawing::kLocalBanks);
    if ((!enabled_ || !packets) && !engine.world.party.on()) {
        if (stand_ >= 0) clear(engine.drawing);
        return;
    }
    // A new set of base poses has new sprite numbers. Unpacking also clears the banks, even if the numbers match.
    const int stand = read_whole(engine.scripts.globals().find("LinkSpr_Stand_Down"), -1);
    if (stand != stand_) {
        clear(engine.drawing);
        if (!engine.drawing.find_sprite(stand)) return;
        stand_ = stand;
        hero_ = find_object(engine.game, "oLink");
        death_ = find_object(engine.game, "oLinkDeath");
    }
    if (stand_ < 0) return;
    for (int who = 0; who < Party::kMost; ++who) {
        Look& look = looks_[static_cast<size_t>(who)];
        const int sheet = guest_sheet(engine, who, packets != nullptr);
        auto picture = sheet < 0 && enabled_ && packets ? packets->outfit(who) : Packets::Outfit{};
        if (sheet == look.sheet && picture == look.picture) continue;
        if (look.picture || look.sheet >= 0) engine.drawing.clear_local(who);
        look = {};
        if (sheet < 0 && !picture) continue;
        look.sheet = sheet;
        look.picture = std::move(picture);
        if (!make(engine, who, look)) {
            engine.drawing.clear_local(who);
            look.poses.clear();
            look.palette = -1;
        }
    }
    drawing_ = true;
}

bool Outfits::make(Engine& engine, int who, Look& look) {
    // The native builder takes an instance, just as when the hero's Create event calls it.
    // Between rooms a sheet may arrive before the hero. Try it again on the next picture.
    Instance* hero = engine.world.first(hero_);
    if (!hero) {
        look = {};
        return false;
    }

    Pixels sheet, colours;
    if (look.picture) {
        const auto& bytes = *look.picture;
        if (bytes.size() != Packets::kOutfitSheet && bytes.size() != Packets::kOutfitSheet + Packets::kOutfitPalette) return false;
        const auto last = bytes.begin() + Packets::kOutfitSheet;
        sheet = {128, 448, {bytes.begin(), last}};
        if (!clean(sheet)) return false;
        if (last != bytes.end()) {
            colours = {4, 15, {last, bytes.end()}};
            clean(colours);
        }
    }

    Scripts& scripts = engine.scripts;
    const int build = scripts.find_function("LinkSprites_Construct");
    if (build < 0 || scripts.failed()) return false;
    Struct& globals = scripts.globals();
    Drawing& drawing = engine.drawing;
    // The builder reads earlier poses to make mirrored and repeated frames. Keep the ordinary bindings until
    // all are present, then lend their places to the builder for this one synchronous call.
    struct Pose {
        size_t place;
        Value base;
    };
    std::vector<Pose> saved;
    for (size_t i = 0; i < globals.size(); ++i) {
        if (globals.name(i).substr(0, 8) != "LinkSpr_") continue;
        if (!drawing.find_sprite(read_whole(&globals.values[i], -1))) return false;
        saved.push_back({i, globals.values[i]});
    }
    // Never call a builder that would introduce new fields into an incomplete set of base poses.
    constexpr size_t kPoses = 80;
    if (saved.size() != kPoses) return false;

    Graphics& graphics = drawing.graphics;
    const auto settings = graphics.settings();
    const auto targets = graphics.target_count();
    const auto alpha = drawing.alpha();
    const auto random = engine.random;
    std::unordered_set<int> surfaces;
    surfaces.swap(engine.surfaces);
    drawing.begin_local(who);
    drawing.set_alpha(1);
    graphics.set_shader(-1);
    graphics.set_filter(false);
    graphics.set_matrix(Graphics::kWorld, {});
    graphics.set_blending(true);
    graphics.set_blend_mode(0);
    graphics.set_colour_writes(true, true, true, true);
    graphics.set_depth(0);
    const int source = look.sheet >= 0 ? look.sheet : drawing.add_sprite(sheet, 1, 0, 0);
    if (!colours.rgba.empty()) look.palette = drawing.add_sprite(colours, 1, 0, 0);
    const int dye = look.sheet >= 0 ? read_whole(read_item(globals.find("NovaGuestDyes"), who), kNoone) : kNoone;
    scripts.call(Value::reference(Thing::kScript, build), hero, hero, {0, source, dye});
    for (auto& pose : saved) {
        Value& value = globals.values[pose.place];
        const int sprite = read_whole(&value, -1);
        const int base = read_whole(&pose.base, -1);
        value = std::move(pose.base);
        const auto* made = drawing.find_sprite(sprite);
        const auto* original = drawing.find_sprite(base);
        if (Drawing::local_sprite(sprite) && made && original && made->pictures.size() == original->pictures.size() &&
            made->width == original->width && made->height == original->height && made->origin_x == original->origin_x &&
            made->origin_y == original->origin_y) look.poses.emplace(base, sprite);
    }
    while (graphics.target_count() > targets) graphics.reset_target();
    for (int surface : engine.surfaces) graphics.remove_texture(surface);
    surfaces.swap(engine.surfaces);
    drawing.end_local();
    drawing.set_alpha(alpha);
    graphics.set_settings(settings);
    engine.random = random;
    if (!scripts.failed()) return look.poses.size() == saved.size();
    scripts.clear_error();
    return false;
}

}  // namespace beyond
