#include "Native.h"

#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <exception>
#include <string>

#include "../../game/engine.h"
#include "runtime/Graphics.h"
#include "runtime/Runner.h"

using namespace gm;

struct Call {
    Engine& engine;
    int32_t code;
    Instance *self, *other;
    int argc;
    Value* args;
    Value result;
    std::exception_ptr error;  // the original's: C code between it and the caller cannot be unwound
};

struct Engine::Saved {
    Graphics::TargetState target;
    Graphics::GpuState gpu;
    int shader;
    std::array<float, 16> world;
    uint32_t color;
    double alpha, z;
    bool zSet;
};

Engine::Engine(Runner& runner) : rt(runner), scripts(runner.dw.code.size()) {}
Engine::~Engine() = default;

Value Engine::run(int32_t code, Instance* self, Instance* other, int argc, Value* args) {
    Call call{*this, code, self, other, argc, args, {}, {}};
    scripts[static_cast<size_t>(code)](this, &call);
    if (call.error) std::rethrow_exception(call.error);
    return std::move(call.result);
}

static constexpr float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

void Engine::save() {
    Graphics& g = *rt.gfx;
    Saved s{g.currentState(), g.gpuState(), g.currentShader(), {}, g.color, g.alpha, g.drawZ, g.drawZSet};
    std::memcpy(s.world.data(), g.renderer().worldMatrix(), sizeof s.world);
    saved_.push_back(s);
}

void Engine::restore() {
    if (saved_.empty()) return;
    Graphics& g = *rt.gfx;
    const Saved s = saved_.back();
    saved_.pop_back();
    g.restoreState(s.target);
    g.setGpuState(s.gpu);
    if (s.shader < 0) g.shaderReset();
    else g.shaderSet(s.shader);
    g.renderer().setWorld(s.world.data());
    g.color = s.color;
    g.alpha = s.alpha;
    g.drawZ = s.z;
    g.drawZSet = s.zSet;
}

void Engine::drawOn(int surface) {
    drawOn(surface, 0, 0, rt.gfx->surfaceWidth(surface), rt.gfx->surfaceHeight(surface), 0, 0);
}

void Engine::drawOn(int surface, int left, int top, int width, int height, double x, double y) {
    Graphics& g = *rt.gfx;
    if (!g.surfaceExists(surface)) return;
    g.restoreState({g.surfaces_[static_cast<size_t>(surface)], left, top, width, height, x, y,
                    static_cast<double>(width), static_cast<double>(height), 0});
    g.renderer().setWorld(kIdentity);
    g.drawZ = 0;
}

void Engine::drawTiles(int layer, uint32_t (*pick)(Engine*, void*, int, int, uint32_t), void* context) {
    const Layer* found = rt.layerById(layer);
    if (!found || !found->visible) return;
    // Its scripts may add layers or elements.
    const Value begin = found->scriptBegin, end = found->scriptEnd;
    const std::vector<int32_t> elements = found->elements;
    const double x = found->x, y = found->y;
    rt.runLayerScript(layer, begin, DRAW_NORMAL);
    for (int32_t id : elements) {
        const LayerElement* map = rt.elementById(id);
        if (map && map->type == ElementType::Tilemap)
            rt.gfx->drawTilemapAt(*map, x + map->x, y + map->y,
                                  [&](int tx, int ty, uint32_t tile) { return pick(this, context, tx, ty, tile); });
    }
    rt.runLayerScript(layer, end, DRAW_NORMAL);
}

// ---- The C interface

static Instance* own(Thing* t) { return reinterpret_cast<Instance*>(t); }
static const Instance* own(const Thing* t) { return reinterpret_cast<const Instance*>(t); }
static const Value* own(const Val* v) { return reinterpret_cast<const Value*>(v); }
static Thing* lend(Instance* i) { return reinterpret_cast<Thing*>(i); }
static const Val* lend(const Value* v) { return reinterpret_cast<const Val*>(v); }

static uint32_t gameColor(uint32_t rgb) { return (rgb & 0xFF) << 16 | (rgb & 0xFF00) | (rgb >> 16 & 0xFF); }

static Graphics& graphics(Engine* e) { return *e->rt.gfx; }
static int surfaceOf(Engine* e, int canvas) {
    return canvas == CANVAS_GAME ? graphics(e).applicationSurface() : canvas;
}
static uint32_t textureOf(Engine* e, int canvas) {
    uint32_t texture;
    int w, h;
    const bool found = graphics(e).textureInfo(Graphics::kSurfaceTexBase + surfaceOf(e, canvas), texture, w, h);
    return found ? texture : graphics(e).renderer().whiteTexture();
}

extern "C" {

int engine_object(Engine* e, const char* name) {
    const auto& objects = e->rt.dw.objects;
    for (size_t i = 0; i < objects.size(); i++)
        if (objects[i].name == name) return static_cast<int>(i);
    return -1;
}
int engine_object_count(Engine* e) { return static_cast<int>(e->rt.dw.objects.size()); }
bool engine_object_is(Engine* e, int object, int ancestor) { return e->rt.objectIs(object, ancestor); }
bool engine_object_draws(Engine* e, int object) {
    return object >= 0 && static_cast<size_t>(object) < e->rt.events.size() && e->rt.events[object].hasDraw;
}
int engine_name(Engine* e, const char* name) { return e->rt.vm.varIdForName(name); }
int engine_layer(Engine* e, const char* name) {
    const Layer* layer = e->rt.layerByName(name);
    return layer ? layer->id : -1;
}

const Val* engine_global(Engine* e, int name) { return lend(e->rt.vm.findGlobal(name)); }
const Val* val_member(const Val* structure, int name) {
    const GMObject* object = structure ? own(structure)->obj() : nullptr;
    for (Instance* i = object ? object->inst : nullptr; i; i = i->staticParent)
        if (const Value* v = i->vars.find(name)) return lend(v);
    return nullptr;
}
const Val* val_item(const Val* array, int index) {
    const GMArray* a = array ? own(array)->arr() : nullptr;
    return a && index >= 0 && index < a->length1d() ? lend(&a->rows[0][static_cast<size_t>(index)]) : nullptr;
}
int val_count(const Val* array) {
    const GMArray* a = array ? own(array)->arr() : nullptr;
    return a ? static_cast<int>(a->length1d()) : 0;
}
double val_number(const Val* value, double otherwise) {
    return value && own(value)->isNumeric() ? own(value)->num() : otherwise;
}

int engine_things(Engine* e, Thing* const** list) {
    *list = reinterpret_cast<Thing* const*>(e->rt.instances.data());
    return static_cast<int>(e->rt.instances.size());
}
Thing* engine_thing(Engine* e, int object) { return object < 0 ? nullptr : lend(e->rt.firstOf(object)); }
bool thing_live(const Thing* thing) { return Runner::live(own(thing)); }
void thing_pose(Engine* e, const Thing* thing, Pose* p) {
    const Instance* i = own(thing);
    const auto& sprites = e->rt.dw.sprites;
    *p = Pose{};
    p->object = i->object;
    p->layer = i->layerElement >= 0 ? i->layer : -1;
    p->depth = i->depth;
    p->x = i->x;
    p->y = i->y;
    p->visible = i->visible;
    p->sprite = i->sprite >= 0 && static_cast<size_t>(i->sprite) < sprites.size();
    if (!p->sprite) return;
    const Sprite& s = sprites[static_cast<size_t>(i->sprite)];
    p->width = s.width * i->imageXscale;
    p->height = s.height * i->imageYscale;
    p->origin_x = s.originX * i->imageXscale;
    p->origin_y = s.originY * i->imageYscale;
}
const Val* thing_value(const Thing* thing, int name) {
    return thing ? lend(const_cast<Instance*>(own(thing))->vars.find(name)) : nullptr;
}
void thing_draw(Engine* e, Thing* thing) {
    Graphics& g = graphics(e);
    Instance* i = own(thing);
    g.drawDepth = i->depth;
    if (g.drawZSet) g.drawZ = 0, g.drawZSet = false;
    if (!e->rt.performEvent(i, EV_DRAW, DRAW_NORMAL)) g.drawSelf(i);
}

bool engine_tiles(Engine* e, int tilemap, Tiles* tiles) {
    *tiles = Tiles{};
    const LayerElement* map = e->rt.elementById(tilemap);
    if (!map || map->type != ElementType::Tilemap) return false;
    *tiles = Tiles{map->tiles.data(), static_cast<int>(map->tilesX), static_cast<int>(map->tilesY), map->changed};
    return true;
}

void engine_draw_tiles(Engine* e, int layer, TilePick pick, void* context) { e->drawTiles(layer, pick, context); }

int engine_view(Engine* e) { return e->rt.viewCurrent; }
void engine_camera(Engine* e, double* x, double* y) {
    const Camera* camera = e->rt.cameraForView(e->rt.viewCurrent);
    const View& view = e->rt.views[static_cast<size_t>(e->rt.viewCurrent)];
    *x = camera ? camera->x : view.xview;
    *y = camera ? camera->y : view.yview;
}

void draw_save(Engine* e) { e->save(); }
void draw_restore(Engine* e) { e->restore(); }
void draw_matrices(Engine* e, const float view[16], const float projection[16]) {
    graphics(e).setViewProjection(view, projection);
}
void draw_world(Engine* e, const float world[16]) { graphics(e).renderer().setWorld(world ? world : kIdentity); }
void draw_blend(Engine* e, Blend blend) {
    Graphics& g = graphics(e);
    if (blend == BLEND_NONE) {
        g.setAlphaBlend(false);
        return;
    }
    // GameMaker's factors: 1 zero, 2 one, 5 source alpha, 6 one minus source alpha.
    if (blend == BLEND_LAYER) g.setBlendModeExtSepAlpha(5, 6, 2, 6);
    else if (blend == BLEND_PREMULTIPLIED) g.setBlendModeExt(2, 6);
    else g.setBlendMode(blend == BLEND_ADD ? 1 : 0);
    g.setAlphaBlend(true);
}
void draw_smooth(Engine* e, bool smooth) { graphics(e).setTexFilter(smooth); }
void draw_clear(Engine* e, double alpha) { graphics(e).drawClear(0, alpha); }
void draw_rect(Engine* e, double left, double top, double right, double bottom, uint32_t rgb, double alpha) {
    const uint32_t c = gameColor(rgb);
    graphics(e).drawRect(left, top, right - 1, bottom - 1, false, c, c, c, c, alpha);
}

int canvas_create(Engine* e, int width, int height) { return graphics(e).surfaceCreate(width, height); }
void canvas_free(Engine* e, int canvas) { graphics(e).surfaceFree(canvas); }
void canvas_begin(Engine* e, int canvas) { e->drawOn(surfaceOf(e, canvas)); }
void canvas_begin_part(Engine* e, int canvas, int left, int top, int width, int height, double x, double y) {
    e->drawOn(surfaceOf(e, canvas), left, top, width, height, x, y);
}
void canvas_draw(Engine* e, int canvas, double x, double y, double width, double height, uint32_t rgb, double alpha) {
    graphics(e).drawSurfaceStretched(surfaceOf(e, canvas), x, y, width, height, gameColor(rgb), alpha);
}

int mesh_create(Engine* e, const Corner* corners, int count) {
    static_assert(sizeof(Corner) == sizeof(Vertex) && offsetof(Corner, r) == offsetof(Vertex, color) &&
                  offsetof(Corner, u) == offsetof(Vertex, u), "a corner is a vertex");
    return graphics(e).renderer().createMesh(reinterpret_cast<const Vertex*>(corners), count);
}
void mesh_free(Engine* e, int mesh) { graphics(e).renderer().deleteMesh(mesh); }
void mesh_draw(Engine* e, int mesh, int first, int count, int canvas) {
    Renderer& r = graphics(e).renderer();
    r.setTexture(textureOf(e, canvas));
    r.drawMesh(mesh, first, count);
}

int shader_create(Engine* e, const char* name, const char* vertex, const char* fragment) {
    Renderer& r = graphics(e).renderer();
    const int shader = r.compileShader(name, vertex, fragment, {});
    return r.shaderValid(shader) ? shader : -1;
}
int shader_value(Engine* e, int shader, const char* name) {
    return graphics(e).renderer().uniformLocation(shader, name);
}
int shader_texture(Engine* e, int shader, const char* name) {
    return graphics(e).renderer().samplerStage(shader, name);
}
void shader_use(Engine* e, int shader) {
    if (shader < 0) graphics(e).shaderReset();
    else graphics(e).shaderSet(shader);
}
void shader_set(Engine* e, int shader, int value, const float* numbers, int count) {
    graphics(e).renderer().setUniform(shader, value, count, numbers, 1);
}
void shader_set_texture(Engine* e, int slot, int canvas) {
    Graphics& g = graphics(e);
    const uint32_t texture = textureOf(e, canvas);
    g.renderer().setTextureStage(slot, texture);
    g.renderer().setTextureParams(texture, false, g.texFilter());
}

bool engine_replace(Engine* e, const char* code, ::Script script) {
    const int32_t index = e->rt.dw.codeIndex(code);
    if (index < 0 || static_cast<size_t>(index) >= e->scripts.size()) return false;
    e->scripts[static_cast<size_t>(index)] = script;
    return true;
}
Thing* call_self(const Call* call) {
    Instance* self = call->self;
    return self && !self->structObj && self != &call->engine.rt.globalSelf ? lend(self) : nullptr;
}
const Val* call_argument(const Call* call, int index) {
    return index >= 0 && index < call->argc ? lend(&call->args[index]) : nullptr;
}
void call_original(Call* call) {
    try {
        call->result = call->engine.rt.vm.interpret(call->code, call->self, call->other, call->argc, call->args);
    } catch (...) {
        call->error = std::current_exception();
    }
}
void call_return(Call* call, double number) { call->result = Value(number); }
void call_return_list(Call* call, const double* numbers, int count) {
    call->result = Value::newArray();
    auto& rows = call->result.arr()->rows;
    rows.resize(1);
    rows[0].assign(numbers, numbers + count);
}

void engine_log(Engine* e, const char* format, ...) {
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    e->rt.log("%s", text);
}

}  // extern "C"
