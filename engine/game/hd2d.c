// HD-2D view: the room becomes a raised model under a tilted camera and its sprites stand upright.
//
// The engine still draws every tile layer. Between the layers this takes the finished picture,
// drapes it over a height map and stands the game's objects on it.
#include "hd2d.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "hd2d_shaders.h"
#include "relief.h"

#define COUNT(list) ((int)(sizeof(list) / sizeof *(list)))
enum { VIEW = 1, WIDTH = 256, HEIGHT = 224, SCALE = 4, TILE = 8, LEVELS = 5, MODELS = 4 };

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

typedef enum Kind {
    KIND_LAYER,    // drawn by its layer
    KIND_SORTED,   // drawn by the game in the order of its position
    KIND_FLOOR,    // spread over the floor
    KIND_PAINTED,  // part of the room's picture
    KIND_COVER,    // covers the picture
    KIND_SORTER    // the game's object that draws the sorted ones
} Kind;

static const char *const SORTED[] = {"oLink", "oEnemy", "oSword", "oItem", "oBomb", "oShopKeeper", "oHeartGuy",
                                     "oArcades", "oNPC", "oEffects", "oZora"};
static const char *const FLOOR[] = {"oRainDrop", "oRainSplash", "oLeaf_Outside", "oCrystalEnd"};
static const char *const PAINTED[] = {"oHookshot", "oEnemy_Pikit_Tongue", "oPushBlock", "oWallLight", "oMovingFloor",
                                      "oWarp", "oFloorSwitch", "oStoreSign", "oCurtain", "oBoss_Lanmola_Dirt1",
                                      "oBoss_Lanmola_Dirt2", "oDelavantDirt"};
// These throw a shadow on the floor. Lights, projectiles and effects do not.
static const char *const BODIES[] = {"oLink", "oEnemy", "oNPC", "oShopKeeper", "oHeartGuy", "oDeadHungryGuy",
                                     "oPickupObj", "oItem", "oArcades", "oSign", "oTorch", "oGemRock", "oPrisoner",
                                     "oFairy_Queen", "oTreasureLarge", "oSaveTent", "oPopMachine"};

typedef struct Type {
    uint8_t kind;
    bool casts;  // a shadow
    bool draws;  // has a Draw event
} Type;

// The game's own names for what this reads.
#define NAMES(DO)                                                                                               \
    DO(NovaHDView) DO(NovaHDBlur) DO(ArcadeVP_Show) DO(CurrentRoomIndex) DO(TransitionRoomIndex) DO(Level)      \
    DO(Index) DO(Rooms) DO(x) DO(y) DO(TileX) DO(TileY) DO(TileW) DO(TileH) DO(Template) DO(Stairs) DO(height)  \
    DO(gid) DO(X) DO(Y) DO(State) DO(y_base) DO(TMID_Tiles_Ceiling) DO(TMID_Tiles_Highest)                      \
    DO(TMID_Tiles_Higher) DO(TMID_Walls_Upper) DO(TMID_Floor_Upper) DO(TMID_Walls_Lower)
static struct {
#define FIELD(text) int text;
    NAMES(FIELD)
#undef FIELD
} name;

typedef struct Model {
    int room, floor;  // the game's numbers for them
    double left, top, right, bottom;
    int tile_x, tile_y;  // of the room on the floor's tile maps
    uint8_t *cells;      // what the model was built from
    Relief *relief;
    int mesh;
} Model;

typedef struct Stand {  // a thing and where it stands
    Thing *thing;
    int level, object;
    int turn;  // decides between things in the same place
    double order, foot, middle, below;
} Stand;

static struct {
    bool ready, on;
    long frame;
    Type *types;
    int link, camera, fairy_queen;
    int object_layers[LEVELS], tile_layers[PASSES];
    int canvases[CANVASES];
    int relief, relief_corner, relief_sky, blur, blur_step, lens, lens_focus, lens_look, lens_soft, lens_wide;
    Model models[MODELS];
    int model_count;
    uint32_t tiles_seen;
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

static void look_at_standing(Engine *e, double foot, double rise) {
    const double dy = foot - hd.cam_y - HEIGHT / 2;
    const float view[16] = {1, 0, 0, 0, 0, (float)hd.upright, 0, 0, 0, 0, 0, 0, (float)-(hd.cam_x + WIDTH / 2),
                            (float)(dy * TILT_C - rise * TILT_S - hd.shift - foot * hd.upright),
                            (float)(AWAY - dy * TILT_S - rise * TILT_C), 1};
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

// ---- Room models

typedef struct Place {
    double x, y;
    int tile_x, tile_y, tile_w, tile_h;
    const Val *stairs;
} Place;

static int whole(const Val *v, int otherwise) { return (int)val_number(v, otherwise); }
static int current_floor(Engine *e) { return whole(val_member(engine_global(e, name.Level), name.Index), -1); }

static bool find_place(Engine *e, int room, Place *p) {
    const Val *v = val_item(val_member(engine_global(e, name.Level), name.Rooms), room);
    if (!v) return false;
    p->x = val_number(val_member(v, name.x), 0);
    p->y = val_number(val_member(v, name.y), 0);
    p->tile_x = whole(val_member(v, name.TileX), 0);
    p->tile_y = whole(val_member(v, name.TileY), 0);
    p->tile_w = whole(val_member(v, name.TileW), 0);
    p->tile_h = whole(val_member(v, name.TileH), 0);
    p->stairs = val_member(val_member(v, name.Template), name.Stairs);
    return p->tile_w > 0 && p->tile_h > 0 && p->tile_w <= 512 && p->tile_h <= 512;
}

enum { CEILING, HIGHEST, HIGHER, WALLS, FLOOR_TILES, WALLS_LOWER, MAPS };

static uint32_t find_maps(Engine *e, Tiles maps[MAPS]) {
    const int names[MAPS] = {name.TMID_Tiles_Ceiling, name.TMID_Tiles_Highest, name.TMID_Tiles_Higher,
                             name.TMID_Walls_Upper, name.TMID_Floor_Upper, name.TMID_Walls_Lower};
    uint32_t changes = 0;
    for (int i = 0; i < MAPS; i++) {
        engine_tiles(e, whole(engine_global(e, names[i]), -1), &maps[i]);
        changes += maps[i].changes;
    }
    return changes;
}

static uint32_t tile(const Tiles *map, int x, int y) {
    return x < 0 || y < 0 || x >= map->columns || y >= map->rows ? 0 : map->data[y * map->columns + x];
}

// The wall layers also hold tables, statues, stairs and rails. Those are drawn with their own depth
// and stay flat. In the forest everything on the wall layer is a tree or a wall.
static bool is_wall(uint32_t data, bool forest) {
    if (!data) return false;
    if (forest) return true;
    const int column = (data & TILE_INDEX) % 156, row = (data & TILE_INDEX) / 156;
    if (row < 4) return false;
    if (row < 76) return column < 34;
    return column >= 101 || (row >= 94 && column >= 84);
}

static uint8_t *read_cells(Engine *e, int tile_x, int tile_y, int tile_w, int tile_h, bool forest) {
    const int w = tile_w + RELIEF_RIM * 2, h = tile_h + RELIEF_RIM * 2;
    uint8_t *cells = malloc((size_t)w * (size_t)h);
    Tiles maps[MAPS];
    if (!cells) return NULL;
    find_maps(e, maps);
    for (int ty = 0; ty < h; ty++)
        for (int tx = 0; tx < w; tx++) {
            const int rx = (int)within(tx - RELIEF_RIM, 0, tile_w - 1), ry = (int)within(ty - RELIEF_RIM, 0, tile_h - 1);
            const int x = tile_x + rx, y = tile_y + ry;
            const uint32_t upper = tile(&maps[WALLS], x, y);
            const bool roof = tile(&maps[CEILING], x, y) != 0;
            uint8_t c = 0;
            if (roof) c |= CELL_ROOF;
            if (roof || is_wall(upper, forest)) c |= CELL_WALL;
            if (roof || tile(&maps[HIGHEST], x, y) || tile(&maps[HIGHER], x, y)) c |= CELL_ABOVE;
            if (roof || upper || tile(&maps[FLOOR_TILES], x, y)) c |= CELL_COVER;
            if ((c & CELL_WALL) || is_wall(tile(&maps[WALLS_LOWER], x, y), forest)) c |= CELL_UNDER;
            if (rx == tx - RELIEF_RIM && ry == ty - RELIEF_RIM) c |= CELL_INNER;
            cells[ty * w + tx] = c;
        }
    return cells;
}

static void drop_model(Engine *e, int index) {
    Model *m = &hd.models[index];
    mesh_free(e, m->mesh);
    relief_free(m->relief);
    free(m->cells);
    hd.model_count--;
    memmove(m, m + 1, (size_t)(hd.model_count - index) * sizeof *m);
}

static void drop_models(Engine *e) {
    while (hd.model_count > 0) drop_model(e, hd.model_count - 1);
}

static bool make_model(Engine *e, int room, int floor, Model *m) {
    Place place;
    Stairs stairs[16];
    int stair_count = 0;
    if (!find_place(e, room, &place)) return false;
    for (int i = 0; i < val_count(place.stairs) && stair_count < COUNT(stairs); i++) {
        const Val *s = val_item(place.stairs, i);
        stairs[stair_count++] = (Stairs){whole(val_member(s, name.x), 0), whole(val_member(s, name.y), 0),
                                         whole(val_member(s, name.height), 0), whole(val_member(s, name.gid), 0) == 8};
    }
    *m = (Model){.room = room, .floor = floor, .left = place.x, .top = place.y,
                 .right = place.x + place.tile_w * TILE, .bottom = place.y + place.tile_h * TILE,
                 .tile_x = place.tile_x, .tile_y = place.tile_y};
    m->cells = read_cells(e, place.tile_x, place.tile_y, place.tile_w, place.tile_h, floor == 0);
    if (!m->cells) return false;
    m->relief = relief_build(m->cells, place.tile_w + RELIEF_RIM * 2, place.tile_h + RELIEF_RIM * 2,
                             place.x - RELIEF_RIM * TILE, place.y - RELIEF_RIM * TILE, floor == 0, stairs, stair_count);
    if (!m->relief) {
        free(m->cells);
        return false;
    }
    m->mesh = mesh_create(e, m->relief->corners, m->relief->corner_count);
    free(m->relief->corners);
    m->relief->corners = NULL;
    return true;
}

static Model *room_model(Engine *e, int room) {
    const int floor = current_floor(e);
    for (int i = 0; i < hd.model_count; i++)
        if (hd.models[i].room == room && hd.models[i].floor == floor) return &hd.models[i];
    // Keep only the current room and the one being entered.
    const int here = whole(engine_global(e, name.CurrentRoomIndex), -1);
    const int next = whole(engine_global(e, name.TransitionRoomIndex), -1);
    for (int i = hd.model_count - 1; i >= 0; i--)
        if (hd.models[i].floor != floor || (hd.models[i].room != here && hd.models[i].room != next)) drop_model(e, i);
    if (hd.model_count == MODELS) drop_model(e, 0);
    if (!make_model(e, room, floor, &hd.models[hd.model_count])) return NULL;
    return &hd.models[hd.model_count++];
}

// Tiles changed since the last picture: rebuild only the rooms whose shape is different.
static void check_models(Engine *e) {
    Tiles maps[MAPS];
    const uint32_t changes = find_maps(e, maps);
    const bool changed = changes != hd.tiles_seen;
    hd.tiles_seen = changes;
    const int floor = current_floor(e);
    for (int i = hd.model_count - 1; i >= 0; i--) {
        const Model *m = &hd.models[i];
        Place p;
        bool same = m->floor == floor && find_place(e, m->room, &p) && p.x == m->left && p.y == m->top &&
                    p.tile_x == m->tile_x && p.tile_y == m->tile_y && p.x + p.tile_w * TILE == m->right &&
                    p.y + p.tile_h * TILE == m->bottom;
        if (same && changed) {
            uint8_t *cells = read_cells(e, p.tile_x, p.tile_y, p.tile_w, p.tile_h, floor == 0);
            same = cells && !memcmp(cells, m->cells, (size_t)m->relief->w * (size_t)m->relief->h);
            free(cells);
        }
        if (!same) drop_model(e, i);
    }
}

static double height_at(double x, double y, bool deep) {
    for (int i = 0; i < hd.model_count; i++) {
        const Model *m = &hd.models[i];
        if (x >= m->left && y >= m->top && x < m->right && y < m->bottom) return relief_height(m->relief, x, y, deep);
    }
    return deep ? RELIEF_LOW : 0;
}

// ---- The game's things

// Which object layer a thing is on. Effects placed by their depth alone join the layer beside them,
// still in front of or behind everything there. -1: none.
static int level_of(const Pose *p) {
    for (int i = 0; i < LEVELS; i++)
        if (p->layer >= 0 ? p->layer == hd.object_layers[i] : fabs(p->depth - DEPTHS[i]) <= 30) return i;
    // A chest's item and the Fairy Queen come from above all layers.
    if (p->depth == 0 && (hd.types[p->object].kind == KIND_SORTED || p->object == hd.fairy_queen)) return LEVELS - 1;
    return -1;
}

static bool in_front(const Stand *one, const Stand *two) {
    if (one->level != two->level) return one->level > two->level;
    if (one->order != two->order) return one->order > two->order;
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
        if (!p.visible && (type->kind != KIND_SORTED || !alive || !type->draws)) continue;
        const int level = level_of(&p);
        if (level < 0) continue;
        double foot = val_number(thing_value(things[i], name.y_base), p.y);
        double middle = p.x, order = foot, below = 0;
        if (p.sprite) {
            // What the flat view leaves outside its frame stays out of this one too.
            if (p.y - p.origin_y > hd.cam_y + HEIGHT + 2) continue;
            // Blocks and signs are placed by their top left corner, a few creatures by their centre.
            below = p.height - p.origin_y;
            if (p.origin_y * 2 < p.height) {
                foot += below;
                below = 0;
                if (type->kind != KIND_SORTED) order = foot;
            }
            if (p.origin_x * 4 < p.width) middle = p.x - p.origin_x + p.width / 2;
        }
        if (p.layer < 0) order += (DEPTHS[level] - p.depth) * 100;
        // In the same place newer things are behind older ones and what the game sorts is before both, as in the flat view.
        const int turn = type->kind == KIND_SORTED ? count + i : count - i;
        hd.stands[hd.stand_count++] = (Stand){things[i], level, p.object, turn, order, foot, middle, within(below, 0, 12)};
    }
    sort_stands();
}

// Wall lights and floor pieces belong to the picture that is draped over the room.
static void draw_painted(Engine *e, int level) {
    for (int i = 0; i < hd.stand_count; i++) {
        const Stand *s = &hd.stands[i];
        if (s->level == level && hd.types[s->object].kind == KIND_PAINTED) thing_draw(e, s->thing);
    }
}

// Shadows fall to the lower right. They are gathered first so that they never darken each other.
static bool draw_shadows(Engine *e, int level) {
    bool any = false;
    for (int i = 0; i < hd.stand_count; i++) {
        const Stand *s = &hd.stands[i];
        if (s->level != level || !hd.types[s->object].casts || !thing_live(s->thing)) continue;
        if (!any) {
            any = true;
            canvas_begin(e, hd.canvases[SHADOWS]);
            draw_clear(e, 0);
        }
        // Some sprites reach below their own position. The shadow starts at their lower end.
        const double end = s->foot + s->below;
        const float lean[16] = {1, 0, 0, 0, -0.55f, -0.4f, 0, 0, 0, 0, 1, 0, (float)(end * 0.55), (float)(end * 1.4), 0, 1};
        look_at_ground(e, height_at(s->middle, s->foot, level < 2), lean);
        thing_draw(e, s->thing);
    }
    return any;
}

static void draw_things(Engine *e, int level) {
    for (int i = 0; i < hd.stand_count; i++) {
        const Stand *s = &hd.stands[i];
        if (s->level != level || !thing_live(s->thing)) continue;
        const Kind kind = hd.types[s->object].kind;
        if (kind == KIND_PAINTED && level < 3) continue;
        if (kind == KIND_FLOOR) {
            look_at_ground(e, level < 2 ? RELIEF_LOW : 0, NULL);
        } else if (kind == KIND_COVER) {
            look_flat(e);
        } else {
            const double rise = height_at(s->middle, s->foot, level < 2);
            if (kind == KIND_PAINTED) look_at_ground(e, rise, NULL);
            else look_at_standing(e, s->foot, rise);
        }
        thing_draw(e, s->thing);
    }
}

// ---- Drawing

static void drape(Engine *e, Pass pass) {
    const float corner[2] = {(float)hd.cam_x, (float)hd.cam_y};
    look_at_ground(e, 0, NULL);
    draw_smooth(e, true);
    draw_blend(e, BLEND_PREMULTIPLIED);
    shader_use(e, hd.relief);
    shader_set(e, hd.relief, hd.relief_corner, corner, 2);
    // The rims come first: during a room change each lies under the other room.
    const Pass order[2] = {PASS_RIM, pass};
    for (int turn = pass == PASS_UPPER ? 0 : 1; turn < 2; turn++)
        for (int i = 0; i < hd.model_count; i++) {
            const Relief *r = hd.models[i].relief;
            const float sky = r->sky;
            shader_set(e, hd.relief, hd.relief_sky, &sky, 1);
            for (int k = 0; k < r->part_count; k++) {
                const Part *part = &r->parts[k];
                if (part->pass != order[turn] || part->bottom < hd.cam_y - 40 || part->top > hd.cam_y + 264) continue;
                mesh_draw(e, hd.models[i].mesh, part->first, part->count, CANVAS_GAME);
            }
        }
    shader_use(e, -1);
    draw_blend(e, BLEND_NORMAL);
    draw_smooth(e, false);
}

// Dust drifts through indoor light, close to the camera.
static void draw_dust(Engine *e) {
    const Model *here = room_model(e, whole(engine_global(e, name.CurrentRoomIndex), -1));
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
    if (pass == AT_LOWER) {
        engine_camera(e, &hd.cam_x, &hd.cam_y);
        check_models(e);
        const Model *here = room_model(e, whole(engine_global(e, name.CurrentRoomIndex), -1));
        const double top = here ? here->top : 0;
        const int next = whole(engine_global(e, name.TransitionRoomIndex), -1);
        if (next != -1) room_model(e, next);
        aim(mix(hd.rim, within(1 - (hd.cam_y - top - 16) / 48, 0, 1), 0.15));
        collect(e);
    }
    if (pass <= AT_UPPER)
        for (int level = FIRST_LEVEL[pass]; level <= LAST_LEVEL[pass]; level++) draw_painted(e, level);

    draw_save(e);
    canvas_begin(e, hd.canvases[SCENE]);
    if (pass == AT_LOWER) draw_clear(e, 1);
    drape(e, pass == AT_LOWER ? PASS_LOWER : pass == AT_UPPER ? PASS_UPPER : PASS_ROOF);
    const bool shade = pass <= AT_UPPER && draw_shadows(e, FIRST_LEVEL[pass]);
    canvas_begin(e, hd.canvases[SCENE]);
    if (shade) canvas_draw(e, hd.canvases[SHADOWS], 0, 0, WIDTH * SCALE, HEIGHT * SCALE, 0, 0.42);
    for (int level = FIRST_LEVEL[pass]; level <= LAST_LEVEL[pass]; level++) draw_things(e, level);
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
    project(e, x, y, height_at(x, y, false), &px, &py, size);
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

static void mark(Engine *e, const char *const *names, int count, int kind) {
    for (int i = 0; i < count; i++) {
        const int ancestor = engine_object(e, names[i]);
        for (int o = 0; ancestor >= 0 && o < engine_object_count(e); o++) {
            if (kind < 0) {
                if (engine_object_is(e, o, ancestor)) hd.types[o].casts = true;
            } else if (kind == KIND_SORTED ? engine_object_is(e, o, ancestor) : o == ancestor) {
                hd.types[o].kind = (uint8_t)kind;
            }
        }
    }
}

void hd2d_open(Engine *e) {
    static const char *const cover[] = {"oChessBoard"}, *const sorter[] = {"oDepthDrawObjs"};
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
    for (int i = 0; i < COUNT(answers); i++)
        if (!engine_replace(e, answers[i].code, answers[i].script)) return;  // another game, or without this patch
#define FIND(text) name.text = engine_name(e, #text);
    NAMES(FIND)
#undef FIND
    hd.link = engine_object(e, "oLink");
    hd.camera = engine_object(e, "oCamera");
    hd.fairy_queen = engine_object(e, "oFairy_Queen");
    hd.types = calloc((size_t)engine_object_count(e), sizeof *hd.types);
    if (!hd.types || hd.link < 0 || hd.camera < 0) return;
    for (int o = 0; o < engine_object_count(e); o++) hd.types[o].draws = engine_object_draws(e, o);
    mark(e, SORTED, COUNT(SORTED), KIND_SORTED);
    mark(e, FLOOR, COUNT(FLOOR), KIND_FLOOR);
    mark(e, PAINTED, COUNT(PAINTED), KIND_PAINTED);
    mark(e, cover, 1, KIND_COVER);
    mark(e, sorter, 1, KIND_SORTER);
    mark(e, BODIES, COUNT(BODIES), -1);
    hd.relief = shader_create(e, "relief", RELIEF_VERTEX, RELIEF_FRAGMENT);
    hd.blur = shader_create(e, "blur", FLAT_VERTEX, BLUR_FRAGMENT);
    hd.lens = shader_create(e, "lens", FLAT_VERTEX, LENS_FRAGMENT);
    if (hd.relief < 0 || hd.blur < 0 || hd.lens < 0) return;
    hd.relief_corner = shader_value(e, hd.relief, "Corner");
    hd.relief_sky = shader_value(e, hd.relief, "Sky");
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
    drop_models(e);
    for (int i = 0; i < CANVASES; i++) {
        if (hd.canvases[i] != CANVAS_GAME) canvas_free(e, hd.canvases[i]);
        hd.canvases[i] = CANVAS_GAME;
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
    if (on && !hd.on)
        for (int i = 0; i < CANVASES; i++)
            hd.canvases[i] = canvas_create(e, WIDTH * SCALE / PART_OF[i], HEIGHT * SCALE / PART_OF[i]);
    if (!on && hd.on) release(e);
    hd.on = on;
    hd.frame++;
    if (!on) return;
    for (int i = 0; i < LEVELS; i++) hd.object_layers[i] = engine_layer(e, OBJECT_LAYERS[i]);
    for (int i = 0; i < PASSES; i++) hd.tile_layers[i] = engine_layer(e, TILE_LAYERS[i]);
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
    return level_of(&p) >= 0;
}
