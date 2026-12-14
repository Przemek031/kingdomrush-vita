/* Forced include for LÖVE on PS Vita: SDL2 for Vita has no OpenGL support,
   so the SDL_GL_* calls LÖVE makes are redirected to vitaGL. */
#pragma once
#include <SDL.h>
#ifdef __cplusplus
extern "C" {
#endif
int vita_GL_SetAttribute(SDL_GLattr attr, int value);
int vita_GL_GetAttribute(SDL_GLattr attr, int *value);
SDL_GLContext vita_GL_CreateContext(SDL_Window *w);
int vita_GL_MakeCurrent(SDL_Window *w, SDL_GLContext c);
SDL_GLContext vita_GL_GetCurrentContext(void);
void vita_GL_DeleteContext(SDL_GLContext c);
void vita_GL_SwapWindow(SDL_Window *w);
int vita_GL_SetSwapInterval(int i);
int vita_GL_GetSwapInterval(void);
void vita_GL_GetDrawableSize(SDL_Window *w, int *x, int *y);
void *vita_GL_GetProcAddress(const char *name);
SDL_bool vita_GL_ExtensionSupported(const char *ext);
int vita_GL_LoadLibrary(const char *path);
void vita_GL_ResetAttributes(void);
SDL_Window *vita_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags);
#ifdef __cplusplus
}
#endif
#define SDL_GL_SetAttribute vita_GL_SetAttribute
#define SDL_GL_GetAttribute vita_GL_GetAttribute
#define SDL_GL_CreateContext vita_GL_CreateContext
#define SDL_GL_MakeCurrent vita_GL_MakeCurrent
#define SDL_GL_GetCurrentContext vita_GL_GetCurrentContext
#define SDL_GL_DeleteContext vita_GL_DeleteContext
#define SDL_GL_SwapWindow vita_GL_SwapWindow
#define SDL_GL_SetSwapInterval vita_GL_SetSwapInterval
#define SDL_GL_GetSwapInterval vita_GL_GetSwapInterval
#define SDL_GL_GetDrawableSize vita_GL_GetDrawableSize
#define SDL_GL_GetProcAddress vita_GL_GetProcAddress
#define SDL_GL_ExtensionSupported vita_GL_ExtensionSupported
#define SDL_GL_LoadLibrary vita_GL_LoadLibrary
#define SDL_GL_ResetAttributes vita_GL_ResetAttributes
#define SDL_CreateWindow vita_CreateWindow
