/* Large allocations in their own kernel memory blocks.
 *
 * The game loads and drops many multi-megabyte buffers (image files, Lua
 * strings, decoded pixels). In the single newlib heap these leave holes, and
 * after a few levels a large request fails although plenty of memory is free.
 * Every request of BIG_MIN bytes or more therefore gets its own memory block,
 * which goes back to the kernel in one piece when freed. If no block is
 * available the request falls back to the heap.
 *
 * Linked with -Wl,--wrap=malloc,--wrap=free,... (see CMakeLists.txt).
 *
 * A block starts with a 32-byte header; the caller's pointer is base + 32,
 * so a pointer from here always sits 32 bytes into a 4 KB page. free() only
 * looks at the header when that is the case, and then checks two magic words
 * and that the block id still maps to this address.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <malloc.h>
#include <psp2/kernel/sysmem.h>

#define BIG_MIN   (1024 * 1024)
#define HDR       32
#define MAGIC1    0x4B524C56u  /* "KRLV" */
#define MAGIC2    0x42494721u  /* "BIG!" */

typedef struct {
    uint32_t magic1;
    SceUID uid;
    size_t size;      /* bytes the caller asked for */
    size_t capacity;  /* bytes usable after the header */
    uint32_t magic2;
    uint32_t pad[3];
} big_hdr;

void *__real_malloc(size_t size);
void __real_free(void *p);
void *__real_realloc(void *p, size_t size);
void *__real_calloc(size_t n, size_t size);
void *__real_memalign(size_t align, size_t size);

static void *big_alloc(size_t size) {
    size_t total = (size + HDR + 0xFFF) & ~(size_t)0xFFF;
    SceUID uid = sceKernelAllocMemBlock("love_big", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, total, NULL);
    if (uid < 0)
        return NULL;
    void *base = NULL;
    if (sceKernelGetMemBlockBase(uid, &base) < 0 || !base) {
        sceKernelFreeMemBlock(uid);
        return NULL;
    }
    big_hdr *h = (big_hdr *)base;
    h->magic1 = MAGIC1;
    h->magic2 = MAGIC2;
    h->uid = uid;
    h->size = size;
    h->capacity = total - HDR;
    return (char *)base + HDR;
}

static big_hdr *big_header(void *p) {
    if (!p || ((uintptr_t)p & 0xFFF) != HDR)
        return NULL;
    big_hdr *h = (big_hdr *)((char *)p - HDR);
    if (h->magic1 != MAGIC1 || h->magic2 != MAGIC2)
        return NULL;
    void *base = NULL;
    if (sceKernelGetMemBlockBase(h->uid, &base) < 0 || base != (void *)h)
        return NULL;
    return h;
}

static void big_release(big_hdr *h) {
    SceUID uid = h->uid;
    h->magic1 = h->magic2 = 0;
    sceKernelFreeMemBlock(uid);
}

void *__wrap_malloc(size_t size) {
    if (size >= BIG_MIN) {
        void *p = big_alloc(size);
        if (p)
            return p;
    }
    return __real_malloc(size);
}

void __wrap_free(void *p) {
    big_hdr *h = big_header(p);
    if (h)
        big_release(h);
    else
        __real_free(p);
}

void *__wrap_calloc(size_t n, size_t size) {
    if (size && n > SIZE_MAX / size)
        return NULL;
    size_t total = n * size;
    if (total >= BIG_MIN) {
        void *p = big_alloc(total);
        if (p) {
            memset(p, 0, total);
            return p;
        }
    }
    return __real_calloc(n, size);
}

void *__wrap_realloc(void *p, size_t size) {
    if (!p)
        return __wrap_malloc(size);
    big_hdr *h = big_header(p);
    if (h) {
        if (size == 0) {
            big_release(h);
            return NULL;
        }
        if (size <= h->capacity && size >= BIG_MIN / 2) {
            h->size = size;
            return p;
        }
        void *q = __wrap_malloc(size);
        if (!q)
            return NULL;
        memcpy(q, p, h->size < size ? h->size : size);
        big_release(h);
        return q;
    }
    if (size >= BIG_MIN) {
        void *q = big_alloc(size);
        if (q) {
            size_t old = malloc_usable_size(p);
            memcpy(q, p, old < size ? old : size);
            __real_free(p);
            return q;
        }
    }
    return __real_realloc(p, size);
}

void *__wrap_memalign(size_t align, size_t size) {
    if (size >= BIG_MIN && align <= HDR) {
        void *p = big_alloc(size);
        if (p)
            return p;
    }
    return __real_memalign(align, size);
}
