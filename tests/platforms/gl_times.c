/* Between a program with SDL and its OpenGL: says on the error output how long each shader takes to be translated and to draw for the first
   time, and which other call takes more than a tenth of a second. What has begun is there at once, so the last word is where it hangs.

     macOS   cc -shared -Wl,-reexport_framework,OpenGL gl_times.c -o gl_times.so      SDL_OPENGL_LIBRARY=gl_times.so PROGRAM
     Linux   cc -shared -fPIC gl_times.c -o gl_times.so -Wl,--no-as-needed -lEGL      SDL_VIDEO_EGL_DRIVER=gl_times.so PROGRAM

   A shader has its name in the first comment (engine/draw/shader.cpp). */
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum { KINDS = 5, MOST = 8192 };
static const char *const kinds[KINDS] = {"compile", "link", "ask", "first drawing", "other"};
static double spent[KINDS], start;
static int calls[KINDS];
static char names[MOST][60], drawn[MOST], last[60]; /* shaders and programs share their numbers */
static unsigned current;

static double now(void) {
    struct timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return (double)time.tv_sec + (double)time.tv_nsec * 1e-9 - start;
}

static double begin(int kind, unsigned object) {
    const char *name = names[object % MOST];
    if (strcmp(name, last)) fprintf(stderr, "\n%8.2f s  %s:", now(), strcpy(last, name));
    fprintf(stderr, " %s", kinds[kind]);
    return now();
}

static void end(int kind, double begun) {
    const double took = now() - begun;
    fprintf(stderr, " %.0f ms,", took * 1000);
    spent[kind] += took;
    calls[kind]++;
}

static void other(const char *what, double begun) {
    const double took = now() - begun;
    spent[4] += took;
    calls[4]++;
    if (took > 0.1) fprintf(stderr, "\n%8.2f s  %s %.0f ms with %s", now(), what, took * 1000, names[current]), last[0] = 0;
}

__attribute__((constructor)) static void set_up(void) { start = now(); }
__attribute__((destructor)) static void tell(void) {
    fprintf(stderr, "\n");
    for (int kind = 0; kind < KINDS; kind++) fprintf(stderr, "%s: %d calls, %.1f s\n", kinds[kind], calls[kind], spent[kind]);
}

#ifdef __APPLE__
static void *find(const char *name) { return dlsym(dlopen("/System/Library/Frameworks/OpenGL.framework/OpenGL", RTLD_LAZY), name); }
#else
static void *find(const char *name) { return ((void *(*)(const char *))dlsym(dlopen("libEGL.so.1", RTLD_LAZY), "eglGetProcAddress"))(name); }
#endif

/* The function itself, and before it what is called in its place */
#define REAL(result, name, types) \
    static result (*real) types; \
    if (!real) real = (result (*) types)find(#name)

void glShaderSource(unsigned shader, int count, const char *const *texts, const int *lengths) {
    REAL(void, glShaderSource, (unsigned, int, const char *const *, const int *));
    const char *const comment = strstr(texts[0], "// ");
    if (comment) snprintf(names[shader % MOST], sizeof names[0], "%.*s", (int)strcspn(comment + 3, "\n"), comment + 3);
    real(shader, count, texts, lengths);
}
void glCompileShader(unsigned shader) {
    REAL(void, glCompileShader, (unsigned));
    const double begun = begin(0, shader);
    real(shader);
    end(0, begun);
}
void glAttachShader(unsigned program, unsigned shader) {
    REAL(void, glAttachShader, (unsigned, unsigned));
    memcpy(names[program % MOST], names[shader % MOST], sizeof names[0]);
    drawn[program % MOST] = 0;
    real(program, shader);
}
void glLinkProgram(unsigned program) {
    REAL(void, glLinkProgram, (unsigned));
    const double begun = begin(1, program);
    real(program);
    end(1, begun);
}
void glGetProgramiv(unsigned program, unsigned what, int *value) {
    REAL(void, glGetProgramiv, (unsigned, unsigned, int *));
    if (what != 0x8B82) { real(program, what, value); return; } /* GL_LINK_STATUS */
    const double begun = begin(2, program);
    real(program, what, value);
    end(2, begun);
}
void glUseProgram(unsigned program) {
    REAL(void, glUseProgram, (unsigned));
    current = program % MOST;
    real(program);
}
void glDrawArrays(unsigned mode, int first, int count) {
    REAL(void, glDrawArrays, (unsigned, int, int));
    const double begun = drawn[current] ? now() : begin(3, current);
    real(mode, first, count);
    drawn[current] ? other("glDrawArrays", begun) : end(3, begun);
    drawn[current] = 1;
}
void glDrawElements(unsigned mode, int count, unsigned type, const void *first) {
    REAL(void, glDrawElements, (unsigned, int, unsigned, const void *));
    const double begun = drawn[current] ? now() : begin(3, current);
    real(mode, count, type, first);
    drawn[current] ? other("glDrawElements", begun) : end(3, begun);
    drawn[current] = 1;
}

#define TIMED(name, types, arguments) \
    void name types { \
        REAL(void, name, types); \
        const double begun = now(); \
        real arguments; \
        other(#name, begun); \
    }
TIMED(glClear, (unsigned mask), (mask))
TIMED(glGenerateMipmap, (unsigned target), (target))
TIMED(glReadPixels, (int x, int y, int width, int height, unsigned format, unsigned type, void *pixels), (x, y, width, height, format, type, pixels))
TIMED(glTexImage2D, (unsigned target, int level, int form, int width, int height, int border, unsigned format, unsigned type, const void *pixels),
      (target, level, form, width, height, border, format, type, pixels))
TIMED(glTexSubImage2D, (unsigned target, int level, int x, int y, int width, int height, unsigned format, unsigned type, const void *pixels),
      (target, level, x, y, width, height, format, type, pixels))

#ifndef __APPLE__ /* SDL looks into the library on a Mac, but asks EGL elsewhere */
void *eglGetProcAddress(const char *name) {
#define OURS(function) if (!strcmp(name, #function)) return (void *)function;
    OURS(glShaderSource) OURS(glCompileShader) OURS(glAttachShader) OURS(glLinkProgram) OURS(glGetProgramiv) OURS(glUseProgram)
    OURS(glDrawArrays) OURS(glDrawElements) OURS(glClear) OURS(glGenerateMipmap) OURS(glReadPixels) OURS(glTexImage2D) OURS(glTexSubImage2D)
    return find(name);
}
#endif
