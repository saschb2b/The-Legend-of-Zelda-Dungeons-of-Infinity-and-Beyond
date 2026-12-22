// What the engine offers this game's own code.
//
// The engine loads the player's game file and runs its scripts. The C code in this folder reads
// that game through the names its scripts use, draws with the engine's renderer and can take over
// any script or event. Drawing must never change the game.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Engine Engine;  // the running game
typedef struct Thing Thing;    // one instance of an object
typedef struct Val Val;        // a value the game owns, valid until the game's code runs again

// ---- Names, looked up once. -1 if the game has none like it.
int engine_object(Engine *e, const char *name);
int engine_object_count(Engine *e);
bool engine_object_is(Engine *e, int object, int ancestor);  // every object is also its own ancestor
bool engine_object_draws(Engine *e, int object);             // it or an ancestor has a Draw event
int engine_name(Engine *e, const char *name);                // of a global, instance or struct variable
int engine_layer(Engine *e, const char *name);               // in the current room

// ---- Values. NULL stands for one that does not exist and is accepted everywhere.
const Val *engine_global(Engine *e, int name);
const Val *val_member(const Val *structure, int name);
const Val *val_item(const Val *array, int index);
int val_count(const Val *array);
double val_number(const Val *value, double otherwise);

// ---- Things
typedef struct Pose {
    int object, layer;  // layer is -1 for a thing placed by its depth alone
    double depth, x, y;
    bool visible, sprite;
    double width, height, origin_x, origin_y;  // of the sprite as drawn, the origin from its top left
} Pose;
int engine_things(Engine *e, Thing *const **list);  // all of them in the order they were created
Thing *engine_thing(Engine *e, int object);         // the first live one, or NULL
bool thing_live(const Thing *thing);                // neither destroyed nor deactivated
void thing_pose(Engine *e, const Thing *thing, Pose *pose);
const Val *thing_value(const Thing *thing, int name);
void thing_draw(Engine *e, Thing *thing);  // its Draw event, or its sprite if it has none

// ---- Tile maps
typedef struct Tiles {
    const uint32_t *data;  // rows of tiles, 0 where there is none
    int columns, rows;
    uint32_t changes;  // grows with every change to the map
} Tiles;
#define TILE_INDEX 0x7FFFF
bool engine_tiles(Engine *e, int tilemap, Tiles *tiles);
// Draws the tiles of a layer with the layer's own scripts. `pick` gets each one with its place on the map
// and returns what to show there: the same, another one, or 0 for none.
typedef uint32_t (*TilePick)(Engine *e, void *context, int x, int y, uint32_t tile);
void engine_draw_tiles(Engine *e, int layer, TilePick pick, void *context);

// ---- Drawing. Matrices are in the game's layout: 16 numbers, applied to row vectors.
typedef struct Corner {
    float x, y, z;
    uint8_t r, g, b, a;
    float u, v;
} Corner;
typedef enum Blend {
    BLEND_NORMAL,
    BLEND_NONE,
    BLEND_ADD,
    BLEND_LAYER,          // over a clear picture whose transparency is needed later
    BLEND_PREMULTIPLIED,  // such a picture over another
} Blend;
#define CANVAS_GAME -1  // the picture the game draws its views on

int engine_view(Engine *e);                          // the view being drawn
void engine_camera(Engine *e, double *x, double *y);  // its top left corner in the room

void draw_save(Engine *e);  // canvas, matrices, shader, blending and filtering
void draw_restore(Engine *e);
void draw_matrices(Engine *e, const float view[16], const float projection[16]);
void draw_world(Engine *e, const float world[16]);  // NULL: none
void draw_blend(Engine *e, Blend blend);
void draw_smooth(Engine *e, bool smooth);  // blend texture pixels instead of showing them sharp
void draw_clear(Engine *e, double alpha);  // black
void draw_rect(Engine *e, double left, double top, double right, double bottom, uint32_t rgb, double alpha);

int canvas_create(Engine *e, int width, int height);
void canvas_free(Engine *e, int canvas);
void canvas_begin(Engine *e, int canvas);  // draw on it, flat and pixel for pixel, until draw_restore
// The same on a part of it that shows the room from the point (x, y).
void canvas_begin_part(Engine *e, int canvas, int left, int top, int width, int height, double x, double y);
void canvas_draw(Engine *e, int canvas, double x, double y, double width, double height, uint32_t rgb, double alpha);

int mesh_create(Engine *e, const Corner *corners, int count);  // triangles kept by the graphics chip
void mesh_free(Engine *e, int mesh);
void mesh_draw(Engine *e, int mesh, int first, int count, int canvas);  // textured with that canvas

int shader_create(Engine *e, const char *name, const char *vertex, const char *fragment);  // -1 if it fails
int shader_value(Engine *e, int shader, const char *name);
int shader_texture(Engine *e, int shader, const char *name);
void shader_use(Engine *e, int shader);  // -1: the engine's own
void shader_set(Engine *e, int shader, int value, const float *numbers, int count);
void shader_set_texture(Engine *e, int slot, int canvas);

// ---- Taking over the game's code
typedef struct Call Call;
typedef void (*Script)(Engine *e, Call *call);
// Runs `script` instead of a script ("gml_Script_Name") or event ("gml_Object_oName_Step_0").
bool engine_replace(Engine *e, const char *code, Script script);
Thing *call_self(const Call *call);
const Val *call_argument(const Call *call, int index);
void call_original(Call *call);  // the game's own version, whose result is returned unless replaced
void call_return(Call *call, double number);
void call_return_list(Call *call, const double *numbers, int count);

void engine_log(Engine *e, const char *format, ...);

#ifdef __cplusplus
}
#endif
