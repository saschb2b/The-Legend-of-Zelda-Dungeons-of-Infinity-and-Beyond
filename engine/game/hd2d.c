// HD-2D view: the room becomes a raised model under a tilted camera and its sprites stand upright.
//
// The engine still draws the floors and walls. Between their layers this takes the finished picture,
// drapes it over a height map and stands the scenery and the game's objects on it.
#include "hd2d.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "hd2d_shaders.h"
#include "rooms.h"

#define COUNT(list) ((int)(sizeof(list) / sizeof *(list)))
enum { VIEW = 1, WIDTH = 256, HEIGHT = 224, SCALE = 4, LEVELS = 5 };

// The object layers from the lower floor up, with their depths.
static const char *const OBJECT_LAYERS[LEVELS] = {"Objs_Lower", "ObjsHigher_Lower", "Objs_Upper", "ObjsHigher_Upper",
                                                  "ObjsHighest"};
static const double DEPTHS[LEVELS] = {1600, 1500, 600, 400, 100};

// The picture is taken when the engine reaches one of these layers, and a last time after the ceiling.
enum { AT_LOWER, AT_UPPER, AT_HIGHER, AT_TOP, PASSES };
static const char *const TILE_LAYERS[PASSES] = {"Tiles_Floor_Upper", "Tiles_Higher", "Tiles_Highest", "Tiles_Ceiling"};
static const int FIRST_LEVEL[PASSES] = {0, 2, 3, 4}, LAST_LEVEL[PASSES] = {1, 2, 3, 4};

// The scene, a blur at a quarter of its size and a wider one at an eighth, each in two steps, and the shadows.
enum { SCENE, SOFT_X, SOFT, WIDE_X, WIDE, SHADOWS, CANVASES };
static const int PART_OF[CANVASES] = {1, 4, 4, 8, 8, 2};

// The tiles of all scenery around the view, pixel for pixel. Those over the player are to the right of the others.
enum { PROPS_LEFT = 48, PROPS_TOP = 56, PROPS_WIDTH = 336, PROPS_HEIGHT = 304 };

typedef enum Kind {
    KIND_STANDING,
    KIND_FLOOR,    // spread over the floor
    KIND_PAINTED,  // part of the room's picture
    KIND_FALL,     // a waterfall: runs over the wall and stands in the lower floor's water
    KIND_COVER,    // covers the picture
    KIND_SORTER    // the game's object that draws the sorted ones
} Kind;

// The game draws these itself, in the order of their position.
static const char *const SORTED[] = {"oLink", "oEnemy", "oSword", "oItem", "oBomb", "oShopKeeper", "oHeartGuy",
                                     "oArcades", "oNPC", "oEffects", "oZora"};
static const char *const FLOOR[] = {"oRainDrop", "oRainSplash", "oLeaf_Outside", "oCrystalEnd", "oEnemy_RollingSpike"};
static const char *const PAINTED[] = {"oHookshot", "oEnemy_Pikit_Tongue", "oPushBlock", "oWallLight", "oMovingFloor",
                                      "oWarp", "oFloorSwitch", "oStoreSign", "oCurtain", "oBoss_Lanmola_Dirt1",
                                      "oBoss_Lanmola_Dirt2", "oDelavantDirt", "oCoal"};
// These throw a shadow on the floor. Lights, projectiles and effects do not.
static const char *const BODIES[] = {"oLink", "oEnemy", "oNPC", "oShopKeeper", "oHeartGuy", "oDeadHungryGuy",
                                     "oPickupObj", "oItem", "oArcades", "oSign", "oTorch", "oGemRock", "oPrisoner",
                                     "oFairy_Queen", "oTreasureLarge", "oSaveTent", "oPopMachine"};

// These may hang on a house, lie on a table or in a bed, or sit on a stool. They move with it.
static const char *const PLACED[] = {"oItem",      "oGemRock",     "oBook",                "oNovaFoodBag",
                                     "oStoreSign", "oNPC_OldLady", "oVillager_SleepingMan"};

typedef struct Type {
    uint8_t kind;
    bool sorted;  // drawn by the game, not by its layer
    bool casts;   // a shadow
    bool draws;   // has a Draw event
    bool placed;  // may be on scenery
} Type;

// The game's own names for what this reads.
#define NAMES(DO) DO(NovaHDView) DO(NovaHDBlur) DO(ArcadeVP_Show) DO(CurrentRoomIndex) DO(X) DO(Y) DO(State) DO(y_base) \
    DO(W) DO(H)
static struct {
#define FIELD(text) int text;
    NAMES(FIELD)
#undef FIELD
} name;

typedef struct Stand {  // a thing and where it stands
    Thing *thing;
    int level, object;
    int turn;  // decides between things in the same place
    double middle, below;
    Spot spot;
    bool raised;  // on scenery
} Stand;

static struct {
    bool ready, on;
    long frame;
    Type *types;
    int link, camera, fairy_queen;
    int object_layers[LEVELS], floor_layers[2], tile_layers[PASSES];
    int canvases[CANVASES];
    int props_canvas;
    int relief, relief_corner, relief_sky, blur, blur_step, lens, lens_focus, lens_look, lens_soft, lens_wide;
    int props, props_corner, props_lean;
    int prop_layer;  // the one the engine is drawing
    Stand *stands;
    int stand_count, stand_room;
    double cam_x, cam_y;
    double rim;                       // 1: the top edge of the picture meets a raised wall, 0: the floor
    double shift, fx, fy, upright;    // the lens, from the camera's distance and tilt
    double focus;                     // the row in focus, eased
    float projection[16];
} hd;

// ---- Camera

// Tilted 34 degrees from the south, away from the middle of the floor.
#define TILT_C 0.82903757255504162
#define TILT_S 0.55919290347074683
#define AWAY 460.0

static double degrees_sine(double d) { return sin(d * 3.14159265358979323846 / 180); }
static double mix(double a, double b, double t) { return a + (b - a) * t; }
static double within(double v, double low, double high) { return v < low ? low : v > high ? high : v; }

// The floor meets the bottom edge of the picture. The top edge meets the raised rim at the end of a
// room and the floor where the room goes on.
static void aim(double rim) {
    const double high = RELIEF_WALL * rim, half = HEIGHT / 2;
    const double top = -half * TILT_C - high * TILT_S, bottom = half * TILT_C;
    const double far = AWAY + half * TILT_S - high * TILT_C, near = AWAY - half * TILT_S;
    hd.rim = rim;
    hd.fy = (far + near) / (bottom - top);
    hd.shift = top + far / hd.fy;
    hd.fx = mix(far, near, 0.3) / (WIDTH / 2);
    // Sprites keep their proportions wherever they stand.
    hd.upright = hd.fx * (WIDTH / 2) / (hd.fy * half);
    const float projection[16] = {(float)hd.fx, 0, 0, 0, 0, (float)hd.fy, 0, 0, 0, 0, 0.5f, 1, 0, 0, 0, 0};
    memcpy(hd.projection, projection, sizeof projection);
}

// Views for a plane at a height, for something standing on it, and for what covers the whole picture.
static void look_at_ground(Engine *e, double rise, const float *lean) {
    const double cy = hd.cam_y + HEIGHT / 2;
    float view[16] = {1, 0, 0, 0, 0, (float)TILT_C, (float)-TILT_S, 0, 0, (float)-TILT_S, (float)-TILT_C, 0,
                      (float)-(hd.cam_x + WIDTH / 2), (float)(-cy * TILT_C - hd.shift - rise * TILT_S),
                      (float)(AWAY + cy * TILT_S - rise * TILT_C), 1};
    if (lean) {
        float both[16];
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++) {
                both[i * 4 + j] = 0;
                for (int k = 0; k < 4; k++) both[i * 4 + j] += lean[i * 4 + k] * view[k * 4 + j];
            }
        memcpy(view, both, sizeof view);
    }
    draw_matrices(e, view, hd.projection);
}

static void look_at_standing(Engine *e, const Spot *at) {
    const double dy = at->y - hd.cam_y - HEIGHT / 2;
    const float view[16] = {1, 0, 0, 0, 0, (float)hd.upright, 0, 0, 0, 0, 0, 0, (float)-(hd.cam_x + WIDTH / 2),
                            (float)(dy * TILT_C - at->z * TILT_S - hd.shift - at->foot * hd.upright),
                            (float)(AWAY - dy * TILT_S - at->z * TILT_C), 1};
    draw_matrices(e, view, hd.projection);
}

static void look_flat(Engine *e) {
    const float view[16] = {1, 0, 0, 0, 0, (float)hd.upright, 0, 0, 0, 0, 0, 0, (float)-(hd.cam_x + WIDTH / 2),
                            (float)(-(hd.cam_y + HEIGHT / 2) * hd.upright), (float)(hd.fx * (WIDTH / 2)), 1};
    draw_matrices(e, view, hd.projection);
}

// The game's camera object, which its overlays are placed by.
static void game_camera(Engine *e, double *x, double *y) {
    const Thing *camera = engine_thing(e, hd.camera);
    *x = val_number(camera ? thing_value(camera, name.X) : NULL, 0);
    *y = val_number(camera ? thing_value(camera, name.Y) : NULL, 0);
}

// Where the picture shows a point of the room at a height, and how large.
static void project(Engine *e, double x, double y, double rise, double *px, double *py, double *size) {
    double cx, cy;
    game_camera(e, &cx, &cy);
    const double dy = y - cy - HEIGHT / 2, far = AWAY - dy * TILT_S - rise * TILT_C;
    *px = WIDTH / 2 + (x - cx - WIDTH / 2) * hd.fx * (WIDTH / 2) / far;
    *py = HEIGHT / 2 + (dy * TILT_C - rise * TILT_S - hd.shift) * hd.fy * (HEIGHT / 2) / far;
    *size = hd.fx * (WIDTH / 2) / far;
}

static int whole(const Val *v, int otherwise) { return (int)val_number(v, otherwise); }

// ---- The game's things

// Which object layer a thing is on. Effects placed by their depth alone join the layer beside them,
// still in front of or behind everything there. -1: none.
static int level_of(const Pose *p) {
    for (int i = 0; i < LEVELS; i++)
        if (p->layer >= 0 ? p->layer == hd.object_layers[i] : fabs(p->depth - DEPTHS[i]) <= 30) return i;
    // A chest's item and the Fairy Queen come from above all layers.
    if (p->depth == 0 && (hd.types[p->object].sorted || p->object == hd.fairy_queen)) return LEVELS - 1;
    return -1;
}

// Finds out where a thing stands. False if the engine draws it into the room's picture.
static bool find_stand(const Thing *thing, const Pose *p, Stand *s) {
    const Type *type = &hd.types[p->object];
    int level = level_of(p);
    // What lies on the floor belongs to its picture, unless it is on scenery.
    const bool flat = level < 0;
    if (flat && type->placed && p->layer >= 0) level = p->layer == hd.floor_layers[0] ? 0 : p->layer == hd.floor_layers[1] ? 2 : -1;
    if (level < 0) return false;
    double foot = val_number(thing_value(thing, name.y_base), p->y);
    double middle = p->x, order = foot, below = 0;
    if (p->sprite) {
        // Blocks and signs are placed by their top left corner, a few creatures by their centre.
        below = p->height - p->origin_y;
        if (p->origin_y * 2 < p->height) {
            foot += below;
            below = 0;
            if (!type->sorted) order = foot;
        }
        if (p->origin_x * 4 < p->width) middle = p->x - p->origin_x + p->width / 2;
    }
    if (type->kind == KIND_FALL) {
        middle = p->x + val_number(thing_value(thing, name.W), p->width) / 2;
        foot = order = p->y + val_number(thing_value(thing, name.H), p->height);
        below = 0;
    }
    if (p->layer < 0) order += (DEPTHS[level] - p->depth) * 100;
    *s = (Stand){.level = level, .object = p->object, .middle = middle, .below = within(below, 0, 12)};
    s->raised = type->placed && rooms_spot(middle, foot + below - 2, level < 2, &s->spot);
    const bool lower = level < 2 || type->kind == KIND_FALL;
    if (!s->raised) s->spot = (Spot){foot, rooms_height(middle, foot, lower), foot, order};
    return !flat || s->raised;
}

static bool in_front(const Stand *one, const Stand *two) {
    if (one->level != two->level) return one->level > two->level;
    if (one->spot.order != two->spot.order) return one->spot.order > two->spot.order;
    return one->turn > two->turn;
}

static void sort_stands(void) {
    // The list is short and mostly in order already.
    for (int i = 1; i < hd.stand_count; i++) {
        const Stand moving = hd.stands[i];
        int at = i;
        while (at > 0 && in_front(&hd.stands[at - 1], &moving)) {
            hd.stands[at] = hd.stands[at - 1];
            at--;
        }
        hd.stands[at] = moving;
    }
}

static void collect(Engine *e) {
    Thing *const *things;
    const int count = engine_things(e, &things);
    const Thing *link = engine_thing(e, hd.link);
    // The game stops drawing what it sorts while the player dies.
    const bool alive = !link || whole(thing_value(link, name.State), 0) != 4;
    hd.stand_count = 0;
    if (count > hd.stand_room) {
        Stand *stands = realloc(hd.stands, (size_t)count * sizeof *stands);
        if (!stands) return;
        hd.stands = stands;
        hd.stand_room = count;
    }
    for (int i = 0; i < count; i++) {
        if (!thing_live(things[i])) continue;
        Pose p;
        thing_pose(e, things[i], &p);
        const Type *type = &hd.types[p.object];
        if (type->kind == KIND_SORTER) continue;
        if (!p.visible && (!type->sorted || !alive || !type->draws)) continue;
        // What the flat view leaves outside its frame stays out of this one too.
        if (p.sprite && p.y - p.origin_y > hd.cam_y + HEIGHT + 2) continue;
        Stand *s = &hd.stands[hd.stand_count];
        if (!find_stand(things[i], &p, s)) continue;
        s->thing = things[i];
        // In the same place newer things are behind older ones and what the game sorts is before both, as in the flat view.
        s->turn = type->sorted ? count + i : count - i;
        hd.stand_count++;
    }
    sort_stands();
}

// Wall lights and floor pieces belong to the picture that is draped over the room.
static bool is_painted(const Stand *s) {
    return hd.types[s->object].kind == KIND_PAINTED && s->level < 3 && !s->raised;
}

static void draw_painted(Engine *e, int level) {
    for (int i = 0; i < hd.stand_count; i++) {
        const Stand *s = &hd.stands[i];
        if (s->level == level && is_painted(s)) thing_draw(e, s->thing);
        if (level == 2 && hd.types[s->object].kind == KIND_FALL) thing_draw(e, s->thing);
    }
}

// ---- Scenery

static double props_x(void) { return floor(hd.cam_x) - PROPS_LEFT; }
static double props_y(void) { return floor(hd.cam_y) - PROPS_TOP; }

static uint32_t only_props(Engine *e, void *layer, int x, int y, uint32_t tile) {
    (void)e;
    return rooms_prop_tile(*(const int *)layer, x, y) ? tile : 0;
}

// The game's own light falls on them where they are in the flat room.
static void draw_prop_tiles(Engine *e) {
    draw_save(e);
    canvas_begin(e, hd.props_canvas);
    draw_clear(e, 0);
    draw_blend(e, BLEND_LAYER);
    for (int i = 0; i < PROP_LAYERS; i++) {
        canvas_begin_part(e, hd.props_canvas, i < FIRST_OVERHEAD ? 0 : PROPS_WIDTH, 0, PROPS_WIDTH, PROPS_HEIGHT, props_x(), props_y());
        engine_draw_tiles(e, rooms_layer(i), only_props, &i);
    }
    draw_restore(e);
}

// Those of a group whose foot is in these rows of the room. What stands leans by `lean` for every pixel of its height.
static bool draw_props(Engine *e, int group, double from, double to, const float lean[3], const float *shear) {
    const Room *rooms;
    const int count = rooms_list(&rooms);
    bool any = false;
    for (int i = 0; i < count; i++) {
        int first, corners;
        props_between(rooms[i].props, group, from, to, &first, &corners);
        if (!corners) continue;
        if (!any) {
            const float corner[2] = {(float)props_x(), (float)props_y()};
            look_at_ground(e, 0, shear);
            draw_smooth(e, true);
            draw_blend(e, BLEND_PREMULTIPLIED);
            shader_use(e, hd.props);
            shader_set(e, hd.props, hd.props_corner, corner, 2);
            shader_set(e, hd.props, hd.props_lean, lean, 3);
        }
        any = true;
        mesh_draw(e, rooms[i].prop_mesh, first, corners, hd.props_canvas);
    }
    if (any) {
        shader_use(e, -1);
        draw_blend(e, BLEND_NORMAL);
        draw_smooth(e, false);
    }
    return any;
}

// ---- Shadows

// They fall to the lower right, by this much for every pixel of height in the flat picture. They are
// gathered first so that they never darken each other.
#define FALL_X 0.55
#define FALL_Y 0.4

static void draw_shadows(Engine *e, int level, int first_group, int last_group) {
    canvas_begin(e, hd.canvases[SHADOWS]);
    draw_clear(e, 0);
    const double floor_z = level < 2 ? RELIEF_LOW : 0, x = FALL_X / PROP_RISE, y = FALL_Y / PROP_RISE;
    const float upright[3] = {0, 0, (float)PROP_RISE};
    const float shear[16] = {1, 0, 0, 0, 0, 1, 0, 0, (float)x, (float)y, 0, 0,
                             (float)(-floor_z * x), (float)(-floor_z * y), (float)floor_z, 1};
    for (int group = first_group; group <= last_group; group++) draw_props(e, group, -INFINITY, INFINITY, upright, shear);
    for (int i = 0; i < hd.stand_count; i++) {
        const Stand *s = &hd.stands[i];
        const Type *type = &hd.types[s->object];
        if (s->level != level || s->raised || !type->casts || type->kind != KIND_STANDING || !thing_live(s->thing)) continue;
        // Some sprites reach below their own position. The shadow starts at their lower end.
        const double end = s->spot.foot + s->below;
        const float lean[16] = {1, 0, 0, 0, (float)-FALL_X, (float)-FALL_Y, 0, 0, 0, 0, 1, 0,
                                (float)(end * FALL_X), (float)(end * (1 + FALL_Y)), 0, 1};
        look_at_ground(e, s->spot.z, lean);
        thing_draw(e, s->thing);
    }
}

// Things and scenery of one floor from the back to the front.
static void draw_things(Engine *e, int level, int first_group, int last_group) {
    const float lean[3] = {0, (float)(-TILT_C * hd.upright), (float)(TILT_S * hd.upright)};
    double done = -INFINITY;
    for (int i = 0; i <= hd.stand_count; i++) {
        const Stand *s = i < hd.stand_count ? &hd.stands[i] : NULL;
        if (s && (s->level != level || !thing_live(s->thing) || is_painted(s))) continue;
        // Feet may touch the foot of what is behind them.
        const double until = s ? fmax(floor(s->spot.order + 4) + 1, done) : INFINITY;
        if (until > done)
            for (int group = first_group; group <= last_group; group++) draw_props(e, group, done, until, lean, NULL);
        done = until;
        if (!s) break;
        const Kind kind = hd.types[s->object].kind;
        if (kind == KIND_FLOOR) look_at_ground(e, level < 2 ? RELIEF_LOW : 0, NULL);
        else if (kind == KIND_COVER) look_flat(e);
        else if (kind == KIND_PAINTED && !s->raised) look_at_ground(e, s->spot.z, NULL);
        else look_at_standing(e, &s->spot);
        thing_draw(e, s->thing);
    }
}

// ---- Drawing

static void drape(Engine *e, Pass pass) {
    const float corner[2] = {(float)hd.cam_x, (float)hd.cam_y};
    const Room *rooms;
    const int count = rooms_list(&rooms);
    look_at_ground(e, 0, NULL);
    draw_smooth(e, true);
    draw_blend(e, BLEND_PREMULTIPLIED);
    shader_use(e, hd.relief);
    shader_set(e, hd.relief, hd.relief_corner, corner, 2);
    // The rims come first: during a room change each lies under the other room.
    const Pass order[2] = {pass == PASS_LOWER ? PASS_LOWER_RIM : PASS_RIM, pass};
    for (int turn = pass == PASS_ROOF ? 1 : 0; turn < 2; turn++)
        for (int i = 0; i < count; i++) {
            const Relief *r = rooms[i].relief;
            const float sky = r->sky;
            shader_set(e, hd.relief, hd.relief_sky, &sky, 1);
            for (int k = 0; k < r->part_count; k++) {
                const Part *part = &r->parts[k];
                if (part->pass != order[turn] || part->bottom < hd.cam_y - 40 || part->top > hd.cam_y + 264) continue;
                mesh_draw(e, rooms[i].relief_mesh, part->first, part->count, CANVAS_GAME);
            }
        }
    shader_use(e, -1);
    draw_blend(e, BLEND_NORMAL);
    draw_smooth(e, false);
}

// Dust drifts through indoor light, close to the camera.
static void draw_dust(Engine *e) {
    const Room *here = rooms_current(e);
    if (!here || !here->relief->indoors) return;
    draw_blend(e, BLEND_ADD);
    for (int i = 0; i < 16; i++) {
        const double pace = 0.05 + (i % 5) * 0.022, size = 0.3 + (i % 3) * 0.2;
        double x = fmod(i * 61.7 + hd.frame * pace - hd.cam_x * 0.25, 272);
        double y = fmod(i * 37.3 - hd.frame * pace * 0.6 - hd.cam_y * 0.25, 240);
        if (x < 0) x += 272;
        if (y < 0) y += 240;
        x += degrees_sine(hd.frame * 0.7 + i * 47) * 5 - 8;
        y -= 8;
        draw_rect(e, (x - size) * SCALE, (y - size) * SCALE, (x + size + 1) * SCALE, (y + size + 1) * SCALE, 0xFFE8B0,
                  0.2 + 0.14 * degrees_sine(hd.frame * 1.3 + i * 80));
    }
    draw_blend(e, BLEND_NORMAL);
}

// Focus stays on the player. The far and near ends of the room fall out of focus and glow softly.
static void draw_lens(Engine *e) {
    draw_save(e);
    draw_smooth(e, true);
    draw_blend(e, BLEND_NONE);
    shader_use(e, hd.blur);
    for (int i = SOFT_X; i <= WIDE; i++) {
        const int w = WIDTH * SCALE / PART_OF[i], h = HEIGHT * SCALE / PART_OF[i];
        const bool across = i == SOFT_X || i == WIDE_X;
        const float step[2] = {across ? 1.2f / w : 0, across ? 0 : 1.2f / h};
        canvas_begin(e, hd.canvases[i]);
        shader_set(e, hd.blur, hd.blur_step, step, 2);
        canvas_draw(e, hd.canvases[i - 1], 0, 0, w, h, 0xFFFFFF, 1);
    }
    draw_restore(e);

    draw_save(e);
    draw_smooth(e, true);
    draw_blend(e, BLEND_NONE);
    const Thing *link = engine_thing(e, hd.link);
    if (link) {
        Pose p;
        double x, y, size;
        thing_pose(e, link, &p);
        project(e, p.x, p.y - 8, 0, &x, &y, &size);
        hd.focus = mix(hd.focus, within(y / HEIGHT, 0.25, 0.8), 0.12);
    }
    const float focus[4] = {(float)hd.focus, 0.2f, 0.5f, (float)(val_number(engine_global(e, name.NovaHDBlur), 5) / 10)};
    const float look[4] = {0.55f, 0.3f, 1.08f, 0};
    shader_use(e, hd.lens);
    shader_set(e, hd.lens, hd.lens_focus, focus, 4);
    shader_set(e, hd.lens, hd.lens_look, look, 4);
    shader_set_texture(e, hd.lens_soft, hd.canvases[SOFT]);
    shader_set_texture(e, hd.lens_wide, hd.canvases[WIDE]);
    canvas_draw(e, hd.canvases[SCENE], hd.cam_x, hd.cam_y, WIDTH, HEIGHT, 0xFFFFFF, 1);
    draw_restore(e);
}

// Called between tile layers with the picture drawn so far.
static void draw_pass(Engine *e, int pass) {
    // Which scenery belongs to a pass: on the lower floor, or on the upper one with what rises to it.
    static const int first_group[PASSES] = {GROUP_LOWER, GROUP_OVER, 0, 0}, last_group[PASSES] = {GROUP_LOWER, GROUP_UPPER, -1, -1};
    if (pass == AT_LOWER) {
        engine_camera(e, &hd.cam_x, &hd.cam_y);
        const Room *here = rooms_current(e);
        const double rim = here && !here->relief->sky ? within(1 - (hd.cam_y - here->top - 16) / 48, 0, 1) : 0;
        aim(mix(hd.rim, rim, 0.15));
        collect(e);
        draw_prop_tiles(e);
    }
    if (pass <= AT_UPPER)
        for (int level = FIRST_LEVEL[pass]; level <= LAST_LEVEL[pass]; level++) draw_painted(e, level);

    draw_save(e);
    canvas_begin(e, hd.canvases[SCENE]);
    if (pass == AT_LOWER) draw_clear(e, 1);
    drape(e, pass == AT_LOWER ? PASS_LOWER : pass == AT_UPPER ? PASS_UPPER : PASS_ROOF);
    if (pass <= AT_UPPER) {
        // Scenery that reaches over the upper floor still throws its shadow on the lower one.
        draw_shadows(e, FIRST_LEVEL[pass], pass == AT_LOWER ? GROUP_LOWER : GROUP_UPPER, pass == AT_LOWER ? GROUP_OVER : GROUP_UPPER);
        canvas_begin(e, hd.canvases[SCENE]);
        canvas_draw(e, hd.canvases[SHADOWS], 0, 0, WIDTH * SCALE, HEIGHT * SCALE, 0, 0.42);
    }
    for (int level = FIRST_LEVEL[pass]; level <= LAST_LEVEL[pass]; level++) {
        const bool floor_level = level == FIRST_LEVEL[pass];
        draw_things(e, level, floor_level ? first_group[pass] : 0, floor_level ? last_group[pass] : -1);
    }
    if (pass == AT_TOP) {
        canvas_begin(e, hd.canvases[SCENE]);
        draw_dust(e);
    }
    draw_restore(e);

    if (pass == AT_TOP) {
        draw_blend(e, BLEND_NORMAL);
        draw_lens(e);
    } else {
        // The next layers start on a clear picture and keep their own transparency.
        draw_blend(e, BLEND_NONE);
        draw_rect(e, hd.cam_x - 1, hd.cam_y - 1, hd.cam_x + WIDTH + 2, hd.cam_y + HEIGHT + 2, 0, 0);
        draw_blend(e, BLEND_LAYER);
    }
}

// ---- What the game's scripts ask of this view. Their own versions describe the flat one.

static void answer_native(Engine *e, Call *call) { (void)e, call_return(call, hd.ready); }
static void answer_on(Engine *e, Call *call) { (void)e, call_return(call, hd.on); }

// Screen position in game pixels of a point on the upper floor.
static void answer_point(Engine *e, Call *call) {
    if (!hd.on) {
        call_original(call);
        return;
    }
    double point[2], size;
    project(e, val_number(call_argument(call, 0), 0), val_number(call_argument(call, 1), 0), 0, &point[0], &point[1], &size);
    call_return_list(call, point, 2);
}

// How a flat picture beside a point has to move to appear where the tilted camera shows that point.
static void follow(Engine *e, double x, double y, double *size, double *dx, double *dy) {
    double cx, cy, px, py;
    game_camera(e, &cx, &cy);
    project(e, x, y, rooms_height(x, y, false), &px, &py, size);
    *dx = px - (x - cx) * *size;
    *dy = py - (y - cy) * *size;
}

static void answer_follow(Engine *e, Call *call) {
    if (!hd.on) {
        call_original(call);
        return;
    }
    double size, dx, dy;
    follow(e, val_number(call_argument(call, 0), 0), val_number(call_argument(call, 1), 0), &size, &dx, &dy);
    const double matrix[16] = {size, 0, 0, 0, 0, size, 0, 0, 0, 0, 1, 0, dx * SCALE, dy * SCALE, 0, 1};
    call_return_list(call, matrix, 16);
}

// The same for something the game draws over the finished picture, in room coordinates.
static void answer_shift(Engine *e, Call *call) {
    if (!hd.on) return;
    double size, dx, dy, cx, cy;
    follow(e, val_number(call_argument(call, 0), 0), val_number(call_argument(call, 1), 0), &size, &dx, &dy);
    game_camera(e, &cx, &cy);
    const float world[16] = {(float)size, 0, 0, 0, 0, (float)size, 0, 0, 0, 0, 1, 0,
                             (float)(dx + cx * (1 - size)), (float)(dy + cy * (1 - size)), 0, 1};
    draw_world(e, world);
}

static void answer_unshift(Engine *e, Call *call) {
    (void)call;
    if (hd.on) draw_world(e, NULL);
}

// Where the player's shifted picture shows a point beside the player.
static void answer_beside(Engine *e, Call *call) {
    const Thing *link = engine_thing(e, hd.link);
    if (!hd.on || !link) {
        call_original(call);
        return;
    }
    Pose p;
    double size, dx, dy, cx, cy;
    thing_pose(e, link, &p);
    follow(e, p.x, p.y, &size, &dx, &dy);
    game_camera(e, &cx, &cy);
    const double point[2] = {cx + (val_number(call_argument(call, 0), 0) - cx) * size + dx,
                             cy + (val_number(call_argument(call, 1), 0) - cy) * size + dy};
    call_return_list(call, point, 2);
}

// Around something that covers the whole picture while the view is tilted.
static void answer_cover(Engine *e, Call *call) {
    (void)call;
    if (!hd.on) return;
    draw_save(e);
    look_flat(e);
}
static void answer_uncover(Engine *e, Call *call) {
    (void)call;
    if (hd.on) draw_restore(e);
}

// ---- Called by the engine

enum { IS_SORTED = -1, CASTS = -2, IS_PLACED = -3 };  // marks besides the kinds, inherited by descendants

static void mark(Engine *e, const char *const *names, int count, int kind) {
    for (int i = 0; i < count; i++) {
        const int ancestor = engine_object(e, names[i]);
        for (int o = 0; ancestor >= 0 && o < engine_object_count(e); o++) {
            if (kind >= 0 ? o != ancestor : !engine_object_is(e, o, ancestor)) continue;
            Type *type = &hd.types[o];
            if (kind == IS_SORTED) type->sorted = true;
            else if (kind == CASTS) type->casts = true;
            else if (kind == IS_PLACED) type->placed = true;
            else type->kind = (uint8_t)kind;
        }
    }
}

void hd2d_open(Engine *e) {
    static const char *const fall[] = {"oWaterfall"}, *const cover[] = {"oChessBoard"}, *const sorter[] = {"oDepthDrawObjs"};
    static const struct {
        const char *code;
        Script script;
    } answers[] = {
        {"gml_Script_NovaHD_Native", answer_native}, {"gml_Script_NovaHD_On", answer_on},
        {"gml_Script_NovaHD_Point", answer_point},   {"gml_Script_NovaHD_Follow", answer_follow},
        {"gml_Script_NovaHD_Shift", answer_shift},   {"gml_Script_NovaHD_Unshift", answer_unshift},
        {"gml_Script_NovaHD_Beside", answer_beside}, {"gml_Script_NovaHD_Cover", answer_cover},
        {"gml_Script_NovaHD_Uncover", answer_uncover},
    };
    memset(&hd, 0, sizeof hd);
    for (int i = 0; i < CANVASES; i++) hd.canvases[i] = CANVAS_GAME;
    hd.props_canvas = CANVAS_GAME;
    for (int i = 0; i < COUNT(answers); i++)
        if (!engine_replace(e, answers[i].code, answers[i].script)) return;  // another game, or without this patch
#define FIND(text) name.text = engine_name(e, #text);
    NAMES(FIND)
#undef FIND
    rooms_open(e);
    hd.link = engine_object(e, "oLink");
    hd.camera = engine_object(e, "oCamera");
    hd.fairy_queen = engine_object(e, "oFairy_Queen");
    hd.types = calloc((size_t)engine_object_count(e), sizeof *hd.types);
    if (!hd.types || hd.link < 0 || hd.camera < 0) return;
    for (int o = 0; o < engine_object_count(e); o++) hd.types[o].draws = engine_object_draws(e, o);
    mark(e, SORTED, COUNT(SORTED), IS_SORTED);
    mark(e, FLOOR, COUNT(FLOOR), KIND_FLOOR);
    mark(e, PAINTED, COUNT(PAINTED), KIND_PAINTED);
    mark(e, fall, 1, KIND_FALL);
    mark(e, cover, 1, KIND_COVER);
    mark(e, sorter, 1, KIND_SORTER);
    mark(e, BODIES, COUNT(BODIES), CASTS);
    mark(e, PLACED, COUNT(PLACED), IS_PLACED);
    hd.relief = shader_create(e, "relief", RELIEF_VERTEX, RELIEF_FRAGMENT);
    hd.props = shader_create(e, "props", PROPS_VERTEX, PROPS_FRAGMENT);
    hd.blur = shader_create(e, "blur", FLAT_VERTEX, BLUR_FRAGMENT);
    hd.lens = shader_create(e, "lens", FLAT_VERTEX, LENS_FRAGMENT);
    if (hd.relief < 0 || hd.props < 0 || hd.blur < 0 || hd.lens < 0) return;
    hd.relief_corner = shader_value(e, hd.relief, "Corner");
    hd.relief_sky = shader_value(e, hd.relief, "Sky");
    hd.props_corner = shader_value(e, hd.props, "Corner");
    hd.props_lean = shader_value(e, hd.props, "Lean");
    hd.blur_step = shader_value(e, hd.blur, "Step");
    hd.lens_focus = shader_value(e, hd.lens, "Focus");
    hd.lens_look = shader_value(e, hd.lens, "Look");
    hd.lens_soft = shader_texture(e, hd.lens, "Soft");
    hd.lens_wide = shader_texture(e, hd.lens, "Wide");
    hd.focus = 0.6;
    aim(1);
    hd.ready = true;
}

static void release(Engine *e) {
    rooms_close(e);
    for (int i = 0; i <= CANVASES; i++) {
        int *canvas = i < CANVASES ? &hd.canvases[i] : &hd.props_canvas;
        if (*canvas != CANVAS_GAME) canvas_free(e, *canvas);
        *canvas = CANVAS_GAME;
    }
}

void hd2d_close(Engine *e) {
    release(e);
    free(hd.types);
    free(hd.stands);
    memset(&hd, 0, sizeof hd);
}

void hd2d_frame(Engine *e) {
    const bool on = hd.ready && val_number(engine_global(e, name.NovaHDView), 0) > 0.5 &&
                    val_number(engine_global(e, name.ArcadeVP_Show), 0) < 0.5 && engine_thing(e, hd.camera) &&
                    whole(engine_global(e, name.CurrentRoomIndex), -1) != -1;
    if (on && !hd.on) {
        for (int i = 0; i < CANVASES; i++)
            hd.canvases[i] = canvas_create(e, WIDTH * SCALE / PART_OF[i], HEIGHT * SCALE / PART_OF[i]);
        hd.props_canvas = canvas_create(e, PROPS_WIDTH * 2, PROPS_HEIGHT);
    }
    if (!on && hd.on) release(e);
    hd.on = on;
    hd.frame++;
    if (!on) return;
    for (int i = 0; i < LEVELS; i++) hd.object_layers[i] = engine_layer(e, OBJECT_LAYERS[i]);
    for (int i = 0; i < 2; i++) hd.floor_layers[i] = engine_layer(e, i ? "ObjsFloor_Upper" : "ObjsFloor_Lower");
    for (int i = 0; i < PASSES; i++) hd.tile_layers[i] = engine_layer(e, TILE_LAYERS[i]);
    rooms_update(e);
}

void hd2d_layer_begin(Engine *e, int layer) {
    if (!hd.on || engine_view(e) != VIEW) return;
    for (int i = 0; i < AT_TOP; i++)
        if (layer == hd.tile_layers[i]) draw_pass(e, i);
}

void hd2d_layer_end(Engine *e, int layer) {
    if (hd.on && engine_view(e) == VIEW && layer == hd.tile_layers[AT_TOP]) draw_pass(e, AT_TOP);
}

bool hd2d_draws(Engine *e, const Thing *thing) {
    if (!hd.on || engine_view(e) != VIEW) return false;
    Pose p;
    thing_pose(e, thing, &p);
    Stand s;
    return find_stand(thing, &p, &s);
}

bool hd2d_picks_tiles(Engine *e, int layer) {
    if (!hd.on || engine_view(e) != VIEW) return false;
    for (hd.prop_layer = 0; hd.prop_layer < PROP_LAYERS; hd.prop_layer++)
        if (layer == rooms_layer(hd.prop_layer)) return true;
    return false;
}

uint32_t hd2d_tile(Engine *e, int layer, int x, int y, uint32_t tile) {
    (void)layer;
    return rooms_prop_tile(hd.prop_layer, x, y) ? rooms_bare_tile(e, hd.prop_layer, x, y) : tile;
}
