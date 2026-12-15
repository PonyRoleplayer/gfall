#include "engine/world/picpool.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/gfx/texcache.h"

/* See picpool.h and docs/world.md (Pictures). */

#define HASH 8192
/* The hash never past three quarters full, whatever the slots: picpool_slot needs no check of its own. */
typedef char picpool_hash_room[HASH / 4 * 3 >= PICPOOL_MAX ? 1 : -1];
/* Allocations one picture's decode may make and still be freed piece by piece: an image, its pot, a sheet of frames. */
#define TRACK_MAX 160
/* A wall's frames at most: they take a run of slots past the last used one. */
#define FRAMES_MAX 255

typedef struct Pic {
    df_u32 key;
    df_u8 use;
    df_u8 failed;
    df_u8 card;
    /* A picture the game made (a far chunk's ground), not read: its image is the game's. */
    df_u8 dynamic;
    /* A slot given back (picpool_forget, picpool_reclaim): on the free list, in no hash, nothing in it. */
    df_u8 freed;
    /* 1 for a slot that names a picture (any but a free or dynamic one). */
    df_u8 named;
    /*
     * A wall of several frames (Image.wall_frames, docs/sprites.md): on
     * frame 0 how many (0 not known until its first read, 1 a still
     * wall), the slot of frame 1 and a frame's ms; on frame k, k. Frames 1
     * and on are in no hash: frame 0 holds, releases and reads them.
     */
    df_u8 frame;
    df_u8 frames;
    short frame_ms;
    int first;
    Image *img;
    /* Decoded, its chain and card copy not yet made. */
    Image *pending;
    void **track;
    int ntrack;
    df_u32 bytes;
    int refs;
    df_u32 released;
    float density;
} Pic;

static int g_on;
static PicSource g_src;
static Level *g_level;
static Pic g_pic[PICPOOL_MAX];
static int g_npic;
static int g_hash[HASH];
static Image *g_images[PICPOOL_MAX];
static df_u8 g_cutout[PICPOOL_MAX];
static df_u8 g_glass[PICPOOL_MAX];
static MemHeap *g_heap;
static df_u32 g_ram;
static df_u32 g_stamp;
/* Slots given back, for the next picture of either kind. */
static df_u16 g_free[PICPOOL_MAX];
static int g_nfree;
/* Slots some holder counts in, and live game-made ones: picpool_crowded's sums. */
static int g_nheld;
static int g_ndyn;

int picpool_begin(const PicSource *src, Level *level)
{
    int i;

    picpool_end();
    if (!src || !src->decode || !level) {
        return 0;
    }
    g_heap = mem_heap_new();
    if (!g_heap) {
        return 0;
    }
    g_src = *src;
    g_level = level;
    g_npic = g_nfree = g_nheld = g_ndyn = 0;
    g_ram = 0;
    g_stamp = 0;
    for (i = 0; i < HASH; i++) {
        g_hash[i] = 0;
    }
    for (i = 0; i < PICPOOL_MAX; i++) {
        g_images[i] = 0;
        g_cutout[i] = 0;
        g_glass[i] = 0;
    }
    level->images = g_images;
    level->cutout = g_cutout;
    level->glass = g_glass;
    level->nimages = 0;
    g_on = 1;
    return 1;
}

void picpool_end(void)
{
    if (!g_on) {
        return;
    }
    /* The card's copies and the chains go with texcache's stream; the pixels here. */
    mem_heap_delete(g_heap);
    g_heap = 0;
    g_level = 0;
    g_on = 0;
}

int picpool_active(void) { return g_on; }

static int hash_of(df_u32 key, int use)
{
    df_u32 k = key * 2u + (df_u32)use;

    return (int)((k * 2654435761u) >> 19) & (HASH - 1);
}

/* A slot for a new picture, zeroed: one given back first, else the next never used. -1 when none. */
static int take_slot(void)
{
    int slot;

    if (g_nfree > 0) {
        slot = (int)g_free[--g_nfree];
    } else if (g_npic < PICPOOL_MAX) {
        slot = g_npic++;
        g_level->nimages = g_npic;
    } else {
        return -1;
    }
    mem_zero(&g_pic[slot], sizeof(Pic));
    return slot;
}

static void ref_up(Pic *p)
{
    if (p->refs++ == 0) {
        g_nheld++;
    }
}

static int ref_down(Pic *p)
{
    if (p->refs > 0 && --p->refs == 0) {
        g_nheld--;
        return 1;
    }
    return 0;
}

int picpool_slot(df_u32 key, int use)
{
    int h, slot;
    Pic *p;

    if (!g_on) {
        return -1;
    }
    for (h = hash_of(key, use); g_hash[h]; h = (h + 1) & (HASH - 1)) {
        p = &g_pic[g_hash[h] - 1];
        if (p->key == key && p->use == use) {
            return g_hash[h] - 1;
        }
    }
    slot = take_slot();
    if (slot < 0) {
        return -1;
    }
    p = &g_pic[slot];
    p->key = key;
    p->use = (df_u8)use;
    p->named = 1;
    g_cutout[slot] = (df_u8)(use == PICPOOL_SPRITE);
    g_glass[slot] = (df_u8)(use == PICPOOL_WALL && g_src.glass && g_src.glass(g_src.user, key));
    g_hash[h] = slot + 1;
    return slot;
}

/*
 * A wall of several frames, at its frame 0's decode: the first time, a
 * slot for each frame after it (a run past the last used one, held as
 * frame 0 is); every time, frame 0's picture told where they are.
 */
static void wall_frames(int slot, Image *img)
{
    Pic *p = &g_pic[slot];

    if (!p->frames) {
        int ms = 0, n = g_src.frames ? g_src.frames(g_src.user, p->key, &ms) : 1, k;

        p->frames = 1;
        if (n > 1 && n <= FRAMES_MAX && ms > 0 && g_npic + n - 1 <= PICPOOL_MAX) {
            p->first = g_npic;
            p->frames = (df_u8)n;
            p->frame_ms = (short)ms;
            for (k = 1; k < n; k++) {
                Pic *q = &g_pic[g_npic];

                mem_zero(q, sizeof(Pic));
                q->key = p->key;
                q->use = PICPOOL_WALL;
                q->named = 1;
                q->frame = (df_u8)k;
                q->refs = p->refs;
                g_nheld += q->refs > 0;
                q->released = p->released;
                g_cutout[g_npic] = 0;
                g_glass[g_npic] = g_glass[slot];
                g_npic++;
            }
            g_level->nimages = g_npic;
        }
    }
    if (img && p->frames > 1) {
        img->wall_frames = p->frames;
        img->wall_first = p->first;
        img->wall_ms = p->frame_ms;
    }
}

/* The picture's decode, its allocations tracked so the pool can free them one by one (picpool_trim). */
static int decode_pic(int slot)
{
    void *list[TRACK_MAX];
    Pic *p = &g_pic[slot];
    MemHeap *was;
    Image *img;
    df_u32 before = mem_heap_bytes(g_heap);
    int n = 0;

    was = mem_heap_use(g_heap);
    mem_track(list, TRACK_MAX, &n);
    img = g_src.decode(g_src.user, p->key, p->use, p->frame);
    mem_track(0, 0, 0);
    if (img && n <= TRACK_MAX) {
        int k;

        p->track = (void **)mem_alloc((df_u32)(n > 0 ? n : 1) * (df_u32)sizeof(void *));
        if (p->track) {
            for (k = 0; k < n; k++) {
                p->track[k] = list[k];
            }
            p->ntrack = n;
        }
    }
    mem_heap_use(was);
    if (!img) {
        p->failed = 1;
        log_print(LOG_WARN, "picpool: picture %u (use %d) did not read", (unsigned)p->key, (int)p->use);
        return 0;
    }
    /* Allocations that overflowed the track are never freed piece by piece: the picture keeps its RAM. */
    p->pending = img;
    p->bytes = mem_heap_bytes(g_heap) - before;
    g_ram += p->bytes;
    if (p->use == PICPOOL_WALL && !p->frame) {
        wall_frames(slot, img);
    }
    return 1;
}

static void finish_pic(int slot)
{
    Pic *p = &g_pic[slot];
    Image *img = p->pending;
    float density;

    p->pending = 0;
    p->img = img;
    g_images[slot] = img;
    density = g_src.density ? g_src.density(g_src.user, p->key, p->use, img) : 0.0f;
    if (density <= 0.0f) {
        density = p->use == PICPOOL_SPRITE ? 1.0f : PICPOOL_WALL_DENSITY;
    }
    p->density = density;
    p->card = (df_u8)texcache_stream_set(slot, img, p->use == PICPOOL_SPRITE, density);
}

static int live(int slot) { return g_on && slot >= 0 && slot < g_npic && !g_pic[slot].freed; }

void picpool_hold(int slot)
{
    int k;

    if (!live(slot)) {
        return;
    }
    ref_up(&g_pic[slot]);
    /* A wall's other frames are held with it. */
    for (k = 1; k < g_pic[slot].frames; k++) {
        ref_up(&g_pic[g_pic[slot].first + k - 1]);
    }
}

int picpool_load(int slot)
{
    Pic *p;

    if (!live(slot)) {
        return 0;
    }
    p = &g_pic[slot];
    if (p->pending) {
        finish_pic(slot);
        return 1;
    }
    if (p->img) {
        int k;

        /* A wall's other frames, one piece a call, after its frame 0. */
        for (k = 1; k < p->frames; k++) {
            const Pic *q = &g_pic[p->first + k - 1];

            if (!q->img && !q->failed) {
                return picpool_load(p->first + k - 1);
            }
        }
        return 0;
    }
    if (p->failed || p->dynamic) {
        return 0;
    }
    if (g_src.step && !g_src.step(g_src.user, p->key)) {
        return 1;
    }
    decode_pic(slot);
    return 1;
}

int picpool_acquire(int slot)
{
    if (!live(slot)) {
        return 0;
    }
    picpool_hold(slot);
    while (picpool_load(slot)) {
    }
    return g_pic[slot].img != 0;
}

void picpool_release(int slot)
{
    Pic *p;
    int k;

    if (!live(slot)) {
        return;
    }
    p = &g_pic[slot];
    if (ref_down(p)) {
        p->released = ++g_stamp;
    }
    for (k = 1; k < p->frames; k++) {
        Pic *q = &g_pic[p->first + k - 1];

        if (ref_down(q)) {
            q->released = p->released;
        }
    }
}

const Image *picpool_image(int slot) { return g_on && slot >= 0 && slot < g_npic ? g_pic[slot].img : 0; }
float picpool_density(int slot) { return g_on && slot >= 0 && slot < g_npic && g_pic[slot].img ? g_pic[slot].density : 0.0f; }

int picpool_key(int slot, df_u32 *key, int *use)
{
    if (!live(slot) || !g_pic[slot].named) {
        return 0;
    }
    if (key) { *key = g_pic[slot].key; }
    if (use) { *use = g_pic[slot].use; }
    return 1;
}

int picpool_dynamic(Image *img, float density)
{
    Pic *p;
    int slot;

    if (!g_on || !img) {
        return -1;
    }
    slot = take_slot();
    if (slot < 0) {
        return -1;
    }
    g_ndyn++;
    p = &g_pic[slot];
    p->dynamic = 1;
    p->img = img;
    g_images[slot] = img;
    g_cutout[slot] = 0;
    g_glass[slot] = 0;
    p->density = density;
    p->card = (df_u8)texcache_stream_set(slot, img, 0, density);
    return slot;
}

void picpool_forget(int slot)
{
    Pic *p;

    if (!g_on || slot < 0 || slot >= g_npic || !g_pic[slot].dynamic) {
        return;
    }
    p = &g_pic[slot];
    texcache_stream_drop(slot);
    g_images[slot] = 0;
    p->img = 0;
    p->dynamic = 0;
    p->freed = 1;
    g_ndyn--;
    g_free[g_nfree++] = (df_u16)slot;
}

static void free_pic(int slot)
{
    Pic *p = &g_pic[slot];
    int k;

    texcache_stream_drop(slot);
    for (k = p->ntrack - 1; k >= 0; k--) {
        mem_heap_free(g_heap, p->track[k]);
    }
    mem_heap_free(g_heap, p->track);
    p->track = 0;
    p->ntrack = 0;
    p->img = 0;
    p->pending = 0;
    p->card = 0;
    g_images[slot] = 0;
    g_ram -= p->bytes;
    p->bytes = 0;
}

void picpool_trim(df_u32 cap)
{
    while (g_on && g_ram > cap) {
        int best = -1, i;

        for (i = 0; i < g_npic; i++) {
            const Pic *p = &g_pic[i];

            if ((p->img || p->pending) && p->refs == 0 && p->track && (best < 0 || p->released < g_pic[best].released)) {
                best = i;
            }
        }
        if (best < 0) {
            return;
        }
        free_pic(best);
    }
}

int picpool_crowded(void)
{
    int used = g_npic - g_nfree;

    return g_on && PICPOOL_MAX - used < PICPOOL_SPARE && used - g_nheld - g_ndyn >= PICPOOL_SPARE;
}

/* Held by nothing, not the game's, not free already, and freeable piece by piece. */
static int can_give(const Pic *p)
{
    return p->refs == 0 && !p->dynamic && !p->freed && !((p->img || p->pending) && !p->track);
}

static void give_back(int slot)
{
    Pic *p = &g_pic[slot];

    if (p->img || p->pending) {
        free_pic(slot);
    }
    mem_zero(p, sizeof(Pic));
    p->freed = 1;
    g_cutout[slot] = 0;
    g_glass[slot] = 0;
}

int picpool_reclaim(void)
{
    int given = 0, i, k;

    if (!g_on) {
        return 0;
    }
    for (i = 0; i < g_npic; i++) {
        Pic *p = &g_pic[i];

        /* A wall's frames after frame 0 go with it, or stay with it: the draw finds them from it. */
        if (p->frame || !can_give(p)) {
            continue;
        }
        for (k = 1; k < p->frames && can_give(&g_pic[p->first + k - 1]); k++) {
        }
        if (k < p->frames) {
            continue;
        }
        for (k = p->frames - 1; k >= 1; k--) {
            give_back(p->first + k - 1);
            given++;
        }
        give_back(i);
        given++;
    }
    /* The free slots at the end are never used again: the next past the last used one. */
    while (g_npic > 0 && g_pic[g_npic - 1].freed) {
        g_npic--;
    }
    g_level->nimages = g_npic;
    /* The free list again, the lowest slot on top: what is used stays low. */
    g_nfree = 0;
    for (i = g_npic - 1; i >= 0; i--) {
        if (g_pic[i].freed) {
            g_free[g_nfree++] = (df_u16)i;
        }
    }
    /* The hash again, of what stays: a slot given back cannot be left in a run of probes. */
    for (i = 0; i < HASH; i++) {
        g_hash[i] = 0;
    }
    for (i = 0; i < g_npic; i++) {
        const Pic *p = &g_pic[i];
        int h;

        if (p->freed || p->dynamic || p->frame) {
            continue;
        }
        for (h = hash_of(p->key, p->use); g_hash[h]; h = (h + 1) & (HASH - 1)) {
        }
        g_hash[h] = i + 1;
    }
    return given;
}

void picpool_stats(int *slots, int *in_ram, df_u32 *ram, int *held)
{
    int i, r = 0, h = 0;

    for (i = 0; i < g_npic; i++) {
        r += g_pic[i].img != 0;
        h += g_pic[i].refs > 0;
    }
    if (slots) { *slots = g_npic - g_nfree; }
    if (in_ram) { *in_ram = r; }
    if (ram) { *ram = g_ram; }
    if (held) { *held = h; }
}
