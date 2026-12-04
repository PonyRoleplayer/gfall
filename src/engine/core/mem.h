#ifndef DF_MEM_H
#define DF_MEM_H

#include "engine/core/df.h"

/* One arena, live until process exit. No per-frame allocation. */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"

void mem_init(void);
void mem_shutdown(void);
void *mem_alloc(df_u32 bytes);
/*
 * Give back p, bytes long, to the heap mem_alloc would take from now (one
 * set with mem_heap_use, else the temp heap, else the main heap), which
 * must be the heap p came from: free in the same context it was taken
 * in. Off the track if the track holds it; kept when the track has
 * overflowed. For what a load makes and then has no more use for (a
 * sheet's frames once laid out, a sprite's raw pixels once its square is
 * made: texture.c), on a heap that otherwise frees nothing until the
 * place closes. Never on a scratch buffer or a mem_keep one.
 */
void mem_release(void *p, df_u32 bytes);

/*
 * A second heap for one model. Allocations after mem_temp_begin die in
 * mem_temp_end. The directory and the palette stay on the main heap.
 * The host frees them at mem_temp_end too, so a pointer kept past its
 * place fails in hostcheck (under AddressSanitizer) as on the target.
 */
int mem_temp_begin(void);
void mem_temp_end(void);
/*
 * Changes whenever a temp heap begins or ends, on the host too. A
 * module that keeps a buffer from mem_alloc to reuse later records the
 * epoch with it, and allocates again when the epoch has moved: the
 * buffer may have died with a place's heap. light.c reused its decal
 * buffers into the next place's build and wrote through freed pages.
 */
df_u32 mem_epoch(void);

/*
 * Always the main heap, even between mem_temp_begin and mem_temp_end,
 * or with a heap set by mem_heap_use, on the host as on the target.
 * For a buffer allocated on first use and kept for the process, such
 * as the console's frame grab: LEVELFALL and RENDERFALL draw inside a
 * temp heap, and mem_alloc there would die with the place.
 */
void *mem_keep(df_u32 bytes);

/*
 * Bytes allocated so far on the main heap, and on the temp heap since
 * mem_temp_begin. A failed allocation logs an error with its size.
 */
void mem_stats(df_u32 *main_bytes, df_u32 *temp_bytes);

/*
 * Heaps that free (docs/streaming.md): a streamed world loads and drops
 * chunks for as long as it runs, so what a chunk alone owns lives in a
 * heap of its own, destroyed with it, and what chunks share (a picture,
 * a mesh) is freed piece by piece by a track of its allocations.
 *
 * mem_heap_use points mem_alloc at heap h (0 goes back to the temp or
 * main heap) and returns the heap it replaces, so calls nest. mem_keep
 * and mem_scratch never go there. Creating or destroying a heap does not
 * move mem_epoch: a chunk coming or going is not a new place.
 */
typedef struct MemHeap MemHeap;
MemHeap *mem_heap_new(void);
void mem_heap_delete(MemHeap *h);
MemHeap *mem_heap_use(MemHeap *h);
/* Free one allocation made in h. */
void mem_heap_free(MemHeap *h, void *p);
/* Bytes allocated in h and not freed. */
df_u32 mem_heap_bytes(const MemHeap *h);
/*
 * Where mem_alloc takes from now, noted to free a block later only into
 * the heap it came from (docs/memory.md, What a place gives back): the
 * heap set with mem_heap_use, or none set and mem_epoch as it was (the
 * temp or main heap, the same one only while no temp heap began or
 * ended). mem_where_same is 1 while mem_alloc still takes from there;
 * under another heap, mem_release would free into the wrong Win32 heap,
 * so the owner keeps the block to its heap's end instead. Cautious: a
 * block of the main heap is kept once a temp heap came and went.
 */
typedef struct MemWhere {
    MemHeap *heap;
    df_u32 epoch;
} MemWhere;
void mem_where(MemWhere *where);
int mem_where_same(const MemWhere *where);
/*
 * While a track is set, each allocation made in the heap mem_heap_use
 * had set when the track began (not in one a callee sets inside it) is
 * written to list, up to cap; *count counts them all, past cap
 * too (an overflowing track cannot free everything: its owner checks).
 * 0 for list ends it.
 */
void mem_track(void **list, int cap, int *count);

/*
 * A buffer for a record that is parsed and then discarded. slot is 0 or 1,
 * so a block file and a model record can be live together. The pointer is
 * invalid after the next call on that slot. On Win32 it also dies with the
 * temp heap. The old buffer is abandoned when the slot has to grow.
 */
void *mem_scratch(int slot, df_u32 bytes);

/*
 * Copies and fills a 32-bit word at a time on the target (rep movsd,
 * rep stosd: a word a cycle on a Pentium once started, where a byte
 * loop is a byte a cycle or two), then the odd bytes. Windows keeps the
 * direction flag clear. The host keeps plain loops.
 */
static void mem_copy(void *dst, const void *src, df_u32 n)
{
    df_u32 i;
    df_u8 *d;
    const df_u8 *s;

    d = (df_u8 *)dst;
    s = (const df_u8 *)src;
#ifndef DF_HOST
    {
        df_u32 words;

        words = n >> 2;
        __asm__ __volatile__("rep movsl" : "+c"(words), "+D"(d), "+S"(s) : : "memory");
        n &= 3u;
    }
#endif
    for (i = 0; i < n; i++) {
        d[i] = s[i];
    }
}

static void mem_fill(void *dst, df_u8 value, df_u32 n)
{
    df_u32 i;
    df_u8 *d;

    d = (df_u8 *)dst;
#ifndef DF_HOST
    {
        df_u32 words;
        df_u32 v;

        words = n >> 2;
        v = (df_u32)value * 0x01010101u;
        __asm__ __volatile__("rep stosl" : "+c"(words), "+D"(d) : "a"(v) : "memory");
        n &= 3u;
    }
#endif
    for (i = 0; i < n; i++) {
        d[i] = value;
    }
}

static void mem_zero(void *dst, df_u32 n)
{
    mem_fill(dst, 0, n);
}

/*
 * A 32-bit word read from any address: x86 reads one unaligned at a
 * small cost, and may_alias lets it read bytes another type wrote.
 */
typedef df_u32 __attribute__((__may_alias__, __aligned__(1))) mem_word;

/*
 * 1 when the n bytes at a and b are the same, else 0: a word at a time,
 * then the odd bytes, stopping at the first that differs. Not
 * repe cmpsd, which a Pentium runs at 4 cycles a word; this loop pairs
 * its two loads and its compare in about 2. pic_update compares a
 * tile's rows with it.
 */
static int mem_same(const void *a, const void *b, df_u32 n)
{
    const mem_word *pw;
    const mem_word *qw;
    const df_u8 *p;
    const df_u8 *q;
    df_u32 words;
    df_u32 i;

    pw = (const mem_word *)a;
    qw = (const mem_word *)b;
    words = n >> 2;
    for (i = 0; i < words; i++) {
        if (pw[i] != qw[i]) {
            return 0;
        }
    }
    p = (const df_u8 *)a + (words << 2);
    q = (const df_u8 *)b + (words << 2);
    for (i = 0; i < (n & 3u); i++) {
        if (p[i] != q[i]) {
            return 0;
        }
    }
    return 1;
}

#pragma GCC diagnostic pop

#endif
