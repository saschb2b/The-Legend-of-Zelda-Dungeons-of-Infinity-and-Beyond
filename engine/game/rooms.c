#include "rooms.h"

#include <stdlib.h>
#include <string.h>

#define COUNT(list) ((int)(sizeof(list) / sizeof *(list)))
enum { TILE = 8, ROOMS = 4 };

// The game's own names for what this reads.
#define NAMES(DO)                                                                                              \
    DO(CurrentRoomIndex) DO(TransitionRoomIndex) DO(Level) DO(Index) DO(Rooms) DO(x) DO(y) DO(TileX) DO(TileY) \
    DO(TileW) DO(TileH) DO(Template) DO(Stairs) DO(height) DO(gid) DO(W)
static struct {
#define FIELD(text) int text;
    NAMES(FIELD)
#undef FIELD
} name;

// The tile maps that shape a room. Those that may hold props come first, by their plane.
enum { FLOOR_LOWER, WALLS_LOWER, DECOR_LOWER, GROUND, STEPS, STEPS_DECOR, WALLS, DECOR, HIGHER, HIGHEST, CEILING, MAPS };
static const struct {
    const char *map, *layer;
    int plane;
    Use use;
} MAP[MAPS] = {
    {"TMID_Floor_Lower", "Tiles_Floor_Lower", PLANE_LOWER, USE_FLOOR},
    {"TMID_Walls_Lower", "Tiles_Walls_Lower", PLANE_LOWER, USE_WALL},
    {"TMID_Decor_Lower", "Tiles_Decor_Lower", PLANE_LOWER, USE_WALL},
    {"TMID_Floor_Upper", "Tiles_Floor_Upper", PLANE_UPPER, USE_FLOOR},
    {"TMID_StairMonuments", "Tiles_StairMonuments", PLANE_UPPER, USE_WALL},
    {"TMID_StairMonumentsDecor", "Tiles_StairMonumentsDecor", PLANE_UPPER, USE_WALL},
    {"TMID_Walls_Upper", "Tiles_Walls_Upper", PLANE_UPPER, USE_WALL},
    {"TMID_Decor_Upper", "Tiles_Decor_Upper", PLANE_UPPER, USE_WALL},
    {"TMID_Tiles_Higher", "Tiles_Higher", PLANE_ABOVE, USE_ABOVE},
    {"TMID_Tiles_Highest", "Tiles_Highest", PLANE_ABOVE, USE_ABOVE},
    {"TMID_Tiles_Ceiling", NULL, 0, USE_ABOVE},
};

static struct {
    int maps[MAPS], layers[PROP_LAYERS], waterfall;
    Room rooms[ROOMS];
    int count;
    uint32_t changes;  // of all maps when the rooms were last compared with them
} now;

typedef struct Place {
    double x, y;
    int tile_x, tile_y, tile_w, tile_h;
    const Val *stairs;
} Place;

static int whole(const Val *v, int otherwise) { return (int)val_number(v, otherwise); }
static int limit(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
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

static uint32_t find_maps(Engine *e, Tiles maps[MAPS]) {
    uint32_t changes = 0;
    for (int i = 0; i < MAPS; i++) {
        engine_tiles(e, whole(engine_global(e, now.maps[i]), -1), &maps[i]);
        changes += maps[i].changes;
    }
    return changes;
}

static uint32_t tile(const Tiles *map, int x, int y) {
    return x < 0 || y < 0 || x >= map->columns || y >= map->rows ? 0 : map->data[y * map->columns + x];
}

// The wall layers also hold props, stairs and rails, which are not part of the walls.
static bool is_wall(uint32_t data) {
    const int column = (data & TILE_INDEX) % 156, row = (data & TILE_INDEX) / 156;
    if (!data || row < 4) return false;
    if (row < 76) return column < 34;
    return column >= 101 || (row >= 94 && column >= 84);
}

// The way through a door. A secret one that opens takes the wall behind it away.
static bool is_doorway(uint32_t data) {
    const int column = (data & TILE_INDEX) % 156, row = (data & TILE_INDEX) / 156;
    return row < 4 ? column >= 70 && column < 74 : row < 76 && column >= 106 && column < 110 && (row - 4) % 6 < 4;
}

// The game cuts two rows out of the ceiling above a waterfall. The wall still goes on behind the water.
enum { FALLS = 4 };
typedef struct Fall {
    double x, y, width;
} Fall;

static int find_falls(Engine *e, Fall falls[FALLS]) {
    Thing *const *things;
    const int count = engine_things(e, &things);
    int found = 0;
    for (int i = 0; i < count && found < FALLS; i++) {
        Pose p;
        thing_pose(e, things[i], &p);
        if (p.object != now.waterfall) continue;
        falls[found++] = (Fall){p.x, p.y, val_number(thing_value(things[i], name.W), 0)};
    }
    return found;
}

static size_t relief_size(const Place *p) {
    return (size_t)(p->tile_w + RELIEF_RIM * 2) * (size_t)(p->tile_h + RELIEF_RIM * 2);
}
static size_t prop_size(const Place *p) { return (size_t)(p->tile_w * p->tile_h * PLANES) * sizeof(PropCell); }

// What each tile of a room is: first for the relief, with its rim, then the three planes of props.
static uint8_t *read_cells(Engine *e, const Place *p) {
    uint8_t *cells = calloc(1, relief_size(p) + prop_size(p));
    if (!cells) return NULL;
    Tiles maps[MAPS];
    find_maps(e, maps);
    PropCell *props = (PropCell *)(void *)(cells + relief_size(p));
    for (int ty = 0; ty < p->tile_h; ty++)
        for (int tx = 0; tx < p->tile_w; tx++) {
            const bool cover = tile(&maps[GROUND], p->tile_x + tx, p->tile_y + ty) ||
                               tile(&maps[WALLS], p->tile_x + tx, p->tile_y + ty) ||
                               tile(&maps[CEILING], p->tile_x + tx, p->tile_y + ty);
            for (int plane = 0; plane < PLANES; plane++) props[(plane * p->tile_h + ty) * p->tile_w + tx].cover = cover;
            for (int i = 0; i < PROP_LAYERS; i++) {
                PropCell *c = &props[(MAP[i].plane * p->tile_h + ty) * p->tile_w + tx];
                if (c->shape || (cover && MAP[i].plane == PLANE_LOWER)) continue;
                const Prop prop = prop_of(tile(&maps[i], p->tile_x + tx, p->tile_y + ty), MAP[i].use);
                c->shape = prop.shape, c->rows = prop.rows, c->gap = prop.gap, c->first = (uint8_t)i;
            }
        }
    const int w = p->tile_w + RELIEF_RIM * 2, h = p->tile_h + RELIEF_RIM * 2;
    Fall falls[FALLS];
    const int fall_count = find_falls(e, falls);
    for (int ty = 0; ty < h; ty++)
        for (int tx = 0; tx < w; tx++) {
            const int rx = limit(tx - RELIEF_RIM, 0, p->tile_w - 1), ry = limit(ty - RELIEF_RIM, 0, p->tile_h - 1);
            const int x = p->tile_x + rx, y = p->tile_y + ry;
            const PropCell *above = &props[(PLANE_ABOVE * p->tile_h + ry) * p->tile_w + rx];
            const bool roof = tile(&maps[CEILING], x, y) != 0;
            bool water = false;
            for (int i = 0; i < fall_count; i++) {
                const double fx = p->x + rx * TILE - falls[i].x, fy = p->y + ry * TILE - falls[i].y;
                water = water || (fx >= 0 && fx < falls[i].width && fy >= 0 && fy < 2 * TILE);
            }
            uint8_t c = 0;
            if (roof) c |= CELL_ROOF;
            if (roof || water || is_wall(tile(&maps[WALLS], x, y))) c |= CELL_WALL;
            if (roof || (!above->shape && (tile(&maps[HIGHEST], x, y) || tile(&maps[HIGHER], x, y)))) c |= CELL_ABOVE;
            if (above->cover) c |= CELL_COVER;
            if ((c & CELL_WALL) || is_wall(tile(&maps[WALLS_LOWER], x, y)) || is_doorway(tile(&maps[DECOR_LOWER], x, y)))
                c |= CELL_UNDER;
            if (rx == tx - RELIEF_RIM && ry == ty - RELIEF_RIM) c |= CELL_INNER;
            cells[ty * w + tx] = c;
        }
    return cells;
}

static void drop(Engine *e, int index) {
    Room *r = &now.rooms[index];
    mesh_free(e, r->relief_mesh);
    mesh_free(e, r->prop_mesh);
    relief_free(r->relief);
    props_free(r->props);
    free(r->cells);
    now.count--;
    memmove(r, r + 1, (size_t)(now.count - index) * sizeof *r);
}

static bool make(Engine *e, int index, int floor, Room *r) {
    Place place;
    Stairs stairs[16];
    int stair_count = 0;
    if (!find_place(e, index, &place)) return false;
    for (int i = 0; i < val_count(place.stairs) && stair_count < COUNT(stairs); i++) {
        const Val *s = val_item(place.stairs, i);
        stairs[stair_count++] = (Stairs){whole(val_member(s, name.x), 0), whole(val_member(s, name.y), 0),
                                         whole(val_member(s, name.height), 0), whole(val_member(s, name.gid), 0) == 8};
    }
    *r = (Room){.index = index, .floor = floor, .left = place.x, .top = place.y,
                .right = place.x + place.tile_w * TILE, .bottom = place.y + place.tile_h * TILE,
                .tile_x = place.tile_x, .tile_y = place.tile_y};
    r->cells = read_cells(e, &place);
    if (!r->cells) return false;
    r->relief = relief_build(r->cells, place.tile_w + RELIEF_RIM * 2, place.tile_h + RELIEF_RIM * 2,
                             place.x - RELIEF_RIM * TILE, place.y - RELIEF_RIM * TILE, stairs, stair_count);
    r->props = props_build((const PropCell *)(const void *)(r->cells + relief_size(&place)), place.tile_w, place.tile_h,
                           place.x, place.y);
    if (!r->relief || !r->props) {
        relief_free(r->relief);
        props_free(r->props);
        free(r->cells);
        return false;
    }
    r->relief_mesh = mesh_create(e, r->relief->corners, r->relief->corner_count);
    r->prop_mesh = mesh_create(e, r->props->corners, r->props->corner_count);
    // The graphics chip has them now.
    free(r->relief->corners);
    free(r->props->corners);
    r->relief->corners = r->props->corners = NULL;
    return true;
}

static const Room *find(Engine *e, int index) {
    const int floor = current_floor(e);
    for (int i = 0; i < now.count; i++)
        if (now.rooms[i].index == index && now.rooms[i].floor == floor) return &now.rooms[i];
    return NULL;
}

static void want(Engine *e, int index) {
    if (index < 0 || find(e, index)) return;
    // Keep only the current room and the one being entered.
    const int floor = current_floor(e);
    const int here = whole(engine_global(e, name.CurrentRoomIndex), -1);
    const int next = whole(engine_global(e, name.TransitionRoomIndex), -1);
    for (int i = now.count - 1; i >= 0; i--)
        if (now.rooms[i].floor != floor || (now.rooms[i].index != here && now.rooms[i].index != next)) drop(e, i);
    if (now.count == ROOMS) drop(e, 0);
    if (make(e, index, floor, &now.rooms[now.count])) now.count++;
}

void rooms_open(Engine *e) {
    memset(&now, 0, sizeof now);
#define FIND(text) name.text = engine_name(e, #text);
    NAMES(FIND)
#undef FIND
    for (int i = 0; i < MAPS; i++) now.maps[i] = engine_name(e, MAP[i].map);
    now.waterfall = engine_object(e, "oWaterfall");
}

void rooms_close(Engine *e) {
    while (now.count > 0) drop(e, now.count - 1);
}

void rooms_update(Engine *e) {
    Tiles maps[MAPS];
    const uint32_t changes = find_maps(e, maps);
    const bool changed = changes != now.changes;
    now.changes = changes;
    for (int i = 0; i < PROP_LAYERS; i++) now.layers[i] = engine_layer(e, MAP[i].layer);
    // Rebuild only the rooms whose shape is different.
    const int floor = current_floor(e);
    for (int i = now.count - 1; i >= 0; i--) {
        const Room *r = &now.rooms[i];
        Place p;
        bool same = r->floor == floor && find_place(e, r->index, &p) && p.x == r->left && p.y == r->top &&
                    p.tile_x == r->tile_x && p.tile_y == r->tile_y && p.x + p.tile_w * TILE == r->right &&
                    p.y + p.tile_h * TILE == r->bottom;
        if (same && changed) {
            uint8_t *cells = read_cells(e, &p);
            same = cells && !memcmp(cells, r->cells, relief_size(&p) + prop_size(&p));
            free(cells);
        }
        if (!same) drop(e, i);
    }
    want(e, whole(engine_global(e, name.CurrentRoomIndex), -1));
    want(e, whole(engine_global(e, name.TransitionRoomIndex), -1));
}

int rooms_list(const Room **rooms) {
    *rooms = now.rooms;
    return now.count;
}

const Room *rooms_current(Engine *e) { return find(e, whole(engine_global(e, name.CurrentRoomIndex), -1)); }

static const Room *room_at(double x, double y) {
    for (int i = 0; i < now.count; i++) {
        const Room *r = &now.rooms[i];
        if (x >= r->left && y >= r->top && x < r->right && y < r->bottom) return r;
    }
    return NULL;
}

double rooms_height(double x, double y, bool lower) {
    const Room *r = room_at(x, y);
    return r ? relief_height(r->relief, x, y, lower) : lower ? RELIEF_LOW : 0;
}

bool rooms_spot(double x, double y, bool lower, Spot *spot) {
    const Room *r = room_at(x, y);
    return r && props_spot(r->props, x, y, lower, spot);
}

int rooms_layer(int number) { return now.layers[number]; }

bool rooms_prop_tile(int number, int x, int y) {
    for (int i = 0; i < now.count; i++) {
        const Room *r = &now.rooms[i];
        const Props *p = r->props;
        const int tx = x - r->tile_x, ty = y - r->tile_y;
        if (tx < 0 || ty < 0 || tx >= p->w || ty >= p->h) continue;
        const PropCell *c = &p->cells[(MAP[number].plane * p->h + ty) * p->w + tx];
        if (c->shape) return number >= c->first;
    }
    return false;
}

uint32_t rooms_bare_tile(Engine *e, int number, int x, int y) {
    Tiles map;
    if (MAP[number].use != USE_FLOOR || !engine_tiles(e, whole(engine_global(e, now.maps[number]), -1), &map)) return 0;
    // Two tiles at a time keep to the floor's pattern. The nearer side comes first.
    const int near = prop_of(tile(&map, x - 1, y), USE_FLOOR).shape ? 1 : -1;
    for (int far = 2; far <= 8; far += 2)
        for (int side = near; side == near || side == -near; side -= near * 2) {
            const uint32_t beside = tile(&map, x + side * far, y);
            if (beside && !prop_of(beside, USE_FLOOR).shape) return beside;
        }
    return 0;
}
