#include <SDL.h>
#include <vitaGL.h>
#include <string.h>
#include <stdio.h>

static int attrs[64];
static int swap_interval = 1;
static int gl_ready;

int vita_GL_SetAttribute(SDL_GLattr a, int v) { if ((int)a < 64) attrs[a] = v; return 0; }
int vita_GL_GetAttribute(SDL_GLattr a, int *v) {
    switch (a) {
    case SDL_GL_RED_SIZE: case SDL_GL_GREEN_SIZE: case SDL_GL_BLUE_SIZE: case SDL_GL_ALPHA_SIZE: *v = 8; return 0;
    case SDL_GL_STENCIL_SIZE: *v = 8; return 0;
    case SDL_GL_DEPTH_SIZE: *v = 24; return 0;
    case SDL_GL_MULTISAMPLEBUFFERS: case SDL_GL_MULTISAMPLESAMPLES: *v = 0; return 0;
    case SDL_GL_CONTEXT_MAJOR_VERSION: *v = 2; return 0;
    case SDL_GL_CONTEXT_MINOR_VERSION: *v = 0; return 0;
    case SDL_GL_CONTEXT_PROFILE_MASK: *v = SDL_GL_CONTEXT_PROFILE_ES; return 0;
    case SDL_GL_FRAMEBUFFER_SRGB_CAPABLE: *v = 0; return 0;
    default: *v = ((int)a < 64) ? attrs[a] : 0; return 0;
    }
}
void vita_GL_ResetAttributes(void) { memset(attrs, 0, sizeof(attrs)); }
int vita_GL_LoadLibrary(const char *p) { (void)p; return 0; }

SDL_GLContext vita_GL_CreateContext(SDL_Window *w) {
    (void)w;
    extern void vita_trace(const char *);
    vita_trace("gl create");
    if (!gl_ready) {
        /* 16 MB of GXM pool in RAM; textures go to the rest of main memory */
        vglInitExtended(0, 960, 544, 80 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
        glHint(GL_TEXTURE_COMPRESSION_HINT, GL_FASTEST); /* fast DXT5 on upload */
        gl_ready = 1;
        vita_trace("gl ready");
    }
    return (SDL_GLContext)1;
}
int vita_GL_MakeCurrent(SDL_Window *w, SDL_GLContext c) { (void)w; (void)c; return 0; }
SDL_GLContext vita_GL_GetCurrentContext(void) { return gl_ready ? (SDL_GLContext)1 : NULL; }
void vita_GL_DeleteContext(SDL_GLContext c) { (void)c; }
void vita_GL_SwapWindow(SDL_Window *w) { (void)w; vglSwapBuffers(GL_FALSE); }
int vita_GL_SetSwapInterval(int i) { swap_interval = i; vglWaitVblankStart(i != 0); return 0; }
int vita_GL_GetSwapInterval(void) { return swap_interval; }
void vita_GL_GetDrawableSize(SDL_Window *w, int *x, int *y) { (void)w; if (x) *x = 960; if (y) *y = 544; }
void *vita_GL_GetProcAddress(const char *name) { return vglGetProcAddress(name); }
SDL_bool vita_GL_ExtensionSupported(const char *ext) {
    const char *e = (const char *)glGetString(GL_EXTENSIONS);
    return (e && ext && strstr(e, ext)) ? SDL_TRUE : SDL_FALSE;
}

#undef SDL_CreateWindow
SDL_Window *vita_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags) {
    (void)w; (void)h;
    flags &= ~(SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI);
    return SDL_CreateWindow(title, x, y, 960, 544, flags);
}
