/*
 * The engine's streamed world (docs/world.md): the land, the picture
 * pool and the world session, over a made-up game: rolling land with a
 * sea, one flat, tile pictures drawn in memory, flora on grass, and a
 * game part that counts what it is given. No game's data, no card (the
 * host's fake one, host_card.c).
 */
#include "check_util.h"

#include "engine/core/mem.h"
#include "engine/gfx/camera.h"
#include "engine/scene/stream.h"
#include "engine/world/land.h"
#include "engine/world/picpool.h"
#include "engine/world/world.h"

#include <stdio.h>
#include <string.h>

/* The made-up land: waves this tall over this many units, about this height, the sea at 0 and the shore up to SHORE. */
#define HILL 900.0
#define HILL_X 9000.0
#define HILL_Z 7000.0
#define RIDGE 300.0
#define RIDGE_X 2500.0
#define BASE 250.0
#define SHORE 60.0f
#define RAGGED 20.0f
/* Its one flat: this rectangle (chunk 5, 5 and the next east), level with the land's mean over it. */
#define FLAT_X0 (5.0 * STREAM_CHUNK)
#define FLAT_Z0 (5.0 * STREAM_CHUNK)
#define FLAT_X1 (7.0 * STREAM_CHUNK)
#define FLAT_Z1 (6.0 * STREAM_CHUNK)
/* Tile pictures: a key a record, a wall this many texels a side. Plants: keys from PLANT_KEY, this wide and tall, every PLANT_ODDS-th grass tile. */
#define TILE_SIDE 64
#define PLANT_KEY 1000u
#define PLANT_KINDS 4
#define PLANT_W 32
#define PLANT_H 64
#define PLANT_ODDS 3
#define FLORA_CAP 40
/* A made-up picture is one colour: this index past 0 for its key (index 0 never drawn, so a far texel of 0 is one no tile gave). */
#define MADE_COLOURS 200u
#define MADE_INDEX(key) ((df_u8)(1u + (key) % MADE_COLOURS))
/* A wall of several frames: its key, how many, each one's ms. */
#define FRAMES_KEY 77u
#define FRAMES 3
#define FRAME_MS 100
/* A key nothing in the made-up world asks for: a slot registered and never held, for the restart to give back. */
#define UNUSED_KEY 5000u
/* The far ground's world: one flat over the south-west cell of chunk FAR_C, FAR_C, rock only under it, grass elsewhere. */
#define FAR_C 10
#define FAR_X0 ((double)FAR_C * STREAM_CHUNK)
#define FAR_Z0 ((double)FAR_C * STREAM_CHUNK)
#define FAR_X1 (FAR_X0 + LAND_CELL)
#define FAR_Z1 (FAR_Z0 + LAND_CELL)
#define CELL_SIDE_TILES (LAND_TILES / LAND_CELLS)
#define FAR_RADIUS 1
#define FAR_CHUNKS ((2 * FAR_RADIUS + 1) * (2 * FAR_RADIUS + 1))
/* The world opened on chunk START, START: far from the corner, so the radius is all in it. */
#define START 10
#define RADIUS 2
/* A walk east that moves the origin: more chunks than STREAM_REBASE. */
#define WALK_CHUNKS (STREAM_REBASE + 3)

static double sinx(double x)
{
    /* A sine of our own, good to a few parts in a million over the land's range: no libm. */
    double t, t2;
    const double pi = 3.14159265358979323846;
    int k;

    k = (int)(x / (2.0 * pi));
    x -= (double)k * 2.0 * pi;
    if (x > pi) { x -= 2.0 * pi; }
    if (x < -pi) { x += 2.0 * pi; }
    t = x;
    t2 = x * x;
    return t * (1.0 - t2 / 6.0 * (1.0 - t2 / 20.0 * (1.0 - t2 / 42.0 * (1.0 - t2 / 72.0 * (1.0 - t2 / 110.0)))));
}

static float made_height(void *user, double wx, double wz)
{
    (void)user;
    return (float)(BASE + HILL * sinx(wx / HILL_X) * sinx(wz / HILL_Z + 1.0) + RIDGE * sinx(wx / RIDGE_X));
}

static df_u32 made_tile_key(void *user, int cx, int cz, int record)
{
    (void)user;
    (void)cx;
    (void)cz;
    return (df_u32)record;
}

static int made_flats(void *user, int cx, int cz, LandFlat *out, int cap)
{
    static LandRules rules;

    (void)user;
    if (cap < 1 || cx < 4 || cx > 7 || cz < 4 || cz > 6) {
        return 0;
    }
    rules.height = made_height;
    out[0].x0 = FLAT_X0;
    out[0].z0 = FLAT_Z0;
    out[0].x1 = FLAT_X1;
    out[0].z1 = FLAT_Z1;
    out[0].y = land_level(&rules, FLAT_X0, FLAT_Z0, FLAT_X1, FLAT_Z1);
    return 1;
}

static int made_plant(void *user, int tx, int tz, int tile, float y, float slope, df_u32 *key, int *rank)
{
    df_u32 h = land_hash(tx, tz, 77u);

    (void)user;
    (void)y;
    (void)slope;
    if ((tile & LAND_RECORD) != LAND_GRASS || h % PLANT_ODDS) {
        return 0;
    }
    *key = PLANT_KEY + (h >> 8) % PLANT_KINDS;
    *rank = (int)(h >> 24);
    return 1;
}

/* The game's part: a counter of its own in the chunk's heap, two steps long. */
static int g_fills, g_drops, g_shifts, g_changed_in;
typedef struct MadePart { int cx, cz; } MadePart;

static int made_fill(void *user, StreamOut *out, WorldChunk *chunk)
{
    (void)user;
    (void)out;
    if (chunk->step == 0) {
        MemHeap *was = mem_heap_use(chunk->heap);
        MadePart *p = (MadePart *)mem_alloc(sizeof(MadePart));

        mem_heap_use(was);
        if (p) { p->cx = chunk->cx; p->cz = chunk->cz; }
        chunk->data = p;
        chunk->step = 1;
        return 0;
    }
    g_fills++;
    return 1;
}

static void made_drop(void *user, WorldChunk *chunk) { (void)user; g_drops += chunk->data != 0; }
static void made_shift(void *user, float dx, float dz) { (void)user; (void)dx; (void)dz; g_shifts++; }
static void made_changed(void *user, int slot, int loaded) { (void)user; (void)slot; g_changed_in += loaded; }

/*
 * The game's restart: how often, what the pool held then (every chunk
 * dropped: nothing), and whether g_unused's slot still named UNUSED_KEY
 * (the slots not yet given back).
 */
static int g_restarts, g_restart_held, g_restart_named, g_unused = -1;
static void made_restart(void *user)
{
    df_u32 key;

    (void)user;
    g_restarts++;
    picpool_stats(0, 0, 0, &g_restart_held);
    g_restart_named = g_unused >= 0 && picpool_key(g_unused, &key, 0) && key == UNUSED_KEY;
}

/* Pictures drawn in memory: a wall of one colour a record, a plant padded in the corner of its square. */
static int g_decodes;
/* Bit k: frame k of a wall was decoded. */
static unsigned int g_frames_read;
static Image *made_decode(void *user, df_u32 key, int use, int frame)
{
    Image *img = (Image *)mem_alloc(sizeof(Image));
    int w = use == PICPOOL_SPRITE ? PLANT_W : TILE_SIDE, h = use == PICPOOL_SPRITE ? PLANT_H : TILE_SIDE, side = TILE_SIDE, i;
    df_u8 *index, *pot;

    (void)user;
    g_frames_read |= 1u << frame;
    index = (df_u8 *)mem_alloc((df_u32)(w * h));
    pot = (df_u8 *)mem_alloc((df_u32)(side * side));
    if (!img || !index || !pot) {
        return 0;
    }
    mem_zero(img, sizeof(Image));
    mem_zero(pot, (df_u32)(side * side));
    for (i = 0; i < w * h; i++) {
        index[i] = MADE_INDEX(key);
    }
    for (i = 0; i < h; i++) {
        mem_copy(pot + i * side, index + i * w, (df_u32)w);
    }
    img->width = w;
    img->height = h;
    img->pot_w = img->pot_h = side;
    img->span_w = w;
    img->span_h = h;
    img->index = index;
    img->pot = pot;
    g_decodes++;
    return img;
}

/* FRAMES_KEY is a wall of FRAMES frames, every other picture still. */
static int made_frames(void *user, df_u32 key, int *ms)
{
    (void)user;
    if (key != FRAMES_KEY) {
        return 1;
    }
    *ms = FRAME_MS;
    return FRAMES;
}

static void check_land(void)
{
    LandRules r;
    LandChunk a, b;
    LandFlat flat;
    LandRing rings[LAND_RINGS];
    df_u8 table[LAND_MARCH];
    int j, i, all_rings, k;
    double fx, fz;

    mem_zero(&r, sizeof(r));
    r.height = made_height;
    r.shore_y = SHORE;
    r.shore_ragged = RAGGED;
    check_expect(check_near(land_y(&r, 12345.0, 6789.0, 0, 0), made_height(0, 12345.0, 6789.0), 0.001f), "land: the land's y is the game's height");
    made_flats(0, 5, 5, &flat, 1);
    fx = (FLAT_X0 + FLAT_X1) * 0.5;
    fz = (FLAT_Z0 + FLAT_Z1) * 0.5;
    check_expect(check_near(land_y(&r, fx, fz, &flat, 1), flat.y, 0.01f), "land: a flat is its level on it");
    check_expect(check_near(land_y(&r, FLAT_X1 + LAND_BLEND + 10.0, fz, &flat, 1), made_height(0, FLAT_X1 + LAND_BLEND + 10.0, fz), 0.001f),
                 "land: past its blend a flat leaves the land alone");
    /* Two chunks side by side agree on their shared edge. */
    land_chunk(&a, &r, 3, 4, 0, 0);
    land_chunk(&b, &r, 4, 4, 0, 0);
    for (j = 0; j <= LAND_CELLS; j++) {
        check_expect(check_near(a.y[j][LAND_CELLS], b.y[j][0], 0.001f), "land: neighbours share their edge's heights");
    }
    check_expect(check_near(land_height_in(&a, 0.0f, 0.0f), a.y[0][0], 0.001f) && check_near(land_height_in(&a, (float)LAND_CELL, (float)LAND_CELL), a.y[1][1], 0.001f),
                 "land: a point's height is the grid's at its corners");
    /* No marching table: a tile is its corners' mean material. */
    all_rings = 1;
    for (i = 0; i < LAND_TILES * LAND_TILES; i++) {
        all_rings &= a.tiles[i] < LAND_MATERIALS;
    }
    check_expect(all_rings, "land: with no table, a tile is a material's record");
    /* A table of a tile set's records: every tile is one of them. */
    for (k = 0; k < LAND_RINGS; k++) {
        rings[k].start = k;
        rings[k].end = k + 1 < LAND_RINGS ? k + 1 : k;
        rings[k].shape = 10 + k * 4;
        rings[k].saddle = 40 + k;
        rings[k].reverse = k & 1;
    }
    land_march(table, rings);
    check_expect(table[0] == 0 && table[LAND_SHAPES - 1] == 1 && (table[1] & LAND_RECORD) == 10 && (table[LAND_SHAPES + 6] & LAND_RECORD) == 41,
                 "land: the marching table names the set's records");
    r.march = table;
    land_chunk(&b, &r, 3, 4, 0, 0);
    for (i = 0, all_rings = 1; i < LAND_TILES * LAND_TILES; i++) {
        int rec = b.tiles[i] & LAND_RECORD;

        all_rings &= rec < LAND_RINGS || (rec >= 10 && rec < 10 + 4 * LAND_RINGS) || (rec >= 40 && rec < 40 + LAND_RINGS);
    }
    check_expect(all_rings, "land: a marched tile is one of the set's");
    /* The sea: water at or under it, by the engine's rule. */
    check_expect(land_material(&r, 1, 1, -5.0f) == LAND_WATER && land_material(&r, 1, 1, SHORE - RAGGED - 1.0f) == LAND_SHORE,
                 "land: water under the sea, shore along it");
}

static int slot_counting(int record, void *user)
{
    (*(int *)user)++;
    return record;
}

static void check_land_meshes(void)
{
    LandRules r;
    LandChunk t;
    LandFlat flat;
    MemHeap *heap = mem_heap_new(), *was;
    Mesh *near_m, *far_m;
    int asked = 0, i, k, ok = 1;

    mem_zero(&r, sizeof(r));
    r.height = made_height;
    r.shore_y = SHORE;
    was = mem_heap_use(heap);
    land_chunk(&t, &r, 2, 2, 0, 0);
    near_m = land_near_mesh(&t, slot_counting, &asked);
    far_m = land_far_mesh(&t, 7, WORLD_FAR_SIDE);
    check_expect(near_m && near_m->ntris >= 2 && asked > 0, "land: a chunk's near ground is a mesh of its tiles");
    for (i = 0; near_m && i < near_m->ntris; i++) {
        for (k = 0; k < 3; k++) {
            float h = land_height_in(&t, near_m->tris[i].x[k], near_m->tris[i].z[k]);

            ok &= check_near(near_m->tris[i].y[k], h, 0.5f);
        }
    }
    check_expect(ok, "land: the near ground stands on the land's heights");
    check_expect(far_m && far_m->ntris >= 8 && far_m->tris[0].slot == 7, "land: the far ground is quads and skirts under its picture");
    /* A chunk wholly under a flat has no ground of its own. */
    flat.x0 = 2.0 * STREAM_CHUNK - 1.0;
    flat.z0 = 2.0 * STREAM_CHUNK - 1.0;
    flat.x1 = 3.0 * STREAM_CHUNK + 1.0;
    flat.z1 = 3.0 * STREAM_CHUNK + 1.0;
    flat.y = 100.0f;
    land_chunk(&t, &r, 2, 2, &flat, 1);
    check_expect(t.covered == 0xffffu && !land_near_mesh(&t, slot_counting, &asked) && !land_far_mesh(&t, 7, WORLD_FAR_SIDE),
                 "land: a chunk under a flat leaves its ground to the game");
    mem_heap_use(was);
    mem_heap_delete(heap);
}

static void check_pool(void)
{
    Level level;
    PicSource src;
    const Image *img;
    int a, b, c, f, n = 0, given, held, read;
    df_u32 key;
    int use;

    mem_zero(&level, sizeof(level));
    mem_zero(&src, sizeof(src));
    src.decode = made_decode;
    src.frames = made_frames;
    check_expect(picpool_begin(&src, &level) && level.images != 0, "picpool: a pool takes the level's picture arrays");
    a = picpool_slot(5u, PICPOOL_WALL);
    b = picpool_slot(5u, PICPOOL_SPRITE);
    c = picpool_slot(5u, PICPOOL_WALL);
    check_expect(a >= 0 && b >= 0 && a != b && a == c && level.cutout[b] == 1 && level.cutout[a] == 0, "picpool: a key and a use is one slot");
    check_expect(picpool_key(b, &key, &use) && key == 5u && use == PICPOOL_SPRITE, "picpool: a slot's key comes back");
    picpool_hold(a);
    while (picpool_load(a)) { n++; }
    check_expect(n >= 2 && picpool_image(a) && level.images[a] == picpool_image(a) && check_near(picpool_density(a), PICPOOL_WALL_DENSITY, 0.0001f),
                 "picpool: a picture is read in pieces, its density the wall's");
    check_expect(picpool_acquire(b) && picpool_image(b)->width == PLANT_W, "picpool: acquired whole at once");
    picpool_release(a);
    picpool_trim(0);
    check_expect(!picpool_image(a) && picpool_image(b), "picpool: past the cap the picture nothing holds is freed, a held one stays");
    picpool_release(b);
    given = picpool_reclaim();
    check_expect(given == 2 && level.nimages == 0, "picpool: slots nothing holds are given back");

    /*
     * A wall of several frames: at its frame 0's read, a run of slots past
     * the last used one, held as frame 0 is; each frame read in turn; the
     * draw told where they are (Image.wall_frames); released and given
     * back with frame 0.
     */
    g_frames_read = 0;
    f = picpool_slot(FRAMES_KEY, PICPOOL_WALL);
    read = picpool_acquire(f);
    img = picpool_image(f);
    picpool_stats(0, 0, 0, &held);
    check_expect(read && img && img->wall_frames == FRAMES && img->wall_first > f && img->wall_ms == FRAME_MS
                 && level.nimages == img->wall_first + FRAMES - 1 && picpool_image(img->wall_first) && picpool_image(img->wall_first + FRAMES - 2),
                 "picpool: a wall of several frames takes a run of slots past the last used one, each frame read");
    check_expect(held == FRAMES && g_frames_read == (1u << FRAMES) - 1u, "picpool: a wall's frames are held with its frame 0, every frame decoded");
    picpool_release(f);
    picpool_stats(0, 0, 0, &held);
    given = picpool_reclaim();
    check_expect(held == 0 && given == FRAMES && level.nimages == 0, "picpool: a wall's frames are released and given back with its frame 0");
    picpool_end();
    check_expect(!picpool_active(), "picpool: ended");
}

static void check_world(void)
{
    static Level level;
    static Palette pal;
    WorldSource src;
    PicSource pics;
    Camera cam;
    float x, z, y;
    int chunks, flora, pictures, k, i, ok, cx, cz;
    df_u32 key;
    double wx = (double)START * STREAM_CHUNK + 100.0, wz = (double)START * STREAM_CHUNK + 100.0;

    for (i = 0; i < 256; i++) {
        pal.r[i] = pal.g[i] = pal.b[i] = (df_u8)i;
    }
    mem_zero(&level, sizeof(level));
    level.palette = &pal;
    mem_zero(&src, sizeof(src));
    src.land.height = made_height;
    src.land.shore_y = SHORE;
    src.land.shore_ragged = RAGGED;
    src.tile_key = made_tile_key;
    src.flats = made_flats;
    src.plant = made_plant;
    src.fill = made_fill;
    src.drop = made_drop;
    src.shift = made_shift;
    src.changed = made_changed;
    src.restart = made_restart;
    src.flora_max = FLORA_CAP;
    src.flora_sight = 3072.0f;
    src.flora_clear = 1024.0f;
    src.flora_steep = 1.2f;
    mem_zero(&pics, sizeof(pics));
    pics.decode = made_decode;
    g_fills = g_drops = g_shifts = g_changed_in = 0;
    check_expect(world_open(&src, &pics, &level, wx, wz, RADIUS, &x, &z) && level.streamed == 1, "world: open");
    y = world_ground(wx, wz);
    camera_set(&cam, x, y + 64.0f, z, 0.0f, 0.0f);
    world_fill(&cam);
    world_stats(&chunks, &flora, &pictures);
    check_expect(chunks == (2 * RADIUS + 1) * (2 * RADIUS + 1), "world: the radius is loaded");
    check_expect(g_fills == chunks && g_changed_in == chunks, "world: the game's part ran on every chunk, after the engine's");
    check_expect(flora > 0 && flora <= chunks * FLORA_CAP && pictures > 0, "world: flora stands, held with the tile pictures");
    check_expect(check_near(y, made_height(0, wx, wz), 0.001f), "world: the ground away from a flat is the land's");
    stream_chunk_at(&cam, &cx, &cz);
    check_expect(cx == START && cz == START && world_land(START, START) && world_chunk_data(START, START)
                 && ((MadePart *)world_chunk_data(START, START))->cx == START, "world: a loaded chunk's land and the game's data");
    {
        float g;
        int tile = world_tile(wx, wz, &g);

        const LandChunk *land = world_land(START, START);

        /* The tile's height is the drawn ground's: bilinear in the chunk's grid, not the land's exact height between its corners. */
        check_expect(tile >= 0 && land && tile == land_tile_in(land, (float)(wx - START * STREAM_CHUNK), (float)(wz - START * STREAM_CHUNK))
                     && check_near(g, land_height_in(land, (float)(wx - START * STREAM_CHUNK), (float)(wz - START * STREAM_CHUNK)), 0.001f),
                     "world: the tile under a point and its height");
    }
    check_expect(world_tile(wx + 20.0 * STREAM_CHUNK, wz, &y) == -1, "world: no tile where no chunk is loaded");
    /* On the flat the ground is its level. */
    {
        LandFlat flat;

        made_flats(0, 5, 5, &flat, 1);
        check_expect(check_near(world_ground((FLAT_X0 + FLAT_X1) * 0.5, (FLAT_Z0 + FLAT_Z1) * 0.5), flat.y, 0.01f), "world: on a flat its level");
    }
    /* Every loaded slot names its chunk's land. */
    for (ok = 1, k = 0; k < stream_slots(); k++) {
        int fcx, fcz;

        if (stream_slot_chunk(k, &fcx, &fcz) && stream_slot_data(k)) {
            const LandChunk *land = world_land(fcx, fcz);

            ok &= land != 0;
        }
    }
    check_expect(ok, "world: every loaded slot's chunk has its land");
    /* A walk east, past the origin's rebase: the game is told, the radius follows. */
    for (k = 0; k < WALK_CHUNKS; k++) {
        cam.x += (float)STREAM_CHUNK;
        world_update(&cam, 1000.0f);
        world_fill(&cam);
    }
    world_stats(&chunks, &flora, &pictures);
    stream_chunk_at(&cam, &cx, &cz);
    /* The radius round the camera is in; a ring past it may still be, kept until it is STREAM_KEEP rings out. */
    check_expect(g_shifts >= 1 && cx == START + WALK_CHUNKS && stream_missing(RADIUS) == 0 && chunks >= (2 * RADIUS + 1) * (2 * RADIUS + 1)
                 && chunks <= (2 * (RADIUS + STREAM_KEEP) + 1) * (2 * (RADIUS + STREAM_KEEP) + 1) && g_drops > 0,
                 "world: walked east, the origin moved and the radius loaded round the camera");
    {
        double here_x, here_z;

        stream_world(cam.x, cam.z, &here_x, &here_z);
        check_expect(check_near((float)(here_x - (wx + (double)WALK_CHUNKS * STREAM_CHUNK)), 0.0f, 1.0f), "world: the camera's world point is kept across the rebase");
    }
    world_reload(&cam);
    world_stats(&chunks, 0, 0);
    check_expect(stream_missing(RADIUS) == 0 && chunks >= (2 * RADIUS + 1) * (2 * RADIUS + 1), "world: reloaded whole");
    /*
     * A restart: a slot nothing holds (registered, never read) is given
     * back; the game is told once every chunk has let go and before the
     * slots go; every picture is read again (reclaim frees what nothing
     * holds, and the radius holds them again).
     */
    g_unused = picpool_slot(UNUSED_KEY, PICPOOL_WALL);
    g_restarts = 0;
    k = g_decodes;
    world_restart(&cam);
    world_stats(&chunks, 0, 0);
    check_expect(stream_missing(RADIUS) == 0 && chunks >= (2 * RADIUS + 1) * (2 * RADIUS + 1) && g_decodes > k, "world: restarted, its pictures read again");
    check_expect(g_restarts == 1 && g_restart_held == 0 && g_restart_named, "world: the game's restart comes after every chunk let go and before the slots are given back");
    check_expect(g_unused >= 0 && (!picpool_key(g_unused, &key, 0) || key != UNUSED_KEY), "world: a restart gives back a slot nothing holds");
    g_unused = -1;
    i = g_drops;
    world_close();
    check_expect(!world_active() && !picpool_active() && !stream_active() && g_drops > i, "world: closed, every chunk's part dropped");
}

/* The far ground's world: its flat, given to the chunks round it (the land eases into it there). */
static int far_flats(void *user, int cx, int cz, LandFlat *out, int cap)
{
    (void)user;
    if (cap < 1 || cx < FAR_C - 1 || cx > FAR_C + 1 || cz < FAR_C - 1 || cz > FAR_C + 1) {
        return 0;
    }
    out[0].x0 = FAR_X0;
    out[0].z0 = FAR_Z0;
    out[0].x1 = FAR_X1;
    out[0].z1 = FAR_Z1;
    out[0].y = (float)BASE;
    return 1;
}

/* Rock at the corners of the flat's cell, grass elsewhere: a whole tile of rock only under the flat (a tile is its corners' mean). */
static int far_material(void *user, int tx, int tz, float y)
{
    int x0 = FAR_C * LAND_TILES, z0 = FAR_C * LAND_TILES;

    (void)user;
    (void)y;
    return tx >= x0 && tx <= x0 + CELL_SIDE_TILES && tz >= z0 && tz <= z0 + CELL_SIDE_TILES ? LAND_ROCK : LAND_GRASS;
}

/*
 * The far ground over a flat's edge: the flat covers one cell of a chunk,
 * whose rock tiles the near ground never asks for, and the far picture
 * still bakes them (a far quad over the flat's edge shows them). Every
 * far picture's texels come from its tiles: none is 0, which no made-up
 * picture has, and the rock is among them. Before 2026-12-15 the covered
 * tiles were never read and baked black. No palette: each texel is the
 * middle of its tile's own picture, its index exactly (through a palette
 * mip_nearest's 5-bit cells would make the made-up greys one).
 */
static void check_far_ground(void)
{
    static Level level;
    WorldSource src;
    PicSource pics;
    Camera cam;
    const LandChunk *land;
    float x, z;
    int i, t, far = 0, rock_tiles = 0, zero = 0, rock_texels = 0;
    double wx = FAR_X0 + 0.5 * STREAM_CHUNK, wz = FAR_Z0 + 0.5 * STREAM_CHUNK;

    mem_zero(&level, sizeof(level));
    mem_zero(&src, sizeof(src));
    src.land.height = made_height;
    src.land.material = far_material;
    src.tile_key = made_tile_key;
    src.flats = far_flats;
    mem_zero(&pics, sizeof(pics));
    pics.decode = made_decode;
    check_expect(world_open(&src, &pics, &level, wx, wz, FAR_RADIUS, &x, &z), "far ground: open");
    camera_set(&cam, x, world_ground(wx, wz) + 64.0f, z, 0.0f, 0.0f);
    world_fill(&cam);
    land = world_land(FAR_C, FAR_C);
    for (t = 0; land && t < LAND_TILES * LAND_TILES; t++) {
        rock_tiles += (land->tiles[t] & LAND_RECORD) == LAND_ROCK;
    }
    check_expect(land && land->covered == 1u && rock_tiles == CELL_SIDE_TILES * CELL_SIDE_TILES, "far ground: the flat covers one cell, its tiles the only rock");
    for (i = 0; i < level.nimages; i++) {
        const Image *img = level.images[i];

        if (!img || img->width != WORLD_FAR_SIDE || img->height != WORLD_FAR_SIDE) {
            continue;
        }
        far++;
        for (t = 0; t < WORLD_FAR_SIDE * WORLD_FAR_SIDE; t++) {
            zero += img->index[t] == 0;
            rock_texels += img->index[t] == MADE_INDEX(LAND_ROCK);
        }
    }
    check_expect(far == FAR_CHUNKS && zero == 0 && rock_texels == CELL_SIDE_TILES * CELL_SIDE_TILES * WORLD_FAR_TILE * WORLD_FAR_TILE,
                 "far ground: every far picture is baked from its tiles' pictures, a covered cell's too");
    world_close();
}

void check_openworld(void)
{
    check_land();
    check_land_meshes();
    check_pool();
    check_world();
    check_far_ground();
}
