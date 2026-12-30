// Asking about sprites, and making them: GameMaker's sprite_*. Drawing has their pictures, the world's table their sizes and shapes.
#include <string>
#include <utility>

#include "core/png.h"
#include "library/draw.h"
#include "library/library.h"

namespace beyond {

namespace {

SpriteTable& sprites(Call& call) { return call.engine().world.sprites; }
MadeShapes& shapes(Call& call) { return call.engine().picture.shapes; }

// --- Asking ----------------------------------------------------------------------------------------------------------

// What argument 0 names, nullptr if it does not exist. Such a sprite has 0 for every number.
const SpriteFacts* facts(Call& call) { return sprites(call).find(call.whole(0)); }

template <auto kField>
Value sprite_get(Call& call) {
    const int number = call.whole(0);
    if (Drawing::local_sprite(number)) {
        const auto* local = drawing(call).find_sprite(number);
        if (!local) return 0;
        SpriteFacts own;
        own.width = local->width;
        own.height = local->height;
        own.origin_x = local->origin_x;
        own.origin_y = local->origin_y;
        own.pictures = static_cast<int>(local->pictures.size());
        return own.*kField;
    }
    const SpriteFacts* sprite = facts(call);
    return sprite ? sprite->*kField : 0;
}
template <int CollisionShape::*kSide>
Value sprite_get_bbox(Call& call) {
    const SpriteFacts* sprite = sprites(call).find_measured(call.whole(0));
    return sprite ? sprite->shape.*kSide : 0;
}

Value sprite_exists(Call& call) {
    const int number = call.whole(0);
    if (Drawing::local_sprite(number)) return drawing(call).find_sprite(number) ? 1 : 0;
    return facts(call) ? 1 : 0;
}

// The file's own description of a sprite, nullptr for one that was made while the game runs.
const Game::Sprite* of_the_file(Call& call) {
    const auto& sprites = call.engine().game.sprites;
    const auto number = static_cast<size_t>(call.whole(0));
    return number < sprites.size() ? &sprites[number] : nullptr;
}

Value sprite_get_name(Call& call) {
    if (!facts(call)) return "";
    if (const Game::Sprite* sprite = of_the_file(call)) return sprite->name;
    return "__newsprite" + std::to_string(call.whole(0));  // measured
}

// How the shape of a sprite came about. That of the file was not measured here, so its box counts as given.
ShapeRule rule_of(Call& call) {
    const Game::Sprite* sprite = of_the_file(call);
    if (!sprite) return shapes(call).rule(call.whole(0));
    ShapeRule rule;
    rule.box_mode = sprite->box_mode;
    rule.left = sprite->left, rule.top = sprite->top, rule.right = sprite->right, rule.bottom = sprite->bottom;
    rule.precise = rule.separate = sprite->separate_masks != 0;
    return rule;
}

Value sprite_get_bbox_mode(Call& call) { return rule_of(call).box_mode; }

const Drawing::Picture* picture(Call& call) {
    const Drawing::Sprite* sprite = drawing(call).find_sprite(call.whole(0));
    return sprite ? &Drawing::picture_of(*sprite, call.real(1)) : nullptr;
}

Value sprite_get_texture(Call& call) { return picture(call) ? picture(call)->texture : -1; }

// Where a picture lies in its texture, how much of its empty border was left out, and the part of its size that is left.
Value sprite_get_uvs(Call& call) {
    const Drawing::Sprite* sprite = drawing(call).find_sprite(call.whole(0));
    if (!sprite) return call.fail("there is no sprite %d", call.whole(0));
    const Drawing::Picture& part = *picture(call);
    const Ref<Array> array = call.memory().make_array();
    array->values.assign({part.u1, part.v1, part.u2, part.v2, part.left, part.top, part.width / static_cast<float>(sprite->width),
                          part.height / static_cast<float>(sprite->height)});
    return array;
}

// --- Making them -----------------------------------------------------------------------------------------------------

// Tells the world of a sprite that Drawing has made. Its pixels are only looked at when somebody needs its shape.
Value new_sprite(Call& call, int number) {
    const Drawing::Sprite* sprite = drawing(call).find_sprite(number);
    if (!sprite) return -1;
    if (Drawing::local_sprite(number)) return Value::reference(Thing::kSprite, number);
    SpriteFacts facts;
    facts.exists = true;
    facts.width = sprite->width;
    facts.height = sprite->height;
    facts.origin_x = facts.shape.origin_x = sprite->origin_x;
    facts.origin_y = facts.shape.origin_y = sprite->origin_y;
    facts.pictures = static_cast<int>(sprite->pictures.size());
    facts.measured = false;
    sprites(call).set(number, std::move(facts));
    return Value::reference(Thing::kSprite, number);
}

Value sprite_create_from_surface(Call& call) {
    const Area part{call.whole(1), call.whole(2), call.whole(3), call.whole(4)};
    return new_sprite(call, drawing(call).add_sprite(call.whole(0), part, call.whole(7), call.whole(8)));
}

// Players bring pictures that others have made, for their hero for example. A small file can say that it has a million times its size.
bool read_picture(Bytes file, Pixels& picture) {
    constexpr int kLargest = 4096;  // pixels on a side, as every graphics chip can take them
    int width = 0, height = 0;
    return read_png_size(file, width, height) && width <= kLargest && height <= kLargest && read_png(file, picture);
}

Value sprite_add(Call& call) {
    std::vector<uint8_t> file;
    Pixels strip;
    if (!call.engine().files.read(call.text(0), file) || !read_picture({file.data(), file.size()}, strip)) return -1;
    return new_sprite(call, drawing(call).add_sprite(strip, call.whole(1), call.whole(4), call.whole(5)));
}

// As with sprite_add, the caller owns the sprite and releases it with sprite_delete on reload.
Value custom_sheet(Call& call) {
    Pixels sheet;
    if (!call.engine().files.read_custom_sheet(call.text(0), sheet)) return -1;
    return new_sprite(call, drawing(call).add_sprite(sheet, 1, 0, 0));
}

Value offer(Call& call) {
    call.engine().outfits.offer(call.engine(), call.yes(0), call.whole(1), call.whole(2));
    return {};
}

Value wearing(Call& call) { return call.engine().outfits.wearing(call.whole(0)); }

Value local_picture(int number) {
    return number < 0 ? Value(kNoone) : Value::reference(Thing::kSprite, number);
}

Value palette(Call& call) { return local_picture(call.engine().outfits.palette(call.whole(0))); }
Value pose(Call& call) { return local_picture(call.engine().outfits.pose(call.whole(0), call.whole(1))); }

Value sprite_add_from_surface(Call& call) {
    const int number = call.whole(0);
    const SpriteFacts* sprite = sprites(call).find(number);
    if (!sprite && !Drawing::local_sprite(number)) return {};
    drawing(call).add_picture(number, call.whole(1), {call.whole(2), call.whole(3), call.whole(4), call.whole(5)});
    if (!sprite) return {};  // drawing-only poses have no facts or masks in the world
    const int pictures = static_cast<int>(drawing(call).find_sprite(number)->pictures.size());
    if (pictures == sprite->pictures) return {};
    SpriteFacts changed = *sprite;
    changed.pictures = pictures;
    changed.measured = false;
    sprites(call).set(number, std::move(changed));
    return {};
}

// Measured: the copy has the shape of the original, but its pictures go on at 30 a second.
Value sprite_duplicate(Call& call) {
    const SpriteFacts* sprite = facts(call);
    const int number = sprite ? drawing(call).duplicate_sprite(call.whole(0)) : -1;
    if (number < 0) return -1;
    shapes(call).set_rule(number, rule_of(call));
    SpriteFacts twin = *sprite;
    twin.speed = 30;
    twin.speed_kind = 0;
    sprites(call).set(number, std::move(twin));
    return Value::reference(Thing::kSprite, number);
}

Value sprite_delete(Call& call) {
    drawing(call).remove_sprite(call.whole(0));
    sprites(call).remove(call.whole(0));
    shapes(call).forget(call.whole(0));
    return {};
}

// --- Changing them ---------------------------------------------------------------------------------------------------

Value sprite_set_speed(Call& call) {
    if (facts(call)) sprites(call).set_speed(call.whole(0), call.single(1), call.whole(2));
    return {};
}

// Not for sprites of the file. Every kind of mask but the precise one is a box here, the game has no others.
Value sprite_collision_mask(Call& call) {
    constexpr int kPrecise = 0;
    const SpriteFacts* sprite = facts(call);
    if (!sprite || of_the_file(call)) return {};
    ShapeRule rule;
    rule.separate = call.yes(1);
    rule.box_mode = call.whole(2);
    rule.left = call.whole(3);
    rule.top = call.whole(4);
    rule.right = call.whole(5);
    rule.bottom = call.whole(6);
    rule.precise = call.whole(7) == kPrecise;
    rule.tolerance = call.whole(8);
    shapes(call).set_rule(call.whole(0), rule);
    SpriteFacts changed = *sprite;
    changed.measured = false;
    sprites(call).set(call.whole(0), std::move(changed));
    return {};
}

const Function sprite_functions[] = {
    {"sprite_exists", 1, 1, sprite_exists},
    {"sprite_get_name", 1, 1, sprite_get_name},
    {"sprite_get_width", 1, 1, sprite_get<&SpriteFacts::width>},
    {"sprite_get_height", 1, 1, sprite_get<&SpriteFacts::height>},
    {"sprite_get_xoffset", 1, 1, sprite_get<&SpriteFacts::origin_x>},
    {"sprite_get_yoffset", 1, 1, sprite_get<&SpriteFacts::origin_y>},
    {"sprite_get_number", 1, 1, sprite_get<&SpriteFacts::pictures>},
    {"sprite_get_speed", 1, 1, sprite_get<&SpriteFacts::speed>},
    {"sprite_get_speed_type", 1, 1, sprite_get<&SpriteFacts::speed_kind>},
    {"sprite_get_bbox_left", 1, 1, sprite_get_bbox<&CollisionShape::left>},
    {"sprite_get_bbox_top", 1, 1, sprite_get_bbox<&CollisionShape::top>},
    {"sprite_get_bbox_right", 1, 1, sprite_get_bbox<&CollisionShape::right>},
    {"sprite_get_bbox_bottom", 1, 1, sprite_get_bbox<&CollisionShape::bottom>},
    {"sprite_get_bbox_mode", 1, 1, sprite_get_bbox_mode},
    {"sprite_get_texture", 2, 2, sprite_get_texture},
    {"sprite_get_uvs", 2, 2, sprite_get_uvs},
    {"sprite_create_from_surface", 9, 9, sprite_create_from_surface},
    {"sprite_add", 6, 6, sprite_add},
    {"NovaCustom_Sheet", 1, 1, custom_sheet},
    {"NovaCustom_Offer", 3, 3, offer},
    {"NovaCustom_Wearing", 1, 1, wearing},
    {"NovaCustom_Palette", 1, 1, palette},
    {"NovaCustom_Pose", 2, 2, pose},
    {"sprite_add_from_surface", 8, 8, sprite_add_from_surface},
    {"sprite_duplicate", 1, 1, sprite_duplicate},
    {"sprite_delete", 1, 1, sprite_delete},
    {"sprite_set_speed", 3, 3, sprite_set_speed},
    {"sprite_collision_mask", 9, 9, sprite_collision_mask},
};

}  // namespace

void add_sprite_functions(Scripts& scripts) { scripts.add(sprite_functions); }

}  // namespace beyond
