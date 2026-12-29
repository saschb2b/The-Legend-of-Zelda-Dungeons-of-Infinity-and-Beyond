// ask VERTEX FRAGMENT …: links each pair in an OpenGL ES 2 context and draws one triangle with it, so that the driver has to translate it.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* text_of(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) return NULL;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    char* text = calloc(1, (size_t)size + 1);
    if (fread(text, 1, (size_t)size, file) != (size_t)size) text[0] = 0;
    fclose(file);
    return text;
}

static GLuint half(GLenum kind, const char* path) {
    char* text = text_of(path);
    if (!text) return 0;
    GLuint shader = glCreateShader(kind);
    glShaderSource(shader, 1, (const char**)&text, NULL);
    glCompileShader(shader);
    GLint good = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &good);
    if (!good) {
        char log[2000] = "";
        glGetShaderInfoLog(shader, sizeof log, NULL, log);
        fprintf(stderr, "BAD %s: %s\n", path, log);
    }
    free(text);
    return shader;
}

int main(int count, char** arguments) {
    PFNEGLGETPLATFORMDISPLAYEXTPROC get = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay display = get(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
    if (!eglInitialize(display, NULL, NULL)) return fprintf(stderr, "no display %x\n", eglGetError()), 1;
    eglBindAPI(EGL_OPENGL_ES_API);
    const EGLint config_of[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE}, version[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLConfig config = NULL;
    EGLint found = 0;
    eglChooseConfig(display, config_of, &config, 1, &found);
    EGLContext context = eglCreateContext(display, found ? config : EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, version);
    if (!eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context)) return fprintf(stderr, "no context %x\n", eglGetError()), 1;
    fprintf(stderr, "CHIP %s\n", glGetString(GL_RENDERER));
    GLuint texture, target;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glGenFramebuffers(1, &target);
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    glViewport(0, 0, 64, 64);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    static const float corners[64] = {0};
    for (GLuint i = 0; i < 4; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, 0, corners);
    }
    for (int i = 1; i + 1 < count; i += 2) {
        GLuint program = glCreateProgram();
        glAttachShader(program, half(GL_VERTEX_SHADER, arguments[i]));
        glAttachShader(program, half(GL_FRAGMENT_SHADER, arguments[i + 1]));
        fprintf(stderr, "PAIR %s %s\n", arguments[i], arguments[i + 1]);
        glLinkProgram(program);
        GLint good = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &good);
        if (!good) {
            char log[2000] = "";
            glGetProgramInfoLog(program, sizeof log, NULL, log);
            fprintf(stderr, "BAD %s\n", log);
            continue;
        }
        glUseProgram(program);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glFlush();
        fflush(stderr);
    }
    return 0;
}
