#include "engine/scene/stream.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"
#include "engine/core/prof.h"
#include "engine/scene/interact.h"
#include "engine/scene/keep.h"
#include "engine/scene/spawn.h"
#include "engine/scene/ent.h"

/* See stream.h and docs/streaming.md. */

/* The slots in use: STREAM_SLOTS for the world, fewer for a dungeon's radius (stream_open_sized). */
#define SLOTS g_nslots

typedef struct Slot {
    int used;
    int done;
    int cx;
    int cz;
    void *data;
    /* What the fill wrote: the ground's near and far models, then the rest. */
    int near;
    int far;
    int models;
    int sprites;
    int lights;
    int emitters;
    int usables;
    int movers;
    int entities;
    int water;
    /* Boxes of the near ground, the far ground, and the rest with its sprites. */
    Bound box_near;
    Bound box_far;
    Bound box_rest;
    /* 1 while the ground span shows the far models. */
    int far_on;
} Slot;

static int g_open;
static int g_nslots = STREAM_SLOTS;
/* The chunk's side, and the largest radius the slots were made for. */
static int g_chunk = STREAM_CHUNK;
static int g_radius_max = STREAM_RADIUS_MAX;
static Scene *g_scene;
static StreamSource g_src;
static StreamCaps g_cap;
static int g_radius;
static int g_ox;
static int g_oz;
static int g_shifts;
static int g_ccx;
static int g_ccz;
static Slot g_slot[STREAM_SLOTS];
static Instance *g_models;
/* The fill's mark for each model, beside g_models (StreamOut.model_tags, stream_model_tag). */
static df_u32 *g_model_tags;
static Bound *g_bounds;
static Flat *g_sprites;
static Light *g_lights;
static Emitter *g_emitters;
static Usable *g_usables;
static Mover *g_movers;
static Entity *g_entities;
static Water *g_water;
static Span *g_spans;
static int g_filling = -1;
/*
 * Where the camera was at the last update, in the scene's units, and the
 * origin then: its motion aims the loading ahead of it (next_missing).
 */
static float g_was_x;
static float g_was_z;
static int g_was_ox;
static int g_was_oz;
static int g_was_known;
/* The point the loading is aimed at, kept while the camera stands still. */
static float g_aim_x;
static float g_aim_z;
/* The longest single fill call since stream_worst last asked, and the step it was. */
static df_u32 g_worst;
static int g_worst_step;
static StreamOut g_out;

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

/* Every array of slot s empty, so every pass skips it. */
static void empty_slot(int s)
{
    int i;

    for (i = s * g_cap.models; i < (s + 1) * g_cap.models; i++) {
        g_models[i].mesh = 0;
        g_model_tags[i] = 0;
        g_bounds[i].cx = g_bounds[i].cy = g_bounds[i].cz = 0.0f;
        /* Negative: the collision grid and the use ray pass over it. */
        g_bounds[i].ex = g_bounds[i].ey = g_bounds[i].ez = -1.0f;
    }
    for (i = s * g_cap.sprites; i < (s + 1) * g_cap.sprites; i++) {
        g_sprites[i].w = 0.0f;
        g_sprites[i].h = 0.0f;
        g_sprites[i].glow = 0;
        g_sprites[i].sight = 0;
        g_sprites[i].thin = 0;
        g_sprites[i].flip = 0;
        g_sprites[i].held = 0;
        g_sprites[i].frame = 0;
        g_sprites[i].slot = SLOT_NONE;
    }
    for (i = s * g_cap.lights; i < (s + 1) * g_cap.lights; i++) {
        g_lights[i].radius = 0.0f;
        g_lights[i].flicker = 0;
    }
    for (i = s * g_cap.emitters; i < (s + 1) * g_cap.emitters; i++) {
        g_emitters[i].clip = 0;
        g_emitters[i].reach = 0.0f;
    }
    for (i = s * g_cap.usables; i < (s + 1) * g_cap.usables; i++) {
        g_usables[i].reach = 0.0f;
        g_usables[i].model = -1;
        g_usables[i].sprite = -1;
        g_usables[i].mover = -1;
    }
    /* The walk-into triggers are listed again (interact.h). */
    interact_usables_changed();
    for (i = s * g_cap.movers; i < (s + 1) * g_cap.movers; i++) {
        g_movers[i].inst = 0;
        g_movers[i].state = MOVER_START;
        g_movers[i].next = -1;
    }
    for (i = s * g_cap.entities; g_entities && i < (s + 1) * g_cap.entities; i++) {
        mem_zero(&g_entities[i], sizeof(Entity));
    }
    for (i = s * g_cap.water; g_water && i < (s + 1) * g_cap.water; i++) {
        /* Inverted: no point is in it, and the water pass skips it. */
        g_water[i].x0 = 1.0f;
        g_water[i].x1 = 0.0f;
        g_water[i].z0 = 1.0f;
        g_water[i].z1 = 0.0f;
    }
    g_spans[2 * s].first = s * g_cap.models;
    g_spans[2 * s].count = 0;
    g_spans[2 * s].scount = 0;
    g_spans[2 * s + 1].first = s * g_cap.models;
    g_spans[2 * s + 1].count = 0;
    g_spans[2 * s + 1].sfirst = s * g_cap.sprites;
    g_spans[2 * s + 1].scount = 0;
    g_spans[2 * s].efirst = 0;
    g_spans[2 * s].ecount = 0;
    g_spans[2 * s + 1].efirst = s * g_cap.emitters;
    g_spans[2 * s + 1].ecount = 0;
    g_spans[2 * s].lfirst = 0;
    g_spans[2 * s].lcount = 0;
    g_spans[2 * s + 1].lfirst = s * g_cap.lights;
    g_spans[2 * s + 1].lcount = 0;
    g_spans[2 * s].mfirst = 0;
    g_spans[2 * s].mcount = 0;
    g_spans[2 * s + 1].mfirst = s * g_cap.movers;
    g_spans[2 * s + 1].mcount = 0;
    g_spans[2 * s].wfirst = 0;
    g_spans[2 * s].wcount = 0;
    g_spans[2 * s + 1].wfirst = s * g_cap.water;
    g_spans[2 * s + 1].wcount = 0;
    g_spans[2 * s].ufirst = 0;
    g_spans[2 * s].ucount = 0;
    g_spans[2 * s + 1].ufirst = s * g_cap.usables;
    g_spans[2 * s + 1].ucount = 0;
    g_slot[s].used = 0;
    g_slot[s].done = 0;
    g_slot[s].data = 0;
}

/* 0 while a close must not write the live place back (a new game, a load). */
static int g_save_keep = 1;

void stream_save_keep(int on)
{
    g_save_keep = on ? 1 : 0;
}

/* What the player changed in the loaded chunk in slot s, into the keep table, in the place's frame. */
static void keep_slot(int s)
{
    keep_save(g_scene, s * g_cap.movers, g_slot[s].movers,
              g_entities ? &g_entities[s * g_cap.entities] : 0, g_entities ? g_slot[s].entities : 0,
              (float)g_ox * (float)g_chunk, 0.0f, (float)g_oz * (float)g_chunk);
}

void stream_keep_now(void)
{
    int s;

    if (!g_open) {
        return;
    }
    for (s = 0; s < SLOTS; s++) {
        /* A chunk still being filled has not been shown yet, so nothing in it has changed. */
        if (g_slot[s].used && g_slot[s].done) {
            keep_slot(s);
        }
    }
    ent_keep_now(g_scene, g_chunk, (float)g_ox * (float)g_chunk, 0.0f, (float)g_oz * (float)g_chunk);
}

/* The chunk in slot s goes: the source lets go of it, then the slot is empty. */
static void drop_slot(int s)
{
    int was_done;

    was_done = g_slot[s].done;
    /* What the player changed in it, kept for when it comes again (docs/interact.md). */
    if (was_done && g_save_keep) {
        keep_slot(s);
        /* The game's kept entities standing in it, filed under it and gone with it (docs/entities.md, Kept). */
        ent_chunk_dropped(g_scene, g_slot[s].cx, g_slot[s].cz, g_chunk,
                          (float)g_ox * (float)g_chunk, (float)g_oz * (float)g_chunk);
    }
    if (g_src.drop) {
        g_src.drop(g_src.user, g_slot[s].cx, g_slot[s].cz, g_slot[s].data);
    }
    empty_slot(s);
    /* Its entities' ids read as gone: the next block in this slot is other creatures (docs/entities.md, The registry). */
    if (g_cap.entities > 0) {
        ent_renew(g_scene, s * g_cap.entities, g_cap.entities);
    }
    g_scene->version++;
    if (was_done && g_src.changed) {
        g_src.changed(g_src.user, s, 0);
    }
}

#define ALLOC(type, n) ((type *)mem_alloc((df_u32)(n) * (df_u32)sizeof(type)))

/* Times the camera's chunk was loaded at once (fill_under). Within this of an edge, the next one's too. */
#define STREAM_UNDER 256.0f
static int g_outran;

static int open_stream(Scene *scene, const StreamSource *src, int radius, int radius_max,
                       int cx, int cz, int chunk)
{
    int s;

    stream_close();
    g_outran = 0;
    g_was_known = 0;
    if (!scene || !src || !src->fill || src->caps.models < 1 || chunk < 1) {
        return 0;
    }
    g_chunk = chunk;
    g_radius_max = radius_max < 1 ? 1 : (radius_max > STREAM_RADIUS_MAX ? STREAM_RADIUS_MAX : radius_max);
    g_nslots = (2 * (g_radius_max + STREAM_KEEP) + 1) * (2 * (g_radius_max + STREAM_KEEP) + 1);
    g_src = *src;
    g_cap = src->caps;
    /* Every kind has room for one at least, so no slot range is empty of storage. */
    g_cap.sprites = g_cap.sprites > 0 ? g_cap.sprites : 1;
    g_cap.lights = g_cap.lights > 0 ? g_cap.lights : 1;
    g_cap.emitters = g_cap.emitters > 0 ? g_cap.emitters : 1;
    g_cap.usables = g_cap.usables > 0 ? g_cap.usables : 1;
    g_cap.movers = g_cap.movers > 0 ? g_cap.movers : 1;
    g_models = ALLOC(Instance, SLOTS * g_cap.models);
    g_model_tags = ALLOC(df_u32, SLOTS * g_cap.models);
    g_bounds = ALLOC(Bound, SLOTS * g_cap.models);
    g_sprites = ALLOC(Flat, SLOTS * g_cap.sprites);
    g_lights = ALLOC(Light, SLOTS * g_cap.lights);
    g_emitters = ALLOC(Emitter, SLOTS * g_cap.emitters);
    g_usables = ALLOC(Usable, SLOTS * g_cap.usables);
    g_movers = ALLOC(Mover, SLOTS * g_cap.movers);
    g_spans = ALLOC(Span, 2 * SLOTS);
    /* Entities and water only when the stream owns them (a dungeon's); the world's are the game's. */
    g_entities = g_cap.entities > 0 ? ALLOC(Entity, SLOTS * g_cap.entities) : 0;
    g_water = g_cap.water > 0 ? ALLOC(Water, SLOTS * g_cap.water) : 0;
    if (g_cap.entities < 0) {
        g_cap.entities = 0;
    }
    if (g_cap.water < 0) {
        g_cap.water = 0;
    }
    if (!g_models || !g_model_tags || !g_bounds || !g_sprites || !g_lights || !g_emitters || !g_usables
        || !g_movers || !g_spans || (g_cap.entities && !g_entities) || (g_cap.water && !g_water)) {
        log_text(LOG_ERROR, "stream: out of memory for its slots");
        return 0;
    }
    g_scene = scene;
    for (s = 0; s < SLOTS; s++) {
        empty_slot(s);
    }
    scene->models = g_models;
    scene->bounds = g_bounds;
    scene->nmodels = SLOTS * g_cap.models;
    scene->spans = g_spans;
    scene->nspans = 2 * SLOTS;
    scene->sprites = g_sprites;
    scene->nsprites = SLOTS * g_cap.sprites;
    scene->sprite_spans = 1;
    scene->lights = g_lights;
    scene->nlights = SLOTS * g_cap.lights;
    scene->emitters = g_emitters;
    scene->nemitters = SLOTS * g_cap.emitters;
    scene->usables = g_usables;
    scene->nusables = SLOTS * g_cap.usables;
    scene->movers = g_movers;
    scene->nmovers = SLOTS * g_cap.movers;
    if (g_entities) {
        scene->entities = g_entities;
        scene->nentities = SLOTS * g_cap.entities;
    }
    if (g_water) {
        scene->water = g_water;
        scene->nwater = SLOTS * g_cap.water;
    }
    scene->version++;
    g_ox = cx;
    g_oz = cz;
    g_ccx = cx;
    g_ccz = cz;
    g_shifts = 0;
    g_filling = -1;
    stream_set_radius(radius);
    g_open = 1;
    log_print(LOG_INFO, "stream: %d slots of %d models and %d sprites, chunks of %d, radius %d, at chunk %d %d",
              SLOTS, g_cap.models, g_cap.sprites, g_chunk, g_radius, cx, cz);
    return 1;
}

int stream_open(Scene *scene, const StreamSource *src, int radius, int cx, int cz)
{
    return open_stream(scene, src, radius, STREAM_RADIUS_MAX, cx, cz, STREAM_CHUNK);
}

int stream_open_sized(Scene *scene, const StreamSource *src, int radius, int cx, int cz, int chunk)
{
    return open_stream(scene, src, radius, radius, cx, cz, chunk);
}

int stream_chunk_size(void)
{
    return g_chunk;
}

int stream_slots(void)
{
    return SLOTS;
}

Entity *stream_slot_entities(int slot, int *first, int *n)
{
    if (!g_open || !g_entities || slot < 0 || slot >= SLOTS || !g_slot[slot].used || !g_slot[slot].done) {
        return 0;
    }
    *first = slot * g_cap.entities;
    *n = g_slot[slot].entities;
    return &g_entities[*first];
}

void stream_close(void)
{
    int s;

    if (g_open) {
        for (s = 0; s < SLOTS; s++) {
            if (g_slot[s].used) {
                drop_slot(s);
            }
        }
        /* The place is closing: what was spawned in it goes with it (docs/spawn.md). open_stream comes here too. */
        spawn_clear();
    }
    g_open = 0;
    g_scene = 0;
    g_filling = -1;
    g_save_keep = 1;
}

df_u32 stream_model_tag(int model)
{
    if (!g_open || !g_model_tags || model < 0 || model >= SLOTS * g_cap.models) {
        return 0;
    }
    return g_model_tags[model];
}

void stream_reload(void)
{
    int s;

    if (!g_open) {
        return;
    }
    for (s = 0; s < SLOTS; s++) {
        if (g_slot[s].used) {
            drop_slot(s);
        }
    }
    g_filling = -1;
}

/*
 * The square of chunks within r rings of chunk ccx, ccz as a map, a byte
 * a chunk, row by row: 1 where a slot holds that chunk (and, with
 * done_only, has finished filling it). One walk over the slots, where
 * asking "is this chunk loaded" of each of the square's 81 chunks in
 * turn was 81 walks, every frame.
 */
#define ROUND_SIDE (2 * STREAM_RADIUS_MAX + 1)

static void map_round(int ccx, int ccz, int r, int done_only, df_u8 *here)
{
    int side;
    int s;

    side = 2 * r + 1;
    for (s = 0; s < side * side; s++) {
        here[s] = 0;
    }
    for (s = 0; s < SLOTS; s++) {
        int x;
        int z;

        if (!g_slot[s].used || (done_only && !g_slot[s].done)) {
            continue;
        }
        x = g_slot[s].cx - ccx + r;
        z = g_slot[s].cz - ccz + r;
        if (x >= 0 && x < side && z >= 0 && z < side) {
            here[z * side + x] = 1;
        }
    }
}

/* Chunks within rings of the camera's that are not loaded yet. */
static int missing_within(int rings)
{
    df_u8 here[ROUND_SIDE * ROUND_SIDE];
    int side;
    int n;
    int k;

    rings = rings < 0 ? 0 : (rings > STREAM_RADIUS_MAX ? STREAM_RADIUS_MAX : rings);
    side = 2 * rings + 1;
    map_round(g_ccx, g_ccz, rings, 1, here);
    n = 0;
    for (k = 0; k < side * side; k++) {
        n += !here[k];
    }
    return n;
}

int stream_missing(int rings)
{
    return g_open ? missing_within(rings < g_radius ? rings : g_radius) : 0;
}

void *stream_chunk_data(int cx, int cz)
{
    int s;

    for (s = 0; g_open && s < SLOTS; s++) {
        if (g_slot[s].used && g_slot[s].done && g_slot[s].cx == cx && g_slot[s].cz == cz) {
            return g_slot[s].data;
        }
    }
    return 0;
}

int stream_scene_origin(const Scene *scene, df_i32 *ox, df_i32 *oz)
{
    if (!g_open || !scene || scene != g_scene) {
        return 0;
    }
    *ox = (df_i32)g_ox * (df_i32)g_chunk;
    *oz = (df_i32)g_oz * (df_i32)g_chunk;
    return 1;
}

void stream_local(double wx, double wz, float *x, float *z)
{
    *x = (float)(wx - (double)g_ox * (double)g_chunk);
    *z = (float)(wz - (double)g_oz * (double)g_chunk);
}

void stream_worst(float *ms, int *step)
{
    df_u32 per;

    per = prof_per_ms();
    *ms = per ? (float)g_worst / (float)per : 0.0f;
    *step = g_worst_step;
    g_worst = 0;
    g_worst_step = -1;
}

int stream_active(void)
{
    return g_open;
}

void stream_set_radius(int radius)
{
    g_radius = radius < 1 ? 1 : (radius > g_radius_max ? g_radius_max : radius);
}

int stream_radius(void)
{
    return g_radius;
}

void stream_chunk_at(const Camera *cam, int *cx, int *cz)
{
    *cx = g_ox + df_ifloor(cam->x / (float)g_chunk);
    *cz = g_oz + df_ifloor(cam->z / (float)g_chunk);
}

void stream_origin(int *cx, int *cz)
{
    *cx = g_ox;
    *cz = g_oz;
}

void stream_world(float x, float z, double *wx, double *wz)
{
    *wx = (double)g_ox * (double)g_chunk + (double)x;
    *wz = (double)g_oz * (double)g_chunk + (double)z;
}

int stream_slot_chunk(int slot, int *cx, int *cz)
{
    if (slot < 0 || slot >= SLOTS || !g_slot[slot].used || !g_slot[slot].done) {
        return 0;
    }
    *cx = g_slot[slot].cx;
    *cz = g_slot[slot].cz;
    return 1;
}

void *stream_slot_data(int slot)
{
    if (!g_open || slot < 0 || slot >= SLOTS || !g_slot[slot].used || !g_slot[slot].done) {
        return 0;
    }
    return g_slot[slot].data;
}

void stream_slot_models(int slot, int *first, int *near, int *far, int *rest)
{
    const Slot *sl;

    sl = &g_slot[slot];
    *first = slot * g_cap.models;
    *near = sl->done ? sl->near : 0;
    *far = sl->done ? sl->far : 0;
    *rest = sl->done ? sl->models - sl->near - sl->far : 0;
}

void stream_slot_lights(int slot, int *first, int *count)
{
    *first = slot * g_cap.lights;
    *count = g_slot[slot].done ? g_slot[slot].lights : 0;
}

void stream_stats(int *loaded, int *waiting, int *filling, int *shifts)
{
    int s;
    int n;

    n = 0;
    for (s = 0; s < SLOTS; s++) {
        n += g_slot[s].used && g_slot[s].done;
    }
    if (loaded) {
        *loaded = n;
    }
    if (waiting) {
        /* Within the radius and not loaded yet. */
        *waiting = missing_within(g_radius);
    }
    if (filling) {
        *filling = g_filling >= 0;
    }
    if (shifts) {
        *shifts = g_shifts;
    }
}

static void move_box(Bound *b, float sx, float sz)
{
    b->cx -= sx;
    b->cz -= sz;
}

/* Move the origin to the camera's chunk: everything loaded, and the camera, by whole chunks. */
static void rebase(Camera *cam, int ccx, int ccz)
{
    float sx;
    float sz;
    int s;

    sx = (float)((ccx - g_ox) * g_chunk);
    sz = (float)((ccz - g_oz) * g_chunk);
    for (s = 0; s < SLOTS; s++) {
        Slot *sl;
        int i;
        int k;

        sl = &g_slot[s];
        /* A chunk being filled is still in its own frame: placed when it is done. */
        if (!sl->used || !sl->done) {
            continue;
        }
        for (k = 0; k < sl->models; k++) {
            i = s * g_cap.models + k;
            g_models[i].x -= sx;
            g_models[i].z -= sz;
            move_box(&g_bounds[i], sx, sz);
        }
        for (k = 0; k < sl->sprites; k++) {
            i = s * g_cap.sprites + k;
            g_sprites[i].x -= sx;
            g_sprites[i].z -= sz;
        }
        for (k = 0; k < sl->lights; k++) {
            i = s * g_cap.lights + k;
            g_lights[i].x -= sx;
            g_lights[i].z -= sz;
        }
        for (k = 0; k < sl->emitters; k++) {
            i = s * g_cap.emitters + k;
            g_emitters[i].x -= sx;
            g_emitters[i].z -= sz;
        }
        for (k = 0; k < sl->usables; k++) {
            i = s * g_cap.usables + k;
            g_usables[i].cx -= sx;
            g_usables[i].cz -= sz;
        }
        for (k = 0; k < sl->movers; k++) {
            i = s * g_cap.movers + k;
            g_movers[i].x0 -= sx;
            g_movers[i].z0 -= sz;
            g_movers[i].to_x -= sx;
            g_movers[i].to_z -= sz;
        }
        for (k = 0; g_entities && k < sl->entities; k++) {
            i = s * g_cap.entities + k;
            g_entities[i].x -= sx;
            g_entities[i].z -= sz;
        }
        for (k = 0; g_water && k < sl->water; k++) {
            i = s * g_cap.water + k;
            g_water[i].x0 -= sx;
            g_water[i].x1 -= sx;
            g_water[i].z0 -= sz;
            g_water[i].z1 -= sz;
        }
        move_box(&sl->box_near, sx, sz);
        move_box(&sl->box_far, sx, sz);
        move_box(&sl->box_rest, sx, sz);
        g_spans[2 * s].cx -= sx;
        g_spans[2 * s].cz -= sz;
        g_spans[2 * s + 1].cx -= sx;
        g_spans[2 * s + 1].cz -= sz;
    }
    if (g_src.shift) {
        g_src.shift(g_src.user, sx, sz);
    }
    /* What was spawned while playing stands in the scene's frame too (docs/spawn.md). */
    spawn_shift(g_scene, sx, sz);
    cam->x -= sx;
    cam->z -= sz;
    log_print(LOG_DEBUG, "stream: origin from chunk %d %d to %d %d", g_ox, g_oz, ccx, ccz);
    g_ox = ccx;
    g_oz = ccz;
    g_shifts++;
    g_scene->version++;
}

/* A box round a run of model boxes; empty (negative) when the run is. */
static Bound box_of(int first, int count)
{
    Bound out;
    float minx, miny, minz, maxx, maxy, maxz;
    int i;

    minx = miny = minz = 1.0e30f;
    maxx = maxy = maxz = -1.0e30f;
    for (i = first; i < first + count; i++) {
        const Bound *b;

        b = &g_bounds[i];
        if (b->ex < 0.0f) {
            continue;
        }
        minx = b->cx - b->ex < minx ? b->cx - b->ex : minx;
        miny = b->cy - b->ey < miny ? b->cy - b->ey : miny;
        minz = b->cz - b->ez < minz ? b->cz - b->ez : minz;
        maxx = b->cx + b->ex > maxx ? b->cx + b->ex : maxx;
        maxy = b->cy + b->ey > maxy ? b->cy + b->ey : maxy;
        maxz = b->cz + b->ez > maxz ? b->cz + b->ez : maxz;
    }
    if (maxx < minx) {
        out.cx = out.cy = out.cz = 0.0f;
        out.ex = out.ey = out.ez = -1.0f;
        return out;
    }
    out.cx = (minx + maxx) * 0.5f;
    out.cy = (miny + maxy) * 0.5f;
    out.cz = (minz + maxz) * 0.5f;
    out.ex = (maxx - minx) * 0.5f;
    out.ey = (maxy - miny) * 0.5f;
    out.ez = (maxz - minz) * 0.5f;
    return out;
}

/* Grow a box to hold a point's box of half size e. */
static void grow(Bound *b, float x, float y, float z, float e)
{
    float minx, miny, minz, maxx, maxy, maxz;

    if (b->ex < 0.0f) {
        b->cx = x;
        b->cy = y;
        b->cz = z;
        b->ex = b->ey = b->ez = e;
        return;
    }
    minx = b->cx - b->ex < x - e ? b->cx - b->ex : x - e;
    miny = b->cy - b->ey < y - e ? b->cy - b->ey : y - e;
    minz = b->cz - b->ez < z - e ? b->cz - b->ez : z - e;
    maxx = b->cx + b->ex > x + e ? b->cx + b->ex : x + e;
    maxy = b->cy + b->ey > y + e ? b->cy + b->ey : y + e;
    maxz = b->cz + b->ez > z + e ? b->cz + b->ez : z + e;
    b->cx = (minx + maxx) * 0.5f;
    b->cy = (miny + maxy) * 0.5f;
    b->cz = (minz + maxz) * 0.5f;
    b->ex = (maxx - minx) * 0.5f;
    b->ey = (maxy - miny) * 0.5f;
    b->ez = (maxz - minz) * 0.5f;
}

static void set_span(Span *sp, const Bound *b)
{
    sp->cx = b->cx;
    sp->cy = b->cy;
    sp->cz = b->cz;
    sp->ex = b->ex > 0.0f ? b->ex : 0.0f;
    sp->ey = b->ey > 0.0f ? b->ey : 0.0f;
    sp->ez = b->ez > 0.0f ? b->ez : 0.0f;
}

static void update_rest_box(int s)
{
    Slot *sl = &g_slot[s];
    Span *rest = &g_spans[2 * s + 1];
    int i;

    sl->box_rest = box_of(rest->first, rest->count);
    for (i = 0; i < sl->sprites; i++) {
        const Flat *fl = &g_sprites[s * g_cap.sprites + i];

        if (fl->w > 0.0f) {
            grow(&sl->box_rest, fl->x, fl->y, fl->z, (fl->w > fl->h ? fl->w : fl->h) * 0.5f);
        }
    }
    set_span(rest, &sl->box_rest);
}

int stream_replace_prop_mesh(int model, Mesh *mesh)
{
    int s;
    const Span *rest;
    Instance in;
    Bound box;

    if (!g_open || model < 0 || model >= g_scene->nmodels || !mesh) { return 0; }
    s = model / g_cap.models;
    rest = &g_spans[2 * s + 1];
    if (!g_slot[s].done || model < rest->first || model >= rest->first + rest->count ||
        g_models[model].mesh == mesh) { return 0; }
    in = g_models[model];
    in.mesh = mesh;
    if (!instance_world_box(&in, &box)) { return 0; }
    g_models[model].mesh = mesh;
    g_bounds[model] = box;
    update_rest_box(s);
    g_scene->version++;
    return 1;
}

/* The ground span shows the near models within STREAM_NEAR rings, else the far ones (if any). */
static void choose_ground(int s, int ccx, int ccz)
{
    Slot *sl;
    Span *sp;
    int far;
    int base;

    sl = &g_slot[s];
    sp = &g_spans[2 * s];
    base = s * g_cap.models;
    far = sl->far > 0 && (iabs(sl->cx - ccx) > STREAM_NEAR || iabs(sl->cz - ccz) > STREAM_NEAR);
    if (far) {
        sp->first = base + sl->near;
        sp->count = sl->far;
        set_span(sp, &sl->box_far);
    } else {
        sp->first = base;
        sp->count = sl->near;
        set_span(sp, &sl->box_near);
    }
    sl->far_on = far;
}

/* The chunk is filled: into the local frame, its indices into the scene's, its boxes, its spans. */
static void finish(int s)
{
    Slot *sl;
    Span *rest;
    float ox;
    float oz;
    int i;
    int base;

    sl = &g_slot[s];
    ox = (float)((sl->cx - g_ox) * g_chunk);
    oz = (float)((sl->cz - g_oz) * g_chunk);
    base = s * g_cap.models;
    sl->near = g_out.near_n;
    sl->far = g_out.far_n;
    sl->models = g_out.models_n;
    sl->sprites = g_out.sprites_n;
    sl->lights = g_out.lights_n;
    sl->emitters = g_out.emitters_n;
    sl->usables = g_out.usables_n;
    if (g_out.usables_n > 0) {
        interact_usables_changed();
    }
    sl->movers = g_out.movers_n;
    sl->entities = g_entities ? g_out.entities_n : 0;
    if (g_cap.entities > 0) {
        ent_renew(g_scene, s * g_cap.entities, g_cap.entities);
    }
    sl->water = g_water ? g_out.water_n : 0;
    sl->data = g_out.data;
    for (i = base; i < base + sl->models; i++) {
        Bound *b;

        g_models[i].x += ox;
        g_models[i].z += oz;
        b = &g_bounds[i];
        if (!g_models[i].mesh || !instance_world_box(&g_models[i], b)) {
            b->cx = g_models[i].x;
            b->cy = g_models[i].y;
            b->cz = g_models[i].z;
            b->ex = b->ey = b->ez = g_models[i].mesh ? 0.0f : -1.0f;
        }
    }
    for (i = 0; i < sl->sprites; i++) {
        Flat *fl;

        fl = &g_sprites[s * g_cap.sprites + i];
        fl->x += ox;
        fl->z += oz;
    }
    for (i = 0; i < sl->lights; i++) {
        g_lights[s * g_cap.lights + i].x += ox;
        g_lights[s * g_cap.lights + i].z += oz;
    }
    for (i = 0; i < sl->emitters; i++) {
        g_emitters[s * g_cap.emitters + i].x += ox;
        g_emitters[s * g_cap.emitters + i].z += oz;
    }
    for (i = 0; i < sl->usables; i++) {
        Usable *u;

        u = &g_usables[s * g_cap.usables + i];
        u->cx += ox;
        u->cz += oz;
        if (u->model >= 0) {
            u->model += base;
        }
        if (u->sprite >= 0) {
            u->sprite += s * g_cap.sprites;
        }
        if (u->mover >= 0) {
            u->mover += s * g_cap.movers;
        }
    }
    for (i = 0; i < sl->movers; i++) {
        Mover *m;

        m = &g_movers[s * g_cap.movers + i];
        m->model += base;
        m->inst = &g_models[m->model];
        m->x0 += ox;
        m->z0 += oz;
        m->to_x += ox;
        m->to_z += oz;
        if (m->next >= 0) {
            m->next += s * g_cap.movers;
        }
    }
    for (i = 0; i < sl->entities; i++) {
        g_entities[s * g_cap.entities + i].x += ox;
        g_entities[s * g_cap.entities + i].z += oz;
    }
    for (i = 0; i < sl->water; i++) {
        Water *w;

        w = &g_water[s * g_cap.water + i];
        w->x0 += ox;
        w->x1 += ox;
        w->z0 += oz;
        w->z1 += oz;
    }
    /* What the player changed here before it last went, back before it shows. */
    keep_restore(g_scene, s * g_cap.movers, sl->movers,
                 g_entities ? &g_entities[s * g_cap.entities] : 0, sl->entities,
                 (float)g_ox * (float)g_chunk, 0.0f, (float)g_oz * (float)g_chunk);
    /* The game's kept entities filed under this chunk, back where they stood (docs/entities.md, Kept). */
    ent_chunk_filled(g_scene, sl->cx, sl->cz, g_chunk, (float)g_ox * (float)g_chunk, (float)g_oz * (float)g_chunk);
    /*
     * A model that moves has its whole sweep as its box, before the spans
     * are made from the boxes: the cull and the collision gather read them
     * and would look for a raised platform where it started (docs/interact.md).
     */
    for (i = 0; i < sl->movers; i++) {
        const Mover *m;
        Bound sweep;

        m = &g_movers[s * g_cap.movers + i];
        if (m->inst && mover_sweep(m, &sweep)) {
            g_bounds[m->model] = sweep;
        }
    }
    sl->box_near = box_of(base, sl->near);
    sl->box_far = box_of(base + sl->near, sl->far);
    rest = &g_spans[2 * s + 1];
    rest->first = base + sl->near + sl->far;
    rest->count = sl->models - sl->near - sl->far;
    rest->sfirst = s * g_cap.sprites;
    rest->scount = sl->sprites;
    rest->efirst = s * g_cap.emitters;
    rest->ecount = sl->emitters;
    rest->lfirst = s * g_cap.lights;
    rest->lcount = sl->lights;
    rest->mfirst = s * g_cap.movers;
    rest->mcount = sl->movers;
    rest->wfirst = s * g_cap.water;
    rest->wcount = sl->water;
    rest->ufirst = s * g_cap.usables;
    rest->ucount = sl->usables;
    update_rest_box(s);
    sl->done = 1;
    choose_ground(s, g_ccx, g_ccz);
    g_scene->version++;
    if (g_src.changed) {
        g_src.changed(g_src.user, s, 1);
    }
}

/*
 * The next chunk to load: of the nearest ring with a chunk missing, the
 * one nearest the point (px, pz), in the scene's units. 0 when none is
 * missing within the radius.
 *
 * The rings keep their order, nearest first, so the camera's surroundings
 * always fill before anything farther. Within a ring the chunks used to
 * be taken as the loops met them, from one corner: the chunk behind and
 * to the side of a walker could load before the one it was walking into,
 * which then had to be loaded at once, whole, when it stepped onto it
 * (fill_under). stream_update aims the point a chunk ahead of the way the
 * camera is moving, or at the camera when it stands.
 */
static int next_missing(int ccx, int ccz, float px, float pz, int *cx, int *cz)
{
    df_u8 here[ROUND_SIDE * ROUND_SIDE];
    int side;
    int r;
    int d;

    r = g_radius > STREAM_RADIUS_MAX ? STREAM_RADIUS_MAX : g_radius;
    side = 2 * r + 1;
    map_round(ccx, ccz, r, 0, here);
    for (d = 0; d <= r; d++) {
        float best;
        int found;
        int x;
        int z;

        found = 0;
        best = 0.0f;
        for (z = -d; z <= d; z++) {
            for (x = -d; x <= d; x++) {
                float dx;
                float dz;
                float d2;

                if ((iabs(x) != d && iabs(z) != d) || here[(z + r) * side + (x + r)]) {
                    continue;
                }
                /* The chunk's middle, from the point. */
                dx = ((float)(ccx + x - g_ox) + 0.5f) * (float)g_chunk - px;
                dz = ((float)(ccz + z - g_oz) + 0.5f) * (float)g_chunk - pz;
                d2 = dx * dx + dz * dz;
                if (!found || d2 < best) {
                    found = 1;
                    best = d2;
                    *cx = ccx + x;
                    *cz = ccz + z;
                }
            }
        }
        if (found) {
            return 1;
        }
    }
    return 0;
}

static int free_slot(void)
{
    int s;

    for (s = 0; s < SLOTS; s++) {
        if (!g_slot[s].used) {
            return s;
        }
    }
    return -1;
}

static void start_fill(int s, int cx, int cz)
{
    g_slot[s].used = 1;
    g_slot[s].done = 0;
    g_slot[s].cx = cx;
    g_slot[s].cz = cz;
    g_slot[s].data = 0;
    g_out.models = &g_models[s * g_cap.models];
    g_out.model_tags = &g_model_tags[s * g_cap.models];
    g_out.sprites = &g_sprites[s * g_cap.sprites];
    g_out.lights = &g_lights[s * g_cap.lights];
    g_out.emitters = &g_emitters[s * g_cap.emitters];
    g_out.usables = &g_usables[s * g_cap.usables];
    g_out.movers = &g_movers[s * g_cap.movers];
    g_out.entities = g_entities ? &g_entities[s * g_cap.entities] : 0;
    g_out.water = g_water ? &g_water[s * g_cap.water] : 0;
    g_out.entities_n = 0;
    g_out.water_n = 0;
    g_out.near_n = 0;
    g_out.far_n = 0;
    g_out.models_n = 0;
    g_out.sprites_n = 0;
    g_out.lights_n = 0;
    g_out.emitters_n = 0;
    g_out.usables_n = 0;
    g_out.movers_n = 0;
    g_out.step = 0;
    g_out.data = 0;
    g_filling = s;
}

/* The fill's counts within the slot's room. */
static void clamp_out(void)
{
    g_out.models_n = g_out.models_n < g_cap.models ? g_out.models_n : g_cap.models;
    g_out.near_n = g_out.near_n < g_out.models_n ? g_out.near_n : g_out.models_n;
    g_out.far_n = g_out.near_n + g_out.far_n <= g_out.models_n ? g_out.far_n : g_out.models_n - g_out.near_n;
    g_out.sprites_n = g_out.sprites_n < g_cap.sprites ? g_out.sprites_n : g_cap.sprites;
    g_out.lights_n = g_out.lights_n < g_cap.lights ? g_out.lights_n : g_cap.lights;
    g_out.emitters_n = g_out.emitters_n < g_cap.emitters ? g_out.emitters_n : g_cap.emitters;
    g_out.usables_n = g_out.usables_n < g_cap.usables ? g_out.usables_n : g_cap.usables;
    g_out.movers_n = g_out.movers_n < g_cap.movers ? g_out.movers_n : g_cap.movers;
    g_out.entities_n = g_out.entities_n < g_cap.entities ? g_out.entities_n : g_cap.entities;
    g_out.water_n = g_out.water_n < g_cap.water ? g_out.water_n : g_cap.water;
}

/* One call of the filling chunk's fill, its time kept for stream_worst; 1 when the chunk is done (and finished). */
static int fill_step(void)
{
    df_u32 t0;
    int step;
    int done;

    step = g_out.step;
    t0 = prof_now();
    done = g_src.fill(g_src.user, g_slot[g_filling].cx, g_slot[g_filling].cz, &g_out);
    t0 = prof_now() - t0;
    if (t0 > g_worst) {
        g_worst = t0;
        g_worst_step = step;
    }
    clamp_out();
    if (done) {
        int s;

        s = g_filling;
        g_filling = -1;
        finish(s);
    }
    return done;
}

/* 1 when chunk cx, cz is loaded and done. */
static int chunk_done(int cx, int cz)
{
    int s;

    for (s = 0; s < SLOTS; s++) {
        if (g_slot[s].used && g_slot[s].done && g_slot[s].cx == cx && g_slot[s].cz == cz) {
            return 1;
        }
    }
    return 0;
}

/*
 * The camera's own chunk is not there: it ran past what the budget had
 * filled (the 233 fills a town's chunk in a second or more; a run
 * crosses one in a few). Any other chunk being filled is dropped (it
 * comes again in turn), and the camera's is filled now, whole, whatever
 * it costs: a wait, logged, never the ground missing under the walker.
 */
static void fill_under(int ccx, int ccz)
{
    df_u32 t0;
    int s;

    if (chunk_done(ccx, ccz)) {
        return;
    }
    if (g_filling >= 0 && (g_slot[g_filling].cx != ccx || g_slot[g_filling].cz != ccz)) {
        s = g_filling;
        /* Half filled: its data is still the fill's. */
        g_slot[s].data = g_out.data;
        g_filling = -1;
        drop_slot(s);
    }
    if (g_filling < 0) {
        s = free_slot();
        if (s < 0) {
            return;
        }
        start_fill(s, ccx, ccz);
    }
    t0 = prof_now();
    while (g_filling >= 0 && !fill_step()) {
    }
    g_outran++;
    if (g_outran <= 16) {
        df_u32 per;

        per = prof_per_ms();
        log_print(LOG_WARN, "stream: the camera outran the stream; its chunk %d,%d loaded at once (%d ms)",
                  ccx, ccz, per ? (int)((prof_now() - t0) / per) : -1);
    }
}

int stream_outran(void)
{
    return g_outran;
}

void stream_update(Camera *cam, float budget_ms)
{
    df_u32 start;
    df_u32 budget;
    int ccx;
    int ccz;
    int far;
    int s;

    if (!g_open || !cam) {
        return;
    }
    prof_begin(PROF_STREAM);
    stream_chunk_at(cam, &ccx, &ccz);
    if (iabs(ccx - g_ox) > STREAM_REBASE || iabs(ccz - g_oz) > STREAM_REBASE) {
        rebase(cam, ccx, ccz);
    }
    g_ccx = ccx;
    g_ccz = ccz;
    /* Out of range, past the kept rings: dropped, even half filled. */
    far = g_radius + STREAM_KEEP;
    for (s = 0; s < SLOTS; s++) {
        if (g_slot[s].used && (iabs(g_slot[s].cx - ccx) > far || iabs(g_slot[s].cz - ccz) > far)) {
            if (s == g_filling) {
                /* Half filled: its data is still the fill's. */
                g_slot[s].data = g_out.data;
                g_filling = -1;
            }
            drop_slot(s);
        }
    }
    /* Near ground or far, by the camera's chunk. */
    for (s = 0; s < SLOTS; s++) {
        if (g_slot[s].used && g_slot[s].done) {
            choose_ground(s, ccx, ccz);
        }
    }
    /*
     * The chunks the camera stands on or is within STREAM_UNDER of: the
     * walker moves in the frame, after this, and a run that stepped onto
     * a chunk not there yet fell through it before the next frame.
     */
    {
        int k;

        for (k = 0; k < 4; k++) {
            int ux;
            int uz;

            ux = g_ox + df_ifloor((cam->x + ((k & 1) ? STREAM_UNDER : -STREAM_UNDER)) / (float)g_chunk);
            uz = g_oz + df_ifloor((cam->z + ((k & 2) ? STREAM_UNDER : -STREAM_UNDER)) / (float)g_chunk);
            fill_under(ux, uz);
        }
    }
    /*
     * Aim a chunk ahead of the camera's motion since the last update (the
     * same origin both times: a rebase moves every coordinate). Standing
     * still, the camera itself: the chunk whose middle it is nearest.
     */
    g_aim_x = cam->x;
    g_aim_z = cam->z;
    if (g_was_known && g_was_ox == g_ox && g_was_oz == g_oz) {
        float mx;
        float mz;
        float len2;

        mx = cam->x - g_was_x;
        mz = cam->z - g_was_z;
        len2 = mx * mx + mz * mz;
        if (len2 > 1.0f) {
            float k;

            k = (float)g_chunk / df_sqrt(len2);
            g_aim_x += mx * k;
            g_aim_z += mz * k;
        }
    }
    g_was_x = cam->x;
    g_was_z = cam->z;
    g_was_ox = g_ox;
    g_was_oz = g_oz;
    g_was_known = 1;
    start = prof_now();
    budget = budget_ms > 0.0f ? (df_u32)df_iround(budget_ms * (float)prof_per_ms()) : 0u;
    for (;;) {
        if (g_filling < 0) {
            int cx;
            int cz;

            if (!next_missing(ccx, ccz, g_aim_x, g_aim_z, &cx, &cz)) {
                break;
            }
            s = free_slot();
            if (s < 0) {
                break;
            }
            start_fill(s, cx, cz);
        }
        fill_step();
        /* Uncalibrated, or no budget: one step a frame. */
        if (budget == 0u || prof_now() - start >= budget) {
            break;
        }
    }
    prof_end(PROF_STREAM);
}
