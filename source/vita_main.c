/* Vita entry glue: heap size, data paths. LÖVE's own main() runs after this. */
#include <stdlib.h>
#include <psp2/kernel/clib.h>
#include <psp2/sysmodule.h>
#include <psp2/power.h>
#include <psp2/apputil.h>
#include <psp2/system_param.h>
#include <sys/stat.h>
#include <string.h>
#include <psp2/io/fcntl.h>

void vita_trace(const char *msg) {
    SceUID fd = sceIoOpen("ux0:data/KingdomRush/trace.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
    if (fd >= 0) { sceIoWrite(fd, msg, strlen(msg)); sceIoWrite(fd, "\n", 1); sceIoClose(fd); }
}

/* System language -> the "ll_RR" locale the game asks its Android bridge for.
 * LuaJIT has no os.getenv on the Vita, so love.cpp hands it to Lua as the
 * global VITA_LOCALE. */
static const char *vita_locale = "en_US";
const char *vita_get_locale(void) { return vita_locale; }
void vita_set_locale_env(void) {
    static const char *names[] = {
        "ja_JP", "en_US", "fr_FR", "es_ES", "de_DE", "it_IT", "nl_NL", "pt_PT",
        "ru_RU", "ko_KR", "zh_TW", "zh_CN", "fi_FI", "sv_SE", "da_DK", "nb_NO",
        "pl_PL", "pt_BR", "en_GB", "tr_TR" };
    SceAppUtilInitParam init; SceAppUtilBootParam boot;
    memset(&init, 0, sizeof(init)); memset(&boot, 0, sizeof(boot));
    int r_init = sceAppUtilInit(&init, &boot);
    int lang = -1;
    int r_get = sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &lang);
    char msg[96];
    snprintf(msg, sizeof(msg), "locale: init %08x get %08x lang %d", r_init, r_get, lang);
    vita_trace(msg);
    if (r_get < 0 || lang < 0 || lang >= (int)(sizeof(names) / sizeof(names[0])))
        lang = 1;
    vita_locale = names[lang];
}

int _newlib_heap_size_user = 80 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 1 * 1024 * 1024;

__attribute__((constructor)) static void vita_early_init(void) {
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    vita_trace("ctor start");
    mkdir("ux0:data/KingdomRush", 0777);
    mkdir("ux0:data/KingdomRush/save", 0777);
    setenv("HOME", "ux0:data/KingdomRush/save", 1);
    setenv("XDG_DATA_HOME", "ux0:data/KingdomRush/save", 1);
    vita_trace("ctor done");
}

#include <SDL.h>
#include <stdio.h>
static void vita_sdl_log(void *ud, int cat, SDL_LogPriority pri, const char *msg) {
    (void)ud; (void)cat; (void)pri;
    fprintf(stdout, "[SDL] %s\n", msg);
    fflush(stdout);
}
__attribute__((constructor)) static void vita_log_init(void) {
    SDL_LogSetOutputFunction(vita_sdl_log, NULL);
    /* the game loads atlases and sounds in love.thread workers; SDL's Vita
       default thread stack is far too small for LuaJIT + image decoding */
    SDL_SetHint(SDL_HINT_THREAD_STACK_SIZE, "262144");
}

/* ---- Front touch panel -> SDL finger + mouse events -------------------
   SDL's Vita backend does not deliver touch to LÖVE here, so read the panel
   directly. Events we push carry VITA_TOUCH_MARK so LÖVE can ignore any
   duplicates SDL might also produce. */
#include <psp2/touch.h>
#define VITA_TOUCH_MARK 0x7EA
static int touch_inited;
static SceTouchData prev_touch;
static int mouse_finger = -1;

static void push_finger(Uint32 type, int id, float x, float y, float dx, float dy) {
    SDL_Event e; SDL_zero(e);
    e.type = type;
    e.tfinger.touchId = VITA_TOUCH_MARK;
    e.tfinger.fingerId = id;
    e.tfinger.x = x; e.tfinger.y = y; e.tfinger.dx = dx; e.tfinger.dy = dy;
    e.tfinger.pressure = 1.0f;
    SDL_PushEvent(&e);
}
static void push_mouse(Uint32 type, int x, int y, int xrel, int yrel) {
    SDL_Event e; SDL_zero(e);
    e.type = type;
    if (type == SDL_MOUSEMOTION) {
        e.motion.windowID = VITA_TOUCH_MARK; e.motion.which = SDL_TOUCH_MOUSEID;
        e.motion.state = SDL_BUTTON_LMASK;
        e.motion.x = x; e.motion.y = y; e.motion.xrel = xrel; e.motion.yrel = yrel;
    } else {
        e.button.windowID = VITA_TOUCH_MARK; e.button.which = SDL_TOUCH_MOUSEID;
        e.button.button = SDL_BUTTON_LEFT; e.button.clicks = 1;
        e.button.state = (type == SDL_MOUSEBUTTONDOWN) ? SDL_PRESSED : SDL_RELEASED;
        e.button.x = x; e.button.y = y;
    }
    SDL_PushEvent(&e);
}
static const SceTouchReport *find_report(const SceTouchData *d, int id) {
    for (unsigned i = 0; i < d->reportNum; i++) if (d->report[i].id == id) return &d->report[i];
    return NULL;
}
void vita_touch_pump(void) {
    if (!touch_inited) {
        sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
        memset(&prev_touch, 0, sizeof(prev_touch));
        touch_inited = 1;
    }
    SceTouchData cur;
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &cur, 1) < 1) return;
    /* panel is 1920x1088 for a 960x544 screen */
    for (unsigned i = 0; i < cur.reportNum; i++) {
        const SceTouchReport *r = &cur.report[i];
        float x = r->x / 1920.0f, y = r->y / 1088.0f;
        const SceTouchReport *p = find_report(&prev_touch, r->id);
        int px = r->x / 2, py = r->y / 2;
        if (!p) {
            push_finger(SDL_FINGERDOWN, r->id, x, y, 0, 0);
            if (mouse_finger < 0) {
                mouse_finger = r->id;
                push_mouse(SDL_MOUSEMOTION, px, py, 0, 0);
                push_mouse(SDL_MOUSEBUTTONDOWN, px, py, 0, 0);
            }
        } else if (p->x != r->x || p->y != r->y) {
            push_finger(SDL_FINGERMOTION, r->id, x, y, (r->x - p->x) / 1920.0f, (r->y - p->y) / 1088.0f);
            if (mouse_finger == r->id) push_mouse(SDL_MOUSEMOTION, px, py, px - p->x / 2, py - p->y / 2);
        }
    }
    for (unsigned i = 0; i < prev_touch.reportNum; i++) {
        const SceTouchReport *p = &prev_touch.report[i];
        if (!find_report(&cur, p->id)) {
            push_finger(SDL_FINGERUP, p->id, p->x / 1920.0f, p->y / 1088.0f, 0, 0);
            if (mouse_finger == p->id) {
                push_mouse(SDL_MOUSEBUTTONUP, p->x / 2, p->y / 2, 0, 0);
                mouse_finger = -1;
            }
        }
    }
    prev_touch = cur;
}

int vita_is_own_touch_event(const SDL_Event *e) {
    switch (e->type) {
    case SDL_FINGERDOWN: case SDL_FINGERUP: case SDL_FINGERMOTION:
        return e->tfinger.touchId == VITA_TOUCH_MARK;
    case SDL_MOUSEMOTION: return e->motion.windowID == VITA_TOUCH_MARK;
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: return e->button.windowID == VITA_TOUCH_MARK;
    default: return -1; /* not a pointer event */
    }
}

/* at most two image decodes at once (see ImageData.cpp) */
#include <psp2/kernel/threadmgr.h>
static SceUID decode_sema = -1;
__attribute__((constructor)) static void vita_decode_init(void) {
    decode_sema = sceKernelCreateSema("love_decode", 0, 1, 1, NULL);
}
void vita_decode_begin(void) { if (decode_sema >= 0) sceKernelWaitSema(decode_sema, 1, NULL); }
void vita_decode_end(void) { if (decode_sema >= 0) sceKernelSignalSema(decode_sema, 1); }

/* Large image buffers (>= 1 MB) live in their own memory blocks instead of the
 * newlib heap, so loading many 2048x2048 atlases cannot fragment the heap. */
#include <psp2/kernel/sysmem.h>
#define BIG_MAX 32
static struct { void *p; SceUID uid; size_t size; } big_blocks[BIG_MAX];
static SceUID big_lock = -1;
__attribute__((constructor)) static void vita_big_init(void) {
    big_lock = sceKernelCreateMutex("love_big", 0, 0, NULL);
}
/* Loader threads can decode atlases faster than the main thread uploads them;
 * every decoded atlas waiting for upload holds up to 16 MB. Off the main thread,
 * wait (bounded) while too much is waiting or kernel memory is short. */
#define BIG_BUDGET (28 * 1024 * 1024)
static SceUID main_thread_id = -1;
__attribute__((constructor)) static void vita_main_thread_init(void) {
    main_thread_id = sceKernelGetThreadId();
}
static size_t big_in_use(void) {
    size_t total = 0;
    sceKernelLockMutex(big_lock, 1, NULL);
    for (int i = 0; i < BIG_MAX; i++)
        if (big_blocks[i].p)
            total += big_blocks[i].size;
    sceKernelUnlockMutex(big_lock, 1);
    return total;
}
void *vita_big_alloc(size_t size) {
    if (size < 1024 * 1024)
        return NULL;
    size_t sz = (size + 0xFFF) & ~(size_t)0xFFF;
    int may_wait = sceKernelGetThreadId() != main_thread_id;
    SceUID uid = -1;
    for (int tries = 0; ; tries++) {
        size_t used = big_in_use();
        if (!may_wait || tries >= 150 || used == 0 || used + sz <= BIG_BUDGET) {
            uid = sceKernelAllocMemBlock("love_img", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, sz, NULL);
            if (uid >= 0 || !may_wait || tries >= 150 || used == 0)
                break;
        }
        sceKernelDelayThread(10 * 1000); /* up to 1.5 s in total */
    }
    if (uid < 0)
        return NULL;
    void *base = NULL;
    sceKernelGetMemBlockBase(uid, &base);
    sceKernelLockMutex(big_lock, 1, NULL);
    for (int i = 0; i < BIG_MAX; i++) {
        if (!big_blocks[i].p) {
            big_blocks[i].p = base;
            big_blocks[i].uid = uid;
            big_blocks[i].size = sz;
            sceKernelUnlockMutex(big_lock, 1);
            return base;
        }
    }
    sceKernelUnlockMutex(big_lock, 1);
    sceKernelFreeMemBlock(uid);
    return NULL;
}
/* Diagnostics for a failed decode: big blocks held and free kernel memory. */
void vita_big_stats(char *buf, int len) {
    int n = 0; size_t total = 0;
    sceKernelLockMutex(big_lock, 1, NULL);
    for (int i = 0; i < BIG_MAX; i++) {
        if (big_blocks[i].p) {
            SceKernelMemBlockInfo info; memset(&info, 0, sizeof(info)); info.size = sizeof(info);
            if (sceKernelGetMemBlockInfoByAddr(big_blocks[i].p, &info) >= 0) total += info.mappedSize;
            n++;
        }
    }
    sceKernelUnlockMutex(big_lock, 1);
    SceKernelFreeMemorySizeInfo fm; memset(&fm, 0, sizeof(fm)); fm.size = sizeof(fm);
    sceKernelGetFreeMemorySize(&fm);
    snprintf(buf, len, "big blocks %d (%d MB); kernel free user %d cdram %d phycont %d MB",
             n, (int)(total >> 20), fm.size_user >> 20, fm.size_cdram >> 20, fm.size_phycont >> 20);
}
int vita_big_free(void *p) {
    if (!p)
        return 0;
    SceUID uid = -1;
    sceKernelLockMutex(big_lock, 1, NULL);
    for (int i = 0; i < BIG_MAX; i++) {
        if (big_blocks[i].p == p) {
            uid = big_blocks[i].uid;
            big_blocks[i].p = NULL;
            break;
        }
    }
    sceKernelUnlockMutex(big_lock, 1);
    if (uid < 0)
        return 0;
    sceKernelFreeMemBlock(uid);
    return 1;
}
