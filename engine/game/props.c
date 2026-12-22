#include "props.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "relief.h"

#define TILE_TURNED 0x60000000  // upside down or on its side

enum { TILE = 8, COLUMNS = 156, ROWS = 100 };
enum { FLOOR = USE_FLOOR, WALL = USE_WALL, OVERHEAD = USE_ABOVE, ANY = USE_WALL | USE_ABOVE };

// Rectangles of the sheet, in tiles. What stands has its foot at the rectangle's lower edge.
static const struct Block {
    uint8_t left, top, width, height, shape;
    uint8_t rows;  // as in Prop. For what stands the empty pixels above that edge
    uint8_t where;
} BLOCKS[] = {
    // The village: hedges, then roofs and the walls below them
    {40, 76, 5, 5, SHAPE_TOP, 1, ANY},
    {40, 81, 5, 1, SHAPE_FRONT, 1, ANY},
    {0, 76, 14, 6, SHAPE_ROOF, 2, OVERHEAD},
    {0, 82, 7, 2, SHAPE_FRONT, 2, WALL},
    {18, 79, 7, 6, SHAPE_ROOF, 2, OVERHEAD},
    {0, 84, 7, 6, SHAPE_ROOF, 2, OVERHEAD},
    {0, 90, 7, 2, SHAPE_FRONT, 2, WALL},
    {7, 84, 4, 4, SHAPE_ROOF, 2, OVERHEAD},
    {7, 88, 4, 2, SHAPE_FRONT, 2, WALL},
    {11, 82, 3, 3, SHAPE_TOP, 2, OVERHEAD},
    {11, 85, 3, 2, SHAPE_FRONT, 2, WALL},
    {11, 87, 2, 2, SHAPE_FRONT, 2, WALL},
    {17, 89, 4, 3, SHAPE_TOP, 3, OVERHEAD},
    {17, 89, 4, 3, SHAPE_FRONT, 0, WALL},
    {15, 89, 2, 3, SHAPE_FRONT, 3, WALL},
    {15, 86, 2, 1, SHAPE_FRONT, 0, WALL},
    // Trees, flowers, fences, statues, graves and the gate
    {93, 76, 8, 10, SHAPE_STAND, 0, ANY},
    {34, 82, 8, 4, SHAPE_STAND, 0, ANY},
    {47, 76, 3, 4, SHAPE_STAND, 0, ANY},
    {45, 76, 2, 3, SHAPE_STAND, 0, ANY},
    {45, 79, 2, 3, SHAPE_STAND, 0, ANY},
    {18, 76, 7, 3, SHAPE_STAND, 0, ANY},
    {26, 82, 4, 2, SHAPE_STAND, 0, ANY},
    {26, 84, 4, 2, SHAPE_STAND, 0, ANY},
    {26, 86, 4, 3, SHAPE_STAND, 2, ANY},
    {27, 89, 3, 3, SHAPE_STAND, 0, ANY},
    {30, 86, 6, 7, SHAPE_STAND, 0, ANY},
    {36, 87, 4, 6, SHAPE_STAND, 0, ANY},
    {40, 86, 4, 7, SHAPE_STAND, 0, ANY},
    {46, 85, 4, 4, SHAPE_STAND, 0, ANY},
    {48, 89, 2, 2, SHAPE_STAND, 0, ANY},
    {48, 91, 2, 2, SHAPE_STAND, 0, ANY},
    // Counters
    {80, 80, 6, 2, SHAPE_TOP, 1, ANY},
    {80, 82, 5, 1, SHAPE_FRONT, 1, ANY},
    // Furniture
    {50, 76, 16, 4, SHAPE_STAND, 0, ANY},
    {66, 76, 14, 4, SHAPE_STAND, 2, ANY},
    {80, 76, 6, 3, SHAPE_STAND, 0, ANY},
    {50, 80, 8, 6, SHAPE_STAND, 0, ANY},
    {58, 80, 10, 5, SHAPE_STAND, 0, ANY},
    {68, 81, 12, 4, SHAPE_STAND, 0, ANY},
    {58, 85, 23, 5, SHAPE_STAND, 0, ANY},
    {81, 86, 4, 2, SHAPE_STAND, 0, ANY},
    {81, 88, 4, 2, SHAPE_STAND, 0, ANY},
    {58, 90, 28, 3, SHAPE_STAND, 0, ANY},
    {50, 86, 2, 2, SHAPE_STAND, 0, FLOOR},
    {50, 88, 2, 2, SHAPE_STAND, 0, FLOOR},
    // Prison bars, a fountain and machines
    {56, 0, 6, 4, SHAPE_STAND, 0, ANY},
    {28, 0, 12, 4, SHAPE_STAND, 0, ANY},
    // Statues, tables, rocks and cauldrons, four to a floor's own tiles. One of them is a hole.
    {116, 4, 16, 4, SHAPE_STAND, 0, ANY},
    {116, 10, 16, 4, SHAPE_STAND, 0, ANY},
    {116, 16, 16, 4, SHAPE_STAND, 0, ANY},
    {116, 22, 16, 4, SHAPE_STAND, 0, ANY},
    {116, 28, 8, 4, SHAPE_STAND, 0, ANY},
    {128, 28, 4, 4, SHAPE_STAND, 0, ANY},
    {116, 34, 16, 4, SHAPE_STAND, 0, ANY},
    {116, 40, 16, 4, SHAPE_STAND, 0, ANY},
    {116, 46, 16, 4, SHAPE_STAND, 0, ANY},
    {116, 52, 16, 4, SHAPE_STAND, 0, ANY},
    {116, 58, 16, 4, SHAPE_STAND, 0, ANY},
    {116, 64, 16, 4, SHAPE_STAND, 0, ANY},
    {116, 70, 16, 4, SHAPE_STAND, 0, ANY},
};

// Pillars have the same place in the tiles of every kind of floor: a top, its front and another top.
enum { KINDS = 12, KIND_ROWS = 6, PILLARS = 8 };

static Prop table[3][COLUMNS * ROWS];

static void fill_block(const struct Block *b) {
    for (int y = 0; y < b->height; y++) {
        const bool stands = b->shape == SHAPE_STAND, tall = stands || (b->shape == SHAPE_FRONT && b->rows);
        const Prop prop = {b->shape, (uint8_t)(tall ? b->height - y : b->rows), stands ? b->rows : 0};
        for (int x = 0; x < b->width; x++)
            for (int use = 0; use < 3; use++)
                if (b->where & 1 << use) table[use][(b->top + y) * COLUMNS + b->left + x] = prop;
    }
}

static void fill(void) {
    static bool filled;
    if (filled) return;
    filled = true;
    for (int i = 0; i < (int)(sizeof BLOCKS / sizeof *BLOCKS); i++) fill_block(&BLOCKS[i]);
    for (int kind = 0; kind < KINDS; kind++) {
        const uint8_t top = (uint8_t)(PILLARS + kind * KIND_ROWS);
        fill_block(&(struct Block){136, top, 2, 2, SHAPE_TOP, 2, OVERHEAD});
        fill_block(&(struct Block){140, top, 2, 2, SHAPE_TOP, 2, OVERHEAD});
        fill_block(&(struct Block){138, top, 2, 2, SHAPE_FRONT, 2, FLOOR});
    }
}

Prop prop_of(uint32_t data, Use use) {
    const uint32_t tile = data & TILE_INDEX;
    fill();
    if (tile >= COLUMNS * ROWS || (data & TILE_TURNED)) return (Prop){SHAPE_NONE, 0, 0};
    return table[use == USE_FLOOR ? 0 : use == USE_WALL ? 1 : 2][tile];
}

// ---- Geometry

#define ROOF_RISE 11.0  // from a roof's edge to its ridge
#define INSET 0.13      // keeps the pixels beside a picture out of it, which the shader blends that far
enum { EDGE = 3, TALLEST = 16 };  // tiles

// Faces of one row are drawn in this order.
enum { TURN_SIDE, TURN_FRONT, TURN_TOP, TURN_OVERHEAD, TURN_ROOF };

typedef struct Face {
    int group, row, turn;
    Corner corners[6];
} Face;

typedef struct Build {
    const Props *props;
    Face *faces;
    int count, room;
    double mirror;  // copies are turned around this edge of the room
    bool copy, failed;
} Build;

static const PropCell *cell_at(const Props *p, int plane, int tx, int ty) {
    static const PropCell none;
    if (tx < 0 || ty < 0 || tx >= p->w || ty >= p->h) return &none;
    return &p->cells[(plane * p->h + ty) * p->w + tx];
}

static bool is_top(const PropCell *c) { return c->shape == SHAPE_TOP || c->shape == SHAPE_ROOF; }

// The rows of a top in one column.
static void find_top(const Props *p, int plane, int tx, int ty, int *first, int *last) {
    const int rows = cell_at(p, plane, tx, ty)->rows;
    *first = *last = ty;
    while (is_top(cell_at(p, plane, tx, *first - 1)) && cell_at(p, plane, tx, *first - 1)->rows == rows) --*first;
    while (is_top(cell_at(p, plane, tx, *last + 1)) && cell_at(p, plane, tx, *last + 1)->rows == rows) ++*last;
}

// The row below everything that carries this tile.
static int foot_of(const Props *p, int plane, int tx, int ty) {
    const PropCell *c = cell_at(p, plane, tx, ty);
    if (is_top(c)) return ty + 1 + c->rows;
    while (!c->rows && cell_at(p, plane, tx, ty + 1)->shape == SHAPE_FRONT) c = cell_at(p, plane, tx, ++ty);
    return ty + (c->rows ? c->rows : 1);
}

static bool on_lower(const Props *p, int plane, int tx, int foot) {
    if (plane != PLANE_ABOVE) return plane == PLANE_LOWER;
    return !cell_at(p, PLANE_LOWER, tx, foot > p->h ? p->h - 1 : foot - 1)->cover;
}

typedef struct Area {
    double left, top, right, bottom;
} Area;

// Whether the tile beside this one shows more of the same picture.
static bool goes_on(const Props *p, int plane, int tx, int ty, int dx, int dy) {
    const PropCell *c = cell_at(p, plane, tx, ty), *next = cell_at(p, plane, tx + dx, ty + dy);
    if (next->shape != c->shape) return false;
    return is_top(c) ? next->rows == c->rows : foot_of(p, plane, tx + dx, ty + dy) == foot_of(p, plane, tx, ty);
}

// What a tile shows of the flat room.
static Area area_of(const Props *p, int plane, int tx, int ty) {
    const double x = p->x + tx * TILE, y = p->y + ty * TILE;
    return (Area){x + (goes_on(p, plane, tx, ty, -1, 0) ? 0 : INSET), y + (goes_on(p, plane, tx, ty, 0, -1) ? 0 : INSET),
                  x + TILE - (goes_on(p, plane, tx, ty, 1, 0) ? 0 : INSET), y + TILE - (goes_on(p, plane, tx, ty, 0, 1) ? 0 : INSET)};
}

static void add_face(Build *b, int group, int row, int turn, const Corner quad[4]) {
    if (b->count == b->room) {
        const int room = b->room ? b->room * 2 : 512;
        Face *faces = realloc(b->faces, (size_t)room * sizeof *faces);
        if (!faces) {
            b->failed = true;
            return;
        }
        b->faces = faces;
        b->room = room;
    }
    // Slopes meet along the diagonal that joins the higher corners.
    static const int split[2][6] = {{0, 1, 2, 2, 1, 3}, {0, 1, 3, 0, 3, 2}};
    const int *order = split[quad[0].z + quad[3].z > quad[1].z + quad[2].z];
    Face *f = &b->faces[b->count++];
    f->group = group, f->row = row, f->turn = turn;
    for (int i = 0; i < 6; i++) {
        f->corners[i] = quad[order[i]];
        if (b->copy) f->corners[i].x = (float)(b->mirror * 2) - f->corners[i].x;
    }
}

static Corner corner(double x, double y, double z, double light, bool overhead, int height, double u, double v) {
    return (Corner){(float)x, (float)y, (float)z, (uint8_t)(light * 255), overhead ? 255 : 0, (uint8_t)height, 255,
                    (float)u, (float)v};
}

// Tiles from a corner to the edge of its roof, going one way.
static int to_edge(const Props *p, int cx, int cy, int dx, int dy) {
    for (int steps = 0;; steps++, cx += dx, cy += dy)
        for (int i = 0; i < 4; i++)
            if (cell_at(p, PLANE_ABOVE, cx - i % 2, cy - i / 2)->shape != SHAPE_ROOF) return steps;
}

// Roofs climb from all sides, slowest from the front where their pictures show the slope.
static double roof_rise(const Props *p, int cx, int cy) {
    const double left = to_edge(p, cx, cy, -1, 0) / 2.0, right = to_edge(p, cx, cy, 1, 0) / 2.0;
    const double back = to_edge(p, cx, cy, 0, -1), front = to_edge(p, cx, cy, 0, 1) / 3.0;
    double part = left < right ? left : right;
    if (back < part) part = back;
    if (front < part) part = front;
    return part < 1 ? part * ROOF_RISE : ROOF_RISE;
}

static void add_stand(Build *b, int plane, int tx, int ty, int foot, int group, double base) {
    const Props *p = b->props;
    const bool above = plane == PLANE_ABOVE;
    const int gap = cell_at(p, plane, tx, ty)->gap;
    const double x = p->x + tx * TILE, y = p->y + foot * TILE - gap;
    const Area a = area_of(p, plane, tx, ty);
    const int turn = above ? TURN_OVERHEAD : TURN_FRONT;
    for (int row = ty; row <= ty + 1 && row < foot; row++) {
        // What the room's edge cuts off goes on a little, mirrored.
        const bool beyond = row > ty;
        if (beyond && row < p->h) break;
        const int high = (foot - row) * TILE - gap, low = high > TILE ? high - TILE : 0;
        const double top = beyond ? a.bottom : a.top, end = beyond ? a.top : a.bottom;
        const double bottom = top + (end - top) * (high - low) / TILE, light = low > 0 ? 1 : 0.84;
        add_face(b, group, foot, turn, (Corner[4]){corner(x, y, base, 1, above, high, a.left, top),
                                                   corner(x + TILE, y, base, 1, above, high, a.right, top),
                                                   corner(x, y, base, light, above, low, a.left, bottom),
                                                   corner(x + TILE, y, base, light, above, low, a.right, bottom)});
    }
}

static void add_front(Build *b, int plane, int tx, int ty, int foot, int group, double base) {
    const Props *p = b->props;
    const bool above = plane == PLANE_ABOVE;
    const double x = p->x + tx * TILE, y = p->y + foot * TILE;
    const Area a = area_of(p, plane, tx, ty);
    // Someone in a doorway stands before the wall and under the roof.
    int row = foot, highest = ty, first, last;
    while (cell_at(p, plane, tx, highest - 1)->shape == SHAPE_FRONT) highest--;
    const bool under = is_top(cell_at(p, PLANE_ABOVE, tx, highest - 1)), eaves = under && highest == ty;
    if (under && !above) {
        find_top(p, PLANE_ABOVE, tx, highest - 1, &first, &last);
        row = first + cell_at(p, PLANE_ABOVE, tx, first)->rows;
    }
    const double high = base + (foot - ty) * TILE * PROP_RISE, low = high - TILE * PROP_RISE;
    const double top = eaves ? 0.75 : 1, bottom = foot > ty + 1 ? 1 : 0.84;
    add_face(b, group, row, TURN_FRONT, (Corner[4]){corner(x, y, high, top, above, 0, a.left, a.top),
                                                    corner(x + TILE, y, high, top, above, 0, a.right, a.top),
                                                    corner(x, y, low, bottom, above, 0, a.left, a.bottom),
                                                    corner(x + TILE, y, low, bottom, above, 0, a.right, a.bottom)});
}

static void add_top(Build *b, int plane, int tx, int ty, int group, double base) {
    const Props *p = b->props;
    const PropCell *c = cell_at(p, plane, tx, ty);
    const bool above = plane == PLANE_ABOVE;
    int first, last;
    find_top(p, plane, tx, ty, &first, &last);
    const double x = p->x + tx * TILE, v = p->y + ty * TILE, y = v + c->rows * TILE, z = base + c->rows * TILE * PROP_RISE;
    // Low tops go by their own row. A roof covers whoever is anywhere inside or behind the house.
    const int row = (above ? last : ty) + 1 + c->rows, behind = above ? first + c->rows : row;

    // The wall below continues around both corners.
    int plane_of_front = plane;
    if (cell_at(p, plane, tx, last + 1)->shape != SHAPE_FRONT) plane_of_front = group == GROUP_UPPER ? PLANE_UPPER : PLANE_LOWER;
    const bool walled = cell_at(p, plane_of_front, tx, last + 1)->shape == SHAPE_FRONT;
    const bool from = walled ? plane_of_front == PLANE_ABOVE : above;
    const double wall = walled ? p->y + (last + 1) * TILE + 0.5 : v + 4, end = walled ? wall + c->rows * TILE - 1 : wall;
    for (int side = 0; side < 2; side++) {
        const PropCell *beside = cell_at(p, plane, tx + (side ? 1 : -1), ty);
        if (is_top(beside) && beside->rows >= c->rows) continue;
        const double edge = x + side * TILE, u = side ? edge - 2 : edge + 2;
        add_face(b, group, behind, TURN_SIDE, (Corner[4]){corner(edge, y, z, 0.55, from, 0, u, wall),
                                                          corner(edge, y + TILE, z, 0.55, from, 0, u, wall),
                                                          corner(edge, y, base, 0.45, from, 0, u, end),
                                                          corner(edge, y + TILE, base, 0.45, from, 0, u, end)});
    }

    Corner quad[4];
    const Area a = area_of(p, plane, tx, ty);
    for (int i = 0; i < 4; i++) {
        const int right = i % 2, down = i / 2;
        const double rise = c->shape == SHAPE_ROOF ? roof_rise(p, tx + right, ty + down) : 0;
        quad[i] = corner(x + right * TILE, y + down * TILE, z + rise, 1, above, 0, right ? a.right : a.left,
                         down ? a.bottom : a.top);
    }
    add_face(b, group, row, above ? TURN_ROOF : TURN_TOP, quad);
}

static void add_tile(Build *b, int plane, int tx, int ty) {
    const Props *p = b->props;
    const PropCell *c = cell_at(p, plane, tx, ty);
    if (!c->shape) return;
    const int foot = foot_of(p, plane, tx, ty);
    const bool low = on_lower(p, plane, tx, foot);
    const int group = !low ? GROUP_UPPER : c->cover ? GROUP_OVER : GROUP_LOWER;
    const double base = low ? RELIEF_LOW : 0;
    if (c->shape == SHAPE_STAND) add_stand(b, plane, tx, ty, foot, group, base);
    else if (c->shape == SHAPE_FRONT) add_front(b, plane, tx, ty, foot, group, base);
    else add_top(b, plane, tx, ty, group, base);
}

static int compare_faces(const void *one, const void *two) {
    const Face *a = one, *b = two;
    if (a->group != b->group) return a->group - b->group;
    if (a->row != b->row) return a->row - b->row;
    if (a->turn != b->turn) return a->turn - b->turn;
    // Faces of one kind do not overlap, except where a copy at the room's edge meets the room.
    if (a->corners[0].y != b->corners[0].y) return a->corners[0].y < b->corners[0].y ? -1 : 1;
    return a->corners[0].x < b->corners[0].x ? -1 : a->corners[0].x > b->corners[0].x;
}

static bool finish(Props *p, Face *faces, int count) {
    p->rows = p->h + TALLEST;
    p->starts[0] = calloc((size_t)(GROUPS * p->rows + 1), sizeof **p->starts);
    p->corners = malloc((size_t)(count > 0 ? count : 1) * 6 * sizeof *p->corners);
    if (!p->starts[0] || !p->corners) return false;
    for (int g = 1; g <= GROUPS; g++) p->starts[g] = p->starts[0] + g * p->rows;
    if (count > 1) qsort(faces, (size_t)count, sizeof *faces, compare_faces);
    int slot = 0;
    for (int i = 0; i < count; i++) {
        const int row = faces[i].row < p->rows ? faces[i].row : p->rows - 1;
        while (slot < faces[i].group * p->rows + row) p->starts[0][++slot] = p->corner_count;
        memcpy(p->corners + p->corner_count, faces[i].corners, sizeof faces[i].corners);
        p->corner_count += 6;
    }
    while (slot < GROUPS * p->rows) p->starts[0][++slot] = p->corner_count;
    return true;
}

Props *props_build(const PropCell *cells, int w, int h, double x, double y) {
    const size_t size = (size_t)(w * h * PLANES) * sizeof *cells;
    Props *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->w = w, p->h = h, p->x = x, p->y = y;
    p->cells = malloc(size);
    Build b = {.props = p};
    if (p->cells) {
        memcpy(p->cells, cells, size);
        for (int plane = 0; plane < PLANES; plane++)
            for (int ty = 0; ty < h; ty++)
                for (int tx = 0; tx < w; tx++) {
                    b.copy = false;
                    add_tile(&b, plane, tx, ty);
                    // The tilted camera sees a little past both sides of the room.
                    if (tx >= EDGE && tx < w - EDGE) continue;
                    b.copy = true;
                    b.mirror = tx < EDGE ? x : x + w * TILE;
                    add_tile(&b, plane, tx, ty);
                }
    }
    const bool done = p->cells && !b.failed && finish(p, b.faces, b.count);
    free(b.faces);
    if (done) return p;
    props_free(p);
    return NULL;
}

void props_free(Props *p) {
    if (!p) return;
    free(p->cells);
    free(p->corners);
    free(p->starts[0]);
    free(p);
}

void props_between(const Props *p, int group, double from, double to, int *first, int *count) {
    const double row = ceil((from - p->y) / TILE), end = ceil((to - p->y) / TILE);
    const int start = row < 0 ? 0 : row > p->rows ? p->rows : (int)row;
    const int stop = end < start ? start : end > p->rows ? p->rows : (int)end;
    *first = p->starts[group][start];
    *count = p->starts[group][stop] - *first;
}

bool props_spot(const Props *p, double x, double y, bool lower, Spot *spot) {
    const int tx = (int)((x - p->x) / TILE), ty = (int)((y - p->y) / TILE);
    if (x < p->x || y < p->y || tx >= p->w || ty >= p->h) return false;
    const PropCell *c = NULL;
    int plane = lower ? PLANE_LOWER : PLANE_UPPER;
    if (!(c = cell_at(p, plane, tx, ty))->shape && !lower && !c->cover) c = cell_at(p, plane = PLANE_LOWER, tx, ty);
    if (!c->shape) return false;
    const int foot = foot_of(p, plane, tx, ty);
    const double base = plane == PLANE_LOWER ? RELIEF_LOW : 0;
    if (!is_top(c)) {
        const double end = p->y + foot * TILE - c->gap;
        *spot = (Spot){end, base, end, end};
        return true;
    }
    int first, last;
    find_top(p, plane, tx, ty, &first, &last);
    *spot = (Spot){y + c->rows * TILE, base + c->rows * TILE * PROP_RISE, y, p->y + (last + 1 + c->rows) * TILE};
    return true;
}
