#include "relief.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PART_ROWS 16
#define TILE 8

static double least(double a, double b) { return a < b ? a : b; }
static double most(double a, double b) { return a > b ? a : b; }
static double within(double v, double low, double high) { return least(most(v, low), high); }
static int whole(double v) { return (int)nearbyint(v); }  // halves to even, like the game

static double *numbers(int count, double value) {
    double *z = malloc((size_t)count * sizeof *z);
    for (int i = 0; z && i < count; i++) z[i] = value;
    return z;
}

// Is any corner around (tx, ty) at this height?
static bool beside(const double *z, int tx, int ty, int w, int h, double value) {
    const int v = ty * (w + 1) + tx;
    const int up = ty > 0 ? v - w - 1 : v, down = ty < h ? v + w + 1 : v;
    const int left = tx > 0 ? -1 : 0, right = tx < w ? 1 : 0;
    return z[v + left] == value || z[v + right] == value || z[up] == value || z[down] == value ||
           z[up + left] == value || z[up + right] == value || z[down + left] == value || z[down + right] == value;
}

static void corners_of(double *z, int tx, int ty, int w, double value) {
    const int v = ty * (w + 1) + tx;
    z[v] = z[v + 1] = z[v + w + 1] = z[v + w + 2] = value;
}

// Distance to the nearest open floor becomes height: walls lean out from the floor to the ceiling.
static double *raise(const uint8_t *cells, int solid, int w, int h) {
    const int count = (w + 1) * (h + 1);
    double *z = numbers(count, 3);
    if (!z) return NULL;
    for (int ty = 0; ty < h; ty++)
        for (int tx = 0; tx < w; tx++)
            if (!(cells[ty * w + tx] & solid)) corners_of(z, tx, ty, w, 0);
    for (int step = 0; step < 2; step++)
        for (int ty = 0; ty <= h; ty++)
            for (int tx = 0; tx <= w; tx++) {
                double *at = &z[ty * (w + 1) + tx];
                if (*at == 3 && beside(z, tx, ty, w, h, step)) *at = step + 1;
            }
    // Narrow pieces would only grow a small bump.
    for (int ty = 0; ty <= h; ty++)
        for (int tx = 0; tx <= w; tx++) {
            double *at = &z[ty * (w + 1) + tx];
            if (*at == 1 && !beside(z, tx, ty, w, h, 2) && !beside(z, tx, ty, w, h, 3)) *at = 0;
        }
    for (int i = 0; i < count; i++) z[i] /= 3;
    return z;
}

// The lower floor rises to the upper one below every edge and along the stairs, so no gap opens between them.
static double *sink(const Relief *m, const uint8_t *cells) {
    const int w = m->w, h = m->h;
    double *z = raise(cells, CELL_UNDER, w, h);
    if (!z) return NULL;
    for (int ty = 0; ty < h; ty++)
        for (int tx = 0; tx < w; tx++)
            if (cells[ty * w + tx] & CELL_COVER) corners_of(z, tx, ty, w, 1);
    for (int i = 0; i < m->stair_count; i++) {
        const Stairs *s = &m->stairs[i];
        const int left = RELIEF_RIM + s->x / TILE, top = RELIEF_RIM + s->y / TILE, steps = s->height / TILE;
        if (steps < 1 || left < 0 || top < 0 || left + 4 > w || top + steps > h) continue;
        for (int ty = 0; ty <= steps; ty++) {
            const double rise = s->north ? 1 - (double)ty / steps : (double)ty / steps;
            for (int tx = 0; tx <= 4; tx++) z[(top + ty) * (w + 1) + left + tx] = rise;
        }
    }
    for (int i = 0; i < (w + 1) * (h + 1); i++) z[i] = RELIEF_LOW * (1 - z[i]);
    return z;
}

// The camera looks over the walls south of a floor from behind. They stay low so that their doors,
// cracks and lights remain visible, and the walls beside them slope down to meet them.
static bool cut_away(double *z, const uint8_t *cells, int w, int h) {
    const int stride = w + 1;
    double *part = numbers(stride * (h + 1), 1);
    if (!part) return false;
    for (int tx = 0; tx < w; tx++) {
        int behind = 0;
        for (int ty = 1; ty < h; ty++) {
            if (!(cells[ty * w + tx] & CELL_WALL)) {
                behind = 4;
            } else if (behind > 0) {
                behind--;
                part[ty * stride + tx] = part[ty * stride + tx + 1] = 0.35;
            }
        }
    }
    // Two sweeps spread a gentle slope away from the low walls.
    for (int ty = 0; ty <= h; ty++)
        for (int tx = 0; tx <= w; tx++) {
            double *at = &part[ty * stride + tx];
            if (tx > 0) *at = least(*at, at[-1] + 0.13);
            if (ty > 0) *at = least(*at, at[-stride] + 0.13);
        }
    for (int ty = h; ty >= 0; ty--)
        for (int tx = w; tx >= 0; tx--) {
            double *at = &part[ty * stride + tx];
            if (tx < w) *at = least(*at, at[1] + 0.13);
            if (ty < h) *at = least(*at, at[stride] + 0.13);
            z[ty * stride + tx] *= *at;
        }
    free(part);
    return true;
}

// Trees have no straight edges: round their slopes off.
static double *soften(double *z, int w, int h) {
    const int stride = w + 1;
    for (int turn = 0; turn < 2; turn++) {
        double *soft = numbers(stride * (h + 1), 0);
        if (!soft) return z;
        for (int ty = 0; ty <= h; ty++)
            for (int tx = 0; tx <= w; tx++) {
                const double *at = &z[ty * stride + tx];
                const int left = tx > 0 ? -1 : 0, right = tx < w ? 1 : 0;
                const int up = ty > 0 ? -stride : 0, down = ty < h ? stride : 0;
                soft[ty * stride + tx] = (at[0] * 4 + (at[left] + at[right] + at[up] + at[down]) * 2 + at[left + up] +
                                          at[right + up] + at[left + down] + at[right + down]) / 16;
            }
        free(z);
        z = soft;
    }
    return z;
}

// A doorway is painted on the wall around it, so it rises with that wall.
static int open_tiles(const uint8_t *cells, int c, int step, int before, int after) {
    int a = 0, b = 0;
    while (a < 7 && a < before && !(cells[c - a * step] & CELL_WALL)) a++;
    while (b < 7 && b < after && !(cells[c + b * step] & CELL_WALL)) b++;
    return a + b;
}

static void close_doorways(uint8_t *cells, const uint8_t *before, int w, int h) {
    const int band = RELIEF_RIM + 5;
    for (int ty = 0; ty < h; ty++)
        for (int tx = 0; tx < w; tx++) {
            const int c = ty * w + tx;
            if (before[c] & CELL_WALL) continue;
            const bool ends = ty < band || ty >= h - band, sides = tx < band || tx >= w - band;
            if ((ends && open_tiles(before, c, 1, tx, w - 1 - tx) <= 7) ||
                (sides && open_tiles(before, c, w, ty, h - 1 - ty) <= 7))
                cells[c] |= CELL_WALL;
        }
}

typedef struct Mesh {
    Relief *model;
    int room;  // corners the model has space for
} Mesh;

static bool add_quad(Mesh *mesh, const double *z, const uint8_t *tone, int x0, int x1, int ty) {
    Relief *m = mesh->model;
    if (m->corner_count + 6 > mesh->room) {
        const int room = mesh->room ? mesh->room * 2 : 6 * 1024;
        Corner *corners = realloc(m->corners, (size_t)room * sizeof *corners);
        if (!corners) return false;
        m->corners = corners;
        mesh->room = room;
    }
    const int quad[6][2] = {{x0, ty}, {x1, ty}, {x0, ty + 1}, {x0, ty + 1}, {x1, ty}, {x1, ty + 1}};
    for (int i = 0; i < 6; i++) {
        const int v = quad[i][1] * (m->w + 1) + quad[i][0];
        m->corners[m->corner_count++] = (Corner){(float)(m->x + quad[i][0] * TILE), (float)(m->y + quad[i][1] * TILE),
                                                 (float)z[v], tone[v], tone[v], tone[v], 255, 0, 0};
    }
    return true;
}

// Soft shade from the slope: faces turned to the camera are lit, those turned away are dark.
static uint8_t *shade(const double *z, int w, int h) {
    const int stride = w + 1;
    uint8_t *tone = malloc((size_t)stride * (size_t)(h + 1));
    if (!tone) return NULL;
    for (int ty = 0; ty <= h; ty++)
        for (int tx = 0; tx <= w; tx++) {
            const double *at = &z[ty * stride + tx];
            const double up = at[ty > 0 ? -stride : 0], down = at[ty < h ? stride : 0];
            const double left = at[tx > 0 ? -1 : 0], right = at[tx < w ? 1 : 0];
            const double lowest = least(least(up, down), least(left, right));
            const double highest = most(most(up, down), most(left, right));
            const double away = within((down - up) / RELIEF_WALL, 0, 1);
            const double side = within(fabs(right - left) / RELIEF_WALL, 0, 1);
            double dark = away * 0.42 + side * 0.16;
            if (*at <= lowest && highest > *at + 4) dark += 0.16;
            tone[ty * stride + tx] = (uint8_t)whole(255 * within(1 - dark, 0.35, 1));
        }
    return tone;
}

static bool plain(const double *z, const uint8_t *tone, int v, int stride) {
    return z[v] == z[v + 1] && z[v] == z[v + stride] && z[v] == z[v + stride + 1] && tone[v] == 255 &&
           tone[v + 1] == 255 && tone[v + stride] == 255 && tone[v + stride + 1] == 255;
}

static bool add_mesh(Mesh *mesh, Pass pass, const double *z, const uint8_t *only) {
    Relief *m = mesh->model;
    const int w = m->w, h = m->h, stride = w + 1;
    uint8_t *tone = z ? shade(z, w, h) : NULL;
    if (!tone) return false;
    bool done = true;
    for (int row = 0; row < h && done; row += PART_ROWS) {
        const int end = row + PART_ROWS < h ? row + PART_ROWS : h, first = m->corner_count;
        for (int ty = row; ty < end && done; ty++)
            for (int tx = 0; tx < w && done; tx++) {
                if (!only[ty * w + tx]) continue;
                int stop = tx + 1;
                // Join plain floor into long strips.
                if (plain(z, tone, ty * stride + tx, stride))
                    while (stop < w && only[ty * w + stop] && plain(z, tone, ty * stride + stop, stride)) stop++;
                done = add_quad(mesh, z, tone, tx, stop, ty);
                tx = stop - 1;
            }
        if (m->corner_count == first) continue;
        Part *parts = realloc(m->parts, (size_t)(m->part_count + 1) * sizeof *parts);
        if (!parts) {
            done = false;
            break;
        }
        m->parts = parts;
        m->parts[m->part_count++] = (Part){pass, first, m->corner_count - first, m->y + row * TILE, m->y + end * TILE};
    }
    free(tone);
    return done;
}

static void scale(double *z, int count, double by) {
    for (int i = 0; i < count; i++) z[i] *= by;
}

static bool build(Relief *m, uint8_t *cells, const uint8_t *given, uint8_t *only, bool forest) {
    const int w = m->w, h = m->h, tiles = w * h, corners = (w + 1) * (h + 1), band = RELIEF_RIM + 5;
    bool deep = false;
    m->sky = !forest;
    for (int ty = 0; ty < h; ty++)
        for (int tx = 0; tx < w; tx++) {
            const uint8_t c = given[ty * w + tx];
            if (ty == RELIEF_RIM && (c & CELL_WALL)) m->sky = false;
            if (!(c & CELL_COVER)) deep = true;
            if (c & CELL_ROOF) m->indoors = true;
        }
    if (m->indoors) close_doorways(cells, given, w, h);

    Mesh mesh = {m, 0};
    const double high = m->indoors ? RELIEF_WALL : RELIEF_TREE;
    m->heights = raise(cells, CELL_WALL, w, h);
    if (!m->heights) return false;
    scale(m->heights, corners, high);
    double *roofs = NULL;
    if (m->indoors) {
        if (!cut_away(m->heights, cells, w, h)) return false;
    } else {
        // Treetops reach over the ground beside their trunks.
        m->heights = soften(m->heights, w, h);
        roofs = raise(cells, CELL_WALL | CELL_ABOVE, w, h);
        if (!roofs) return false;
        scale(roofs, corners, high);
        roofs = soften(roofs, w, h);
    }
    bool done = true;
    if (deep) {
        m->depths = sink(m, cells);
        for (int c = 0; c < tiles; c++) only[c] = cells[c] & CELL_INNER;
        done = add_mesh(&mesh, PASS_LOWER, m->depths, only);
    }
    // Beyond a roof under the open sky there is nothing to show.
    for (int c = 0; c < tiles; c++) only[c] = !(cells[c] & CELL_INNER) && (cells[c] & (CELL_WALL | CELL_COVER));
    done = done && add_mesh(&mesh, PASS_RIM, m->heights, only);
    for (int c = 0; c < tiles; c++) only[c] = cells[c] & CELL_INNER;
    done = done && add_mesh(&mesh, PASS_UPPER, m->heights, only);
    // Door frames and curtains can appear above any part of the outer wall. In the far corners of the
    // picture the ceiling goes on a little past both sides of the room.
    for (int ty = 0; ty < h; ty++)
        for (int tx = 0; tx < w; tx++) {
            const uint8_t c = cells[ty * w + tx];
            const bool outer = tx < band || ty < band || tx >= w - band || ty >= h - band;
            const bool beside = tx >= RELIEF_RIM - 2 && tx < w - RELIEF_RIM + 2 && ty >= RELIEF_RIM && ty < h - RELIEF_RIM;
            if (c & CELL_INNER) only[ty * w + tx] = (c & CELL_ABOVE) || (m->indoors && (c & CELL_WALL) && outer);
            else only[ty * w + tx] = beside && (c & CELL_ROOF);
        }
    done = done && add_mesh(&mesh, PASS_ROOF, roofs ? roofs : m->heights, only);
    free(roofs);
    return done;
}

Relief *relief_build(const uint8_t *given, int w, int h, double x, double y, bool forest, const Stairs *stairs,
                     int stair_count) {
    Relief *m = calloc(1, sizeof *m);
    uint8_t *cells = malloc((size_t)w * (size_t)h * 2);
    if (stair_count > 0 && m) m->stairs = malloc((size_t)stair_count * sizeof *stairs);
    bool done = m && cells && (stair_count <= 0 || m->stairs);
    if (done) {
        m->w = w, m->h = h;
        m->x = x, m->y = y;
        if (stair_count > 0) {
            memcpy(m->stairs, stairs, (size_t)stair_count * sizeof *stairs);
            m->stair_count = stair_count;
        }
        memcpy(cells, given, (size_t)w * (size_t)h);
        done = build(m, cells, given, cells + w * h, forest);
    }
    free(cells);
    if (done) return m;
    relief_free(m);
    return NULL;
}

void relief_free(Relief *m) {
    if (!m) return;
    free(m->heights);
    free(m->depths);
    free(m->stairs);
    free(m->parts);
    free(m->corners);
    free(m);
}

double relief_height(const Relief *m, double x, double y, bool deep) {
    const double left = m->x + RELIEF_RIM * TILE, top = m->y + RELIEF_RIM * TILE;
    for (int i = 0; i < m->stair_count; i++) {
        const Stairs *s = &m->stairs[i];
        if (x >= left + s->x && x < left + s->x + 4 * TILE && y >= top + s->y && y < top + s->y + s->height) deep = true;
    }
    if (deep && !m->depths) return RELIEF_LOW;
    const double *z = deep ? m->depths : m->heights;
    double fx = (x - m->x) / TILE, fy = (y - m->y) / TILE;
    const int tx = (int)floor(fx), ty = (int)floor(fy);
    if (tx < 0 || ty < 0 || tx >= m->w || ty >= m->h) return deep ? RELIEF_LOW : 0;
    fx -= tx, fy -= ty;
    z += ty * (m->w + 1) + tx;
    const double above = z[0] + (z[1] - z[0]) * fx;
    z += m->w + 1;
    return above + (z[0] + (z[1] - z[0]) * fx - above) * fy;
}
