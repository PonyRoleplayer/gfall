#include "engine/world/world.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/core/prof.h"
#include "engine/gfx/mip.h"
#include "engine/scene/light.h"

/* See world.h and docs/world.md. */

/* A chunk's steps, in order (world.h). */
enum {
    STEP_START,
    STEP_NEAR,
    STEP_PICTURES,
    STEP_FAR,
    STEP_FLORA,
    STEP_FLORA_PICTURES,
    STEP_PLACE,
    STEP_GAME
};

/* Flora: sunk this far, and this much more a unit of slope, so a trunk does not float over the low side. */
#define FLORA_SINK 8.0f
#define FLORA_SINK_SLOPE 64.0f
/* Somewhere in its tile, not on a corner: this far in from each edge, the rest by the tile's hash. */
#define FLORA_INSET 0.15f
#define FLORA_SPREAD 0.7f
#define FLORA_SEED 0x27d4eb2fu
/* Ranks run 0..FLORA_RANKS - 1 (Flat.thin). */
#define FLORA_RANKS 256
/* The tile pictures' small copies kept for the far ground, by slot, direct-mapped. */
#define SMALL_CACHE 256
#define SMALL_TEXELS (WORLD_FAR_TILE * WORLD_FAR_TILE)
/* world_fill's rounds at most, each this many ms of updates. */
#define FILL_ROUNDS 4000
#define FILL_MS 50.0f
/* The lamps' pools get what the frame's budget has left, this share of it at least. */
#define LAMP_SHARE 0.25f

typedef struct WChunk {
    MemHeap *heap;
    LandChunk land;
    LandFlat flats[WORLD_FLATS];
    int nflats;
    /* The pictures it holds, and how many of them are read (STEP_PICTURES, STEP_FLORA_PICTURES). */
    df_u16 pics[WORLD_CHUNK_PICS];
    int npics;
    int at;
    /* Its far ground's picture and slot; -1 for none. */
    int far_slot;
    /* Its flora: where (its frame, the base), its picture's slot, its rank. */
    float flora[WORLD_FLORA][3];
    df_u16 flora_slot[WORLD_FLORA];
    df_u8 flora_thin[WORLD_FLORA];
    int nflora;
    WorldChunk game;
} WChunk;

static WorldSource g_src;
static Level *g_level;
static int g_open;
static int g_flora_max;
static df_u8 g_small[SMALL_CACHE][SMALL_TEXELS];
static int g_small_slot[SMALL_CACHE];

static void small_reset(void)
{
    int i;

    for (i = 0; i < SMALL_CACHE; i++) {
        g_small_slot[i] = 0;
    }
}

/* Hold a picture for the chunk, once however many of its models use it. */
static void hold(WChunk *c, int slot)
{
    int i;

    if (slot < 0) {
        return;
    }
    for (i = 0; i < c->npics; i++) {
        if (c->pics[i] == (df_u16)slot) {
            return;
        }
    }
    if (c->npics < WORLD_CHUNK_PICS) {
        c->pics[c->npics++] = (df_u16)slot;
        picpool_hold(slot);
    }
}

/* Read the chunk's held pictures, a piece a call: 1 when every one is done. */
static int read_pictures(WChunk *c)
{
    while (c->at < c->npics) {
        if (picpool_load((int)c->pics[c->at])) {
            return 0;
        }
        c->at++;
    }
    return 1;
}

typedef struct TileCtx {
    WChunk *c;
} TileCtx;

static int tile_slot(WChunk *c, int record)
{
    return picpool_slot(g_src.tile_key(g_src.user, c->land.cx, c->land.cz, record), PICPOOL_WALL);
}

static int near_slot_of(int record, void *user)
{
    WChunk *c = ((TileCtx *)user)->c;
    int slot = tile_slot(c, record);

    hold(c, slot);
    return slot;
}

/* 1 when every cell of the chunk lies under a flat: no ground of the engine's there, near or far. */
static int all_covered(const WChunk *c)
{
    return c->land.covered == (1u << (LAND_CELLS * LAND_CELLS)) - 1u;
}

/*
 * Every tile record the far ground bakes, held, so STEP_PICTURES reads
 * it with the near ground's. The near ground holds only the uncovered
 * cells' tiles, but bake() takes all LAND_TILES x LAND_TILES, and a far
 * quad over a flat's edge shows a covered cell's: a record found only
 * under a flat was never read and baked as index 0, a black patch at a
 * town's edge seen from afar. A chunk wholly under flats bakes nothing.
 */
static void hold_far_tiles(WChunk *c)
{
    df_u8 seen[LAND_RECORDS];
    int t;

    if (all_covered(c)) {
        return;
    }
    mem_zero(seen, sizeof(seen));
    for (t = 0; t < LAND_TILES * LAND_TILES; t++) {
        int record = c->land.tiles[t] & LAND_RECORD;

        if (!seen[record]) {
            seen[record] = 1;
            hold(c, tile_slot(c, record));
        }
    }
}

static void add_model(StreamOut *out, Mesh *mesh)
{
    Instance *in;

    if (!mesh || out->models_n >= WORLD_GROUND_MODELS + g_src.caps.models) {
        return;
    }
    in = &out->models[out->models_n++];
    in->mesh = mesh;
    in->x = in->y = in->z = 0.0f;
    instance_set_rotation(in, 0.0f, 0.0f, 0.0f);
}

/*
 * A tile picture at WORLD_FAR_TILE a side: each texel the mean of what it
 * covers, nearest in the palette (mip_box_rgb, mip_nearest); with no
 * palette, the texel at each box's middle. Kept by slot.
 */
static const df_u8 *small_of(int slot)
{
    const Image *img = picpool_image(slot);
    int at, i;
    df_u8 *out;

    /* A slot of -1 (the pool full) is no index into the cache. */
    if (slot < 0 || !img || !img->index || img->width < WORLD_FAR_TILE || img->height < WORLD_FAR_TILE) {
        return 0;
    }
    at = slot % SMALL_CACHE;
    out = g_small[at];
    if (g_small_slot[at] == slot + 1) {
        return out;
    }
    if (g_level && g_level->palette) {
        df_u8 rgb[SMALL_TEXELS * 3];
        const Palette *pal = g_level->palette;

        if (!mip_box_rgb(img->index, img->width, img->height, WORLD_FAR_TILE, WORLD_FAR_TILE, pal->r, pal->g, pal->b, rgb)) {
            return 0;
        }
        for (i = 0; i < SMALL_TEXELS; i++) {
            out[i] = mip_nearest(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]);
        }
    } else {
        for (i = 0; i < SMALL_TEXELS; i++) {
            int a = i % WORLD_FAR_TILE, b = i / WORLD_FAR_TILE;

            out[i] = img->index[((2 * b + 1) * img->height / (2 * WORLD_FAR_TILE)) * img->width + (2 * a + 1) * img->width / (2 * WORLD_FAR_TILE)];
        }
    }
    g_small_slot[at] = slot + 1;
    return out;
}

/*
 * The land's tiles as one picture of the chunk: column x east, row y
 * from the north edge, as the far quad's u and v run. A tile's turn and
 * flip turn its small copy as leaf_uv turns its corners: with a and b
 * the column and row in the tile, none reads (a, b); flip (n-a, n-b);
 * turn (n-b, a); both (b, n-a).
 */
static Image *bake(WChunk *c)
{
    Image *img;
    df_u8 *px;
    MemHeap *was = mem_heap_use(c->heap);
    int t, n = WORLD_FAR_TILE - 1;

    img = (Image *)mem_alloc(sizeof(Image));
    px = (df_u8 *)mem_alloc(WORLD_FAR_SIDE * WORLD_FAR_SIDE);
    mem_heap_use(was);
    if (!img || !px) {
        return 0;
    }
    mem_zero(img, sizeof(Image));
    for (t = 0; t < LAND_TILES * LAND_TILES; t++) {
        int bits = (int)c->land.tiles[t], turn = (bits & LAND_TURN) != 0, flip = (bits & LAND_FLIP) != 0, a, b;
        const df_u8 *small = small_of(tile_slot(c, bits & LAND_RECORD));
        df_u8 *at = px + (t / LAND_TILES) * WORLD_FAR_TILE * WORLD_FAR_SIDE + (t % LAND_TILES) * WORLD_FAR_TILE;

        for (b = 0; b < WORLD_FAR_TILE; b++) {
            for (a = 0; a < WORLD_FAR_TILE; a++) {
                int sa, sb;

                if (turn && flip) { sa = b; sb = n - a; }
                else if (turn) { sa = n - b; sb = a; }
                else if (flip) { sa = n - a; sb = n - b; }
                else { sa = a; sb = b; }
                at[b * WORLD_FAR_SIDE + a] = small ? small[sb * WORLD_FAR_TILE + sa] : 0;
            }
        }
    }
    img->width = img->height = WORLD_FAR_SIDE;
    img->pot_w = img->pot_h = WORLD_FAR_SIDE;
    img->span_w = img->span_h = WORLD_FAR_SIDE;
    img->index = px;
    img->pot = px;
    return img;
}

/* 1 when a point of the chunk is within flora_clear of one of its flats. */
static int near_flat(const WChunk *c, double wx, double wz)
{
    double clear = (double)g_src.flora_clear;
    int k;

    for (k = 0; k < c->nflats; k++) {
        const LandFlat *f = &c->flats[k];

        if (wx > f->x0 - clear && wx < f->x1 + clear && wz > f->z0 - clear && wz < f->z1 + clear) {
            return 1;
        }
    }
    return 0;
}

/*
 * Where the chunk's flora stands: on each tile the game's plant says may
 * hold one, at a place in it from its hash, not under a flat, near one,
 * on steep ground or under the shore. When more than the cap would
 * stand, the lowest ranks stand, the cut at the rank where they fill it,
 * so a chunk is thinned evenly, not cut off at a row. Their pictures held.
 */
static void plan_flora(WChunk *c)
{
    /* Every tile's plant that could stand, before the cap: static, one chunk is planned at a time. */
    static float cand[LAND_TILES * LAND_TILES][3];
    static df_u16 cand_slot[LAND_TILES * LAND_TILES];
    static df_u8 cand_thin[LAND_TILES * LAND_TILES];
    static int per_rank[FLORA_RANKS];
    int t, ncand = 0, cut = FLORA_RANKS, pass, cx = c->land.cx, cz = c->land.cz;

    c->nflora = 0;
    if (!g_src.plant) {
        return;
    }
    for (t = 0; t < LAND_TILES * LAND_TILES; t++) {
        int col = t % LAND_TILES, row = t / LAND_TILES, tx = cx * LAND_TILES + col, tz = cz * LAND_TILES + (LAND_TILES - 1 - row), rank = 0, slot;
        df_u32 h = land_hash(tx, tz, FLORA_SEED), key;
        float lx = ((float)col + FLORA_INSET + FLORA_SPREAD * (float)((h >> 16) & 255u) / 255.0f) * (float)LAND_TILE;
        float lz = ((float)(LAND_TILES - 1 - row) + FLORA_INSET + FLORA_SPREAD * (float)((h >> 24) & 255u) / 255.0f) * (float)LAND_TILE;
        float y, slope;

        if (c->land.covered & (1u << (df_ifloor(lz / (float)LAND_CELL) * LAND_CELLS + df_ifloor(lx / (float)LAND_CELL)))) {
            continue;
        }
        if (near_flat(c, (double)cx * LAND_CHUNK + lx, (double)cz * LAND_CHUNK + lz)) {
            continue;
        }
        slope = land_slope_in(&c->land, lx, lz);
        y = land_height_in(&c->land, lx, lz);
        if ((g_src.flora_steep > 0.0f && slope > g_src.flora_steep) || y < g_src.land.shore_y) {
            continue;
        }
        if (!g_src.plant(g_src.user, tx, tz, c->land.tiles[t], y, slope, &key, &rank)) {
            continue;
        }
        slot = picpool_slot(key, PICPOOL_SPRITE);
        if (slot < 0) {
            continue;
        }
        cand[ncand][0] = lx;
        cand[ncand][1] = y - FLORA_SINK - slope * FLORA_SINK_SLOPE;
        cand[ncand][2] = lz;
        cand_slot[ncand] = (df_u16)slot;
        cand_thin[ncand] = (df_u8)(rank < 0 ? 0 : (rank >= FLORA_RANKS ? FLORA_RANKS - 1 : rank));
        ncand++;
    }
    if (ncand > g_flora_max) {
        int below = 0;

        mem_zero(per_rank, sizeof(per_rank));
        for (t = 0; t < ncand; t++) {
            per_rank[cand_thin[t]]++;
        }
        for (cut = 0; cut < FLORA_RANKS && below + per_rank[cut] <= g_flora_max; cut++) {
            below += per_rank[cut];
        }
    }
    /* Two passes: every rank under the cut, then the cut's own rank until the chunk is full. */
    for (pass = 0; pass < 2; pass++) {
        for (t = 0; t < ncand && c->nflora < g_flora_max; t++) {
            if (pass == 0 ? (int)cand_thin[t] >= cut : (int)cand_thin[t] != cut) {
                continue;
            }
            c->flora[c->nflora][0] = cand[t][0];
            c->flora[c->nflora][1] = cand[t][1];
            c->flora[c->nflora][2] = cand[t][2];
            c->flora_slot[c->nflora] = cand_slot[t];
            c->flora_thin[c->nflora] = cand_thin[t];
            hold(c, (int)cand_slot[t]);
            c->nflora++;
        }
    }
}

static void place_flora(WChunk *c, StreamOut *out)
{
    int i, cap = g_flora_max + g_src.caps.sprites;

    for (i = 0; i < c->nflora && out->sprites_n < cap; i++) {
        int slot = (int)c->flora_slot[i];
        const Image *img = picpool_image(slot);
        float d = picpool_density(slot), w, h;
        Flat *fl;

        if (!img || d <= 0.0f) {
            continue;
        }
        w = (float)img->width / d;
        h = (float)img->height / d;
        fl = &out->sprites[out->sprites_n++];
        mem_zero(fl, sizeof(Flat));
        fl->x = c->flora[i][0];
        fl->y = c->flora[i][1] + h * 0.5f;
        fl->z = c->flora[i][2];
        fl->w = w;
        fl->h = h;
        fl->slot = (df_u16)slot;
        fl->sight = (df_u16)(g_src.flora_sight > 0.0f ? g_src.flora_sight / (float)FLAT_SIGHT_UNIT : 0.0f);
        fl->thin = c->flora_thin[i];
    }
}

static WChunk *start_chunk(int cx, int cz)
{
    MemHeap *heap = mem_heap_new(), *was;
    WChunk *c;

    if (!heap) {
        return 0;
    }
    was = mem_heap_use(heap);
    c = (WChunk *)mem_alloc(sizeof(WChunk));
    mem_heap_use(was);
    if (!c) {
        mem_heap_delete(heap);
        return 0;
    }
    mem_zero(c, sizeof(WChunk));
    c->heap = heap;
    c->far_slot = -1;
    c->nflats = g_src.flats ? g_src.flats(g_src.user, cx, cz, c->flats, WORLD_FLATS) : 0;
    c->nflats = c->nflats < 0 ? 0 : (c->nflats > WORLD_FLATS ? WORLD_FLATS : c->nflats);
    land_chunk(&c->land, &g_src.land, cx, cz, c->flats, c->nflats);
    c->game.cx = cx;
    c->game.cz = cz;
    c->game.land = &c->land;
    c->game.flats = c->flats;
    c->game.nflats = c->nflats;
    c->game.heap = heap;
    return c;
}

/* A chunk, a step a call: the stream checks its budget between calls, so no step is large. */
static int fill(void *user, int cx, int cz, StreamOut *out)
{
    WChunk *c = (WChunk *)out->data;
    MemHeap *was;

    (void)user;
    switch (out->step) {
    case STEP_START:
        c = start_chunk(cx, cz);
        if (!c) {
            return 1;
        }
        out->data = c;
        out->step = STEP_NEAR;
        return 0;
    case STEP_NEAR: {
        TileCtx ctx;

        ctx.c = c;
        was = mem_heap_use(c->heap);
        add_model(out, land_near_mesh(&c->land, near_slot_of, &ctx));
        mem_heap_use(was);
        out->near_n = out->models_n;
        hold_far_tiles(c);
        out->step = STEP_PICTURES;
        return 0;
    }
    case STEP_PICTURES:
        if (read_pictures(c)) {
            out->step = STEP_FAR;
        }
        return 0;
    case STEP_FAR:
        if (!all_covered(c)) {
            Image *img = bake(c);

            c->far_slot = img ? picpool_dynamic(img, (float)WORLD_FAR_SIDE / (float)LAND_CHUNK) : -1;
            if (c->far_slot >= 0) {
                was = mem_heap_use(c->heap);
                add_model(out, land_far_mesh(&c->land, c->far_slot, WORLD_FAR_SIDE));
                mem_heap_use(was);
            }
        }
        out->far_n = out->models_n - out->near_n;
        out->step = STEP_FLORA;
        return 0;
    case STEP_FLORA:
        plan_flora(c);
        out->step = STEP_FLORA_PICTURES;
        return 0;
    case STEP_FLORA_PICTURES:
        if (read_pictures(c)) {
            out->step = STEP_PLACE;
        }
        return 0;
    case STEP_PLACE:
        place_flora(c, out);
        out->step = STEP_GAME;
        return g_src.fill == 0;
    default:
        return g_src.fill ? g_src.fill(g_src.user, out, &c->game) : 1;
    }
}

/* A chunk goes: the game's part first, its pictures let go (freed later, past the cap), its heap with all it owned. */
static void drop(void *user, int cx, int cz, void *data)
{
    WChunk *c = (WChunk *)data;
    int i;

    (void)user;
    (void)cx;
    (void)cz;
    if (!c) {
        return;
    }
    if (g_src.drop) {
        g_src.drop(g_src.user, &c->game);
    }
    for (i = 0; i < c->npics; i++) {
        picpool_release((int)c->pics[i]);
    }
    picpool_forget(c->far_slot);
    mem_heap_delete(c->heap);
}

/* A chunk came or went: its lamps' pools and its neighbours' (light.c cuts them a few a frame). */
static void changed(void *user, int slot, int loaded)
{
    (void)user;
    light_stream_changed(slot, loaded);
    if (g_src.changed) {
        g_src.changed(g_src.user, slot, loaded);
    }
}

static void shift(void *user, float dx, float dz)
{
    (void)user;
    light_stream_shift(dx, dz);
    if (g_src.shift) {
        g_src.shift(g_src.user, dx, dz);
    }
}

int world_open(const WorldSource *src, const PicSource *pics, Level *level, double wx, double wz, int radius, float *x, float *z)
{
    StreamSource s;
    int cx, cz;

    world_close();
    if (!src || !src->land.height || !src->tile_key || !pics || !level) {
        return 0;
    }
    g_src = *src;
    g_flora_max = src->flora_max > 0 && src->flora_max < WORLD_FLORA ? src->flora_max : WORLD_FLORA;
    g_level = level;
    small_reset();
    if (!picpool_begin(pics, level)) {
        return 0;
    }
    level->streamed = 1;
    level->scene.outdoor = 1;
    mem_zero(&s, sizeof(s));
    s.fill = fill;
    s.drop = drop;
    s.changed = changed;
    s.shift = shift;
    s.caps = src->caps;
    s.caps.models += WORLD_GROUND_MODELS;
    s.caps.sprites += g_flora_max;
    /* Once, not a frame: a cast will do. The world lies east and north of its corner. */
    cx = wx > 0.0 ? (int)(wx / (double)STREAM_CHUNK) : 0;
    cz = wz > 0.0 ? (int)(wz / (double)STREAM_CHUNK) : 0;
    if (!stream_open(&level->scene, &s, radius, cx, cz)) {
        picpool_end();
        return 0;
    }
    if (!light_stream_begin(&level->scene)) {
        log_text(LOG_WARN, "world: the stream's lamps are unlit");
    }
    if (x) { *x = (float)(wx - (double)cx * (double)STREAM_CHUNK); }
    if (z) { *z = (float)(wz - (double)cz * (double)STREAM_CHUNK); }
    g_open = 1;
    return 1;
}

void world_close(void)
{
    if (g_open) {
        light_stream_end();
        stream_close();
        picpool_end();
    }
    g_open = 0;
    g_level = 0;
}

int world_active(void) { return g_open; }

void world_update(Camera *cam, float budget_ms)
{
    df_u32 start;
    float left;

    if (!g_open) {
        return;
    }
    start = prof_now();
    stream_update(cam, budget_ms);
    /* The lamps' pools the chunks asked for, in what the budget has left, a share of it at least so they are never starved. */
    left = prof_per_ms() ? budget_ms - (float)(prof_now() - start) / (float)prof_per_ms() : 0.0f;
    light_stream_service(left > budget_ms * LAMP_SHARE ? left : budget_ms * LAMP_SHARE);
    picpool_trim(PICPOOL_RAM);
}

void world_fill(Camera *cam)
{
    int k;

    for (k = 0; g_open && k < FILL_ROUNDS && (k == 0 || stream_missing(STREAM_RADIUS_MAX) > 0 || light_stream_pending() > 0); k++) {
        stream_update(cam, FILL_MS);
        light_stream_service(FILL_MS);
    }
}

void world_reload(Camera *cam)
{
    if (!g_open) {
        return;
    }
    stream_reload();
    world_fill(cam);
}

int world_crowded(void) { return g_open && picpool_crowded(); }

void world_restart(Camera *cam)
{
    int given;

    if (!g_open) {
        return;
    }
    /*
     * Every chunk first: no chunk names a slot then. Then the game lets go
     * of the numbers it keeps without holding them (a mesh cache shared by
     * chunks: Daggerfall's wres_meshes_reset, on the branch dagger), so
     * every picture nothing holds gives its slot back.
     */
    stream_reload();
    if (g_src.restart) {
        g_src.restart(g_src.user);
    }
    given = picpool_reclaim();
    small_reset();
    world_fill(cam);
    log_print(LOG_INFO, "world: %d picture slots given back, the radius read again", given);
}

float world_ground(double wx, double wz)
{
    LandFlat flats[WORLD_FLATS];
    int n = 0;

    if (!g_open) {
        return 0.0f;
    }
    if (g_src.flats) {
        n = g_src.flats(g_src.user, df_ifloord(wx / (double)STREAM_CHUNK), df_ifloord(wz / (double)STREAM_CHUNK), flats, WORLD_FLATS);
        n = n < 0 ? 0 : (n > WORLD_FLATS ? WORLD_FLATS : n);
    }
    return land_y(&g_src.land, wx, wz, flats, n);
}

static WChunk *chunk_at(double wx, double wz, float *lx, float *lz)
{
    int cx = df_ifloord(wx / (double)STREAM_CHUNK), cz = df_ifloord(wz / (double)STREAM_CHUNK);
    WChunk *c = g_open ? (WChunk *)stream_chunk_data(cx, cz) : 0;

    if (c) {
        *lx = (float)(wx - (double)cx * (double)STREAM_CHUNK);
        *lz = (float)(wz - (double)cz * (double)STREAM_CHUNK);
    }
    return c;
}

int world_tile(double wx, double wz, float *ground)
{
    float lx, lz;
    WChunk *c = chunk_at(wx, wz, &lx, &lz);

    if (!c) {
        return -1;
    }
    if (ground) {
        *ground = land_height_in(&c->land, lx, lz);
    }
    return land_tile_in(&c->land, lx, lz);
}

const LandChunk *world_land(int cx, int cz)
{
    WChunk *c = g_open ? (WChunk *)stream_chunk_data(cx, cz) : 0;

    return c ? &c->land : 0;
}

void *world_chunk_data(int cx, int cz)
{
    WChunk *c = g_open ? (WChunk *)stream_chunk_data(cx, cz) : 0;

    return c ? c->game.data : 0;
}

void world_stats(int *chunks, int *flora, int *pictures)
{
    int s, n = 0, f = 0, held = 0;

    for (s = 0; g_open && s < stream_slots(); s++) {
        const WChunk *c = (const WChunk *)stream_slot_data(s);

        if (c) {
            n++;
            f += c->nflora;
        }
    }
    if (g_open) {
        picpool_stats(0, 0, 0, &held);
    }
    if (chunks) { *chunks = n; }
    if (flora) { *flora = f; }
    if (pictures) { *pictures = held; }
}
