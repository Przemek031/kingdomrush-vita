/* POSIX bits the Vita lacks; LÖVE/LuaJIT only use them for optional features. */
#include <stddef.h>
#include <sys/types.h>
#include <errno.h>
void *dlopen(const char *f, int m) { (void)f; (void)m; return NULL; }
void *dlsym(void *h, const char *s) { (void)h; (void)s; return NULL; }
int dlclose(void *h) { (void)h; return 0; }
char *dlerror(void) { return (char *)"dlopen not supported on PS Vita"; }
pid_t waitpid(pid_t p, int *st, int o) { (void)p; (void)st; (void)o; errno = ECHILD; return -1; }
ssize_t readlink(const char *p, char *b, size_t n) { (void)p; (void)b; (void)n; errno = ENOSYS; return -1; }
int posix_spawnp(pid_t *pid, const char *f, const void *fa, const void *at, char *const argv[], char *const envp[]) {
    (void)pid; (void)f; (void)fa; (void)at; (void)argv; (void)envp; return ENOSYS;
}
/* newer vitaGL calls this; the vitashark in VitaSDK predates it */
void shark_set_shader_association_path(const char *p) { (void)p; }

/* vitaGL error log -> file (vitaGL normally prints to the debug console) */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <psp2/io/fcntl.h>
void vita_vgl_log(const char *fmt, ...) {
    static char buf[32768];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    SceUID fd = sceIoOpen("ux0:data/KingdomRush/vgl.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
    if (fd >= 0) { sceIoWrite(fd, buf, strlen(buf)); sceIoClose(fd); }
}
