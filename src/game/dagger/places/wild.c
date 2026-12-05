#include "game/dagger/places/wild_internal.h"

/*
 * See wild.h and docs/streaming.md. A chunk is an RMB block's square.
 * Its land is terrain.c's: heights and tiles, drawn near as its tiles
 * and far as two by two quads under a picture of them. A location is
 * centred in its map pixel, flat at its level, the land easing to it
 * round it: the block whose corner falls in the chunk is read whole
 * into the chunk, raised to that level, and the land's cells under the
 * location are left to the blocks' own ground (a location of odd width
 * sits on half chunks, which are whole cells).
 */

const int wl_family[FAMILIES] = { TEX_DESERT, TEX_MOUNTAIN, TEX_WOODLAND, TEX_SWAMP };
Palette wl_pal;
int wl_winter;
Bsa *wl_blocks;
Bsa *wl_arch;
static int g_open;
static Sky g_sky;
static Soundscape g_scape;
static int g_season;
static int g_gates_open;
/* The climate whose sky and weather odds are on: the camera's pixel's, the last that had a family. */
static int g_climate;
static Level *g_level;

/*
 * A chunk, a step at a time, each a call: the stream checks its budget
 * between calls, so no step may be large (docs/streaming.md, A chunk's
 * contents). The repeated steps (meshes, tiles, pictures) do one piece
 * of real work a call and return 0 until none is left.
 */
enum {
    STEP_START,
    STEP_LAND,
    STEP_LIST,
    STEP_MESHES,
    STEP_BLOCK,
    STEP_TILES,
    STEP_NEAR,
    STEP_FAR,
    STEP_REST,
    STEP_FLORA,
    STEP_HOLD_FLATS,
    STEP_PICTURES,
    STEP_FLATS,
    STEP_DOORS
};

static int fill(void *user, int cx, int cz, StreamOut *out)
{
    Chunk *c;

    (void)user;
    if (out->step == STEP_START) {
        out->models_n = 0;
        out->near_n = 0;
        out->far_n = 0;
        if (cx < 0 || cz < 0 || cx >= WORLDMAP_W * WORLDMAP_BLOCKS || cz >= WORLDMAP_H * WORLDMAP_BLOCKS) {
            return 1;
        }
        if (!wl_start_chunk(cx, cz, out)) {
            return 1;
        }
        out->step = STEP_LAND;
        return 0;
    }
    c = (Chunk *)out->data;
    switch (out->step) {
    case STEP_LAND:
        /* Heights and tiles: a few hundred samples and the finer heights' reads. */
        terrain_chunk(&c->land, cx, cz, c->flats, c->nflats);
        out->step = c->has_block ? STEP_LIST : STEP_TILES;
        c->at = 0;
        return 0;
    case STEP_LIST:
        if (!wl_list_meshes(c)) {
            c->blk = 0;
            c->at = 0;
            out->step = STEP_TILES;
            return 0;
        }
        out->step = STEP_MESHES;
        return 0;
    case STEP_MESHES:
        if (wl_next_mesh(c)) {
            out->step = STEP_BLOCK;
        }
        return 0;
    case STEP_BLOCK:
        if (!wl_read_block(c, cx, cz)) {
            c->blk = 0;
        }
        c->at = 0;
        out->step = STEP_TILES;
        return 0;
    case STEP_TILES:
        if (wl_next_tile(c)) {
            out->step = STEP_NEAR;
        }
        return 0;
    case STEP_NEAR:
        wl_place_near(c, out);
        out->step = STEP_FAR;
        return 0;
    case STEP_FAR:
        wl_place_far(c, out);
        out->step = c->blk ? STEP_REST : STEP_FLORA;
        return 0;
    case STEP_REST:
        wl_place_rest(c, out);
        out->step = STEP_FLORA;
        return 0;
    case STEP_FLORA:
        wl_plan_flora(c, cx, cz);
        out->step = c->blk ? STEP_HOLD_FLATS : STEP_PICTURES;
        c->at = 0;
        return 0;
    case STEP_HOLD_FLATS:
        wl_hold_flats(c);
        c->at = 0;
        out->step = STEP_PICTURES;
        return 0;
    case STEP_PICTURES:
        if (wl_next_picture(c)) {
            out->step = STEP_FLATS;
        }
        return 0;
    case STEP_FLATS:
        wl_place_flats(c, out);
        wl_place_flora(c, out);
        /* A chunk with no block has no doors. */
        if (!c->blk) {
            return 1;
        }
        out->step = STEP_DOORS;
        return 0;
    default:
        wl_place_doors(c, out);
        /* A chunk may have started loading before the hour changed. Commit its current pose. */
        if (c->gate[g_gates_open]) {
            int i;

            for (i = c->rest; i < out->models_n; i++) {
                if (wl_gate_mesh_id(out->models[i].mesh->id)) { out->models[i].mesh = c->gate[g_gates_open]; }
            }
        }
        return 1;
    }
}

/* A chunk goes: its pictures let go (freed later, past the cap), its heap with all it owned. */
static void drop(void *user, int cx, int cz, void *data)
{
    Chunk *c;
    MemHeap *heap;
    int i;

    (void)user;
    (void)cx;
    (void)cz;
    c = (Chunk *)data;
    if (!c) {
        return;
    }
    for (i = 0; i < c->npics; i++) {
        wres_release((int)c->pics[i]);
    }
    for (i = 0; i < c->nfolk; i++) {
        wres_release((int)c->folk[i]);
    }
    wres_forget(c->far_slot);
    wres_forget(c->land_slot);
    heap = c->heap;
    mem_heap_delete(heap);
}

/* A chunk came or went: its lamps' pools and its neighbours' (light.c cuts them a few a frame). */
static void changed(void *user, int slot, int loaded)
{
    (void)user;
    light_stream_changed(slot, loaded);
}

static void shift(void *user, float dx, float dz)
{
    (void)user;
    light_stream_shift(dx, dz);
    people_shift(dx, dz);
}

/* The land's height (a town's level on a town) at world point (wx, wz), its towns eased in. */
float wild_ground(double wx, double wz)
{
    TerrainFlat flats[CHUNK_FLATS];
    int n;

    n = wl_gather_flats((int)(wx / (double)STREAM_CHUNK), (int)(wz / (double)STREAM_CHUNK), flats);
    return terrain_y(terrain_scaled(wx, wz, flats, n));
}

/* The sky and the weather's odds of climate, in the season: when it has a family (not the sea). */
static void set_climate(int climate)
{
    if (climate_family(climate) < 0 || !g_level) {
        return;
    }
    g_climate = climate;
    skyfile_open(climate, g_season, &g_sky);
    forecast_set(climate, g_season);
    g_level->sky = &g_sky;
    g_level->sky_serial++;
}

int wild_open(int px, int py, int radius, Level *level, float *x, float *y, float *z)
{
    /* The pixel's middle is the corner of its fifth chunk, east and north. */
    return wild_open_at((double)((px * WORLDMAP_BLOCKS + WORLDMAP_BLOCKS / 2) * STREAM_CHUNK),
                        (double)(((WORLDMAP_H - 1 - py) * WORLDMAP_BLOCKS + WORLDMAP_BLOCKS / 2)
                                 * STREAM_CHUNK),
                        radius, level, x, y, z);
}

/*
 * The two archives the stream reads its blocks from, and MAPS.BSA's keep,
 * closed: by wild_close, and by an open that fails once they are open,
 * under the heap they were opened in. A failed open used to leave them,
 * and travel_open then ended the temp heap they lived in: the next open's
 * exterior_keep closed MAPS.BSA through freed memory, a free into the
 * wrong heap once bsa_close gave the records back (docs/memory.md).
 */
static void close_archives(void)
{
    exterior_keep(0);
    bsa_close(wl_blocks);
    bsa_close(wl_arch);
    wl_blocks = 0;
    wl_arch = 0;
}

/* What wild_open_at had begun when a later step failed, ended in the order wild_close ends it. */
static void undo_open(void)
{
    wres_end();
    texture_cache_limit(0);
    close_archives();
}

int wild_open_at(double wx, double wz, int radius, Level *level, float *x, float *y, float *z)
{
    StreamSource src;
    int cx;
    int cz;
    int px;
    int py;
    df_u8 *pal_bytes;
    df_u32 pal_size;
    int climate;

    /* Once, not a frame: a cast will do. The world is all east and north of 0. */
    cx = wx > 0.0 ? (int)(wx / (double)STREAM_CHUNK) : 0;
    cz = wz > 0.0 ? (int)(wz / (double)STREAM_CHUNK) : 0;
    px = cx / WORLDMAP_BLOCKS;
    py = WORLDMAP_H - 1 - cz / WORLDMAP_BLOCKS;
    wild_close();
    dagger_bind_loaders();
    mem_zero(level, sizeof(Level));
    if (!worldmap_open()) {
        return 0;
    }
    pal_bytes = vfs_read(PAL_NAME, &pal_size);
    if (!pal_bytes || !loader_call("col", PAL_NAME, pal_bytes, pal_size, &wl_pal)) {
        log_text(LOG_ERROR, "wild: " PAL_NAME " did not read");
        return 0;
    }
    wl_blocks = bsa_open("BLOCKS.BSA");
    wl_arch = bsa_open("ARCH3D.BSA");
    if (!wl_blocks || !wl_arch) {
        log_text(LOG_ERROR, "wild: BLOCKS.BSA or ARCH3D.BSA did not open");
        close_archives();
        return 0;
    }
    /* Town after town of one region: MAPS.BSA open, the region's records read once. */
    exterior_keep(1);
    /* Files in texture.c's own heap, freed past a cap: never part of a picture's track. */
    texture_cache_limit(FILE_RAM);
    if (!wres_begin(&wl_pal, level)) {
        undo_open();
        return 0;
    }
    g_season = clock_season();
    wl_winter = g_season == CLOCK_WINTER;
    g_gates_open = wl_gates_open();
    level->palette = &wl_pal;
    level->streamed = 1;
    climate = worldmap_climate(px, py);
    g_level = level;
    g_climate = -1;
    /* The start's sky and weather odds; wild_update makes them follow the camera. */
    set_climate(climate);
    level->sky_serial = 0;
    sounds_scape(&g_scape, SCAPE_TOWN, 0);
    level->sound = &g_scape;
    level->scene.outdoor = 1;
    mem_zero(&src, sizeof(src));
    src.fill = fill;
    src.drop = drop;
    src.changed = changed;
    src.shift = shift;
    src.caps.models = CAP_MODELS;
    src.caps.sprites = CAP_SPRITES;
    src.caps.lights = CAP_LIGHTS;
    src.caps.emitters = CAP_EMITTERS;
    src.caps.usables = CAP_USABLES;
    src.caps.movers = CAP_MOVERS;
    /* The point's chunk is the origin: the point is its offset in it. */
    if (!stream_open(&level->scene, &src, radius, cx, cz)) {
        undo_open();
        return 0;
    }
    /* On the heap the stream's arrays are on; the decals in heaps of their own. */
    if (!light_stream_begin(&level->scene)) {
        log_text(LOG_WARN, "wild: the stream's lamps are unlit");
    }
    /* The townspeople, drawn from the scene (docs/entities.md). */
    people_begin(&level->scene);
    *x = (float)(wx - (double)cx * (double)STREAM_CHUNK);
    *y = wild_ground(wx, wz) + START_EYE;
    *z = (float)(wz - (double)cz * (double)STREAM_CHUNK);
    g_open = 1;
    log_print(LOG_INFO, "wild: open at pixel %d %d, climate %d, %s", px, py, climate,
              clock_season_name(g_season));
    return 1;
}

void wild_close(void)
{
    if (g_open) {
        people_end();
        light_stream_end();
        stream_close();
        undo_open();
    }
    g_open = 0;
    g_level = 0;
}

static void update_gates(void)
{
    int open = wl_gates_open();
    int s;

    if (open == g_gates_open) { return; }
    g_gates_open = open;
    for (s = 0; s < stream_slots(); s++) {
        int cx, cz, first, near, far, rest, i, changed_gate = 0;
        const Chunk *c;

        if (!stream_slot_chunk(s, &cx, &cz)) { continue; }
        c = (const Chunk *)stream_slot_data(s);
        if (!c || !c->gate[open]) { continue; }
        stream_slot_models(s, &first, &near, &far, &rest);
        first += near + far;
        for (i = first; i < first + rest; i++) {
            const Mesh *mesh = g_level->scene.models[i].mesh;

            if (mesh && wl_gate_mesh_id(mesh->id)) { changed_gate |= stream_replace_prop_mesh(i, c->gate[open]); }
        }
        if (changed_gate) { light_stream_changed(s, 1); }
    }
}

void wild_update(Camera *cam, float budget_ms)
{
    if (g_open) {
        int px;
        int py;
        int climate;
        df_u32 start;
        float left;

        /* The camera's pixel's climate: its sky and its weather's odds (docs/streaming.md, Climate). */
        wild_here(cam, &px, &py);
        climate = worldmap_climate(px, py);
        if (climate != g_climate) {
            set_climate(climate);
        }
        start = prof_now();
        update_gates();
        stream_update(cam, budget_ms);
        /*
         * The lamps' pools the chunks asked for, in what the budget has
         * left, a quarter of it at least so they are never starved.
         */
        left = prof_per_ms() ? budget_ms - (float)(prof_now() - start) / (float)prof_per_ms() : 0.0f;
        light_stream_service(left > budget_ms * 0.25f ? left : budget_ms * 0.25f);
        wres_trim(WRES_PICTURE_RAM);
    }
}

void wild_fill(Camera *cam)
{
    int k;

    if (g_open) { update_gates(); }
    for (k = 0; g_open && k < 4000 && (k == 0 || stream_missing(STREAM_RADIUS_MAX) > 0
                                       || light_stream_pending() > 0); k++) {
        stream_update(cam, 50.0f);
        light_stream_service(50.0f);
    }
    /* A town's people out on its streets before the first frame, not coming one a tick after it. */
    people_fill(cam);
}

int wild_location_at(double wx, double wz, int *region, int *index, double *ox, double *oz)
{
    TerrainFlat f;
    int px;
    int py;

    if (!g_open || wx < 0.0 || wz < 0.0) {
        return 0;
    }
    px = (int)(wx / (double)(STREAM_CHUNK * WORLDMAP_BLOCKS));
    py = WORLDMAP_H - 1 - (int)(wz / (double)(STREAM_CHUNK * WORLDMAP_BLOCKS));
    if (!worldmap_location(px, py, region, index) || !wl_town_flat(px, py, &f, 0)) {
        return 0;
    }
    /* Its own frame's origin: the corner of its block 0, 0, as start_chunk centres it. */
    *ox = f.x0;
    *oz = f.z0;
    return 1;
}

int wild_crowded(void)
{
    return g_open && (wres_full() || wres_crowded());
}

void wild_restart(Camera *cam)
{
    df_u32 had;
    int slots;
    int given;

    if (!g_open) {
        return;
    }
    wres_stats(&slots, 0, 0, 0, 0, &had);
    /* Every chunk first: their models point into the meshes' heap. */
    stream_reload();
    wres_meshes_reset();
    /*
     * No chunk and no mesh names a slot now: every picture nothing holds
     * gives its slot back (wres.h, Slots given back), before the radius
     * registers its own again. What the game and the townspeople hold
     * keeps its number.
     */
    given = wres_reclaim();
    wild_fill(cam);
    log_print(LOG_INFO, "wild: the meshes at %u KB of %u KB, the pictures at %d slots of %d, %d given back: "
              "read again for what is round the camera",
              (unsigned int)(had / 1024u), (unsigned int)(WRES_MESH_RAM / 1024u),
              slots, WRES_PICTURES, given);
}

int wild_town(double wx, double wz, double *x0, double *z0, double *x1, double *z1,
              int *blocks, int *climate, int *type)
{
    TerrainFlat f;
    const Dungeon *dun;
    int px;
    int py;

    if (!g_open || wx < 0.0 || wz < 0.0) {
        return 0;
    }
    px = (int)(wx / (double)(STREAM_CHUNK * WORLDMAP_BLOCKS));
    py = WORLDMAP_H - 1 - (int)(wz / (double)(STREAM_CHUNK * WORLDMAP_BLOCKS));
    if (!wl_town_flat(px, py, &f, &dun)) {
        return 0;
    }
    *x0 = f.x0;
    *z0 = f.z0;
    *x1 = f.x1;
    *z1 = f.z1;
    *blocks = (int)((f.x1 - f.x0) / STREAM_CHUNK) * (int)((f.z1 - f.z0) / STREAM_CHUNK);
    *climate = dun->climate;
    *type = worldmap_location_type(px, py);
    return 1;
}

/*
 * The town block's chunk under world point (wx, wz) and the point's automap cell there (row * WILD_CELLS + col, row 0 north), when the point is within a town's blocks and its chunk is
 * read; *in_town says whether it is within them at all. 0 otherwise.
 */
static const Chunk *town_cell(double wx, double wz, int *cell, int *in_town)
{
    double x0, z0, x1, z1;
    double bx;
    double bz;
    const Chunk *c;
    int blocks;
    int climate;
    int type;
    int col;
    int row;

    *in_town = wild_town(wx, wz, &x0, &z0, &x1, &z1, &blocks, &climate, &type) && wx >= x0 && wx < x1 && wz >= z0 && wz < z1;
    if (!*in_town) {
        return 0;
    }
    /* The block's corner, and the chunk that holds it (a block's corner is its chunk's). */
    bx = x0 + (double)((int)((wx - x0) / STREAM_CHUNK) * STREAM_CHUNK);
    bz = z0 + (double)((int)((wz - z0) / STREAM_CHUNK) * STREAM_CHUNK);
    c = (const Chunk *)stream_chunk_data((int)(bx / STREAM_CHUNK), (int)(bz / STREAM_CHUNK));
    if (!c || !c->nav) {
        return 0;
    }
    col = (int)((wx - bx) / WILD_CELL_UNITS);
    row = WILD_CELLS - 1 - (int)((wz - bz) / WILD_CELL_UNITS);
    col = col < 0 ? 0 : (col > WILD_CELLS - 1 ? WILD_CELLS - 1 : col);
    row = row < 0 ? 0 : (row > WILD_CELLS - 1 ? WILD_CELLS - 1 : row);
    *cell = row * WILD_CELLS + col;
    return c;
}

int wild_nav(double wx, double wz)
{
    const Chunk *c;
    int cell, in_town;

    c = town_cell(wx, wz, &cell, &in_town);
    return c ? c->nav[cell] : 0;
}

int wild_clear(double wx, double wz)
{
    const Chunk *c;
    int cell, in_town;

    c = town_cell(wx, wz, &cell, &in_town);
    return c && c->clear ? WILD_CLEAR_AT(c->clear, cell) : 0;
}

int wild_walkable(float x, float z)
{
    const Chunk *c;
    double wx, wz;
    int cell, in_town, row, col;

    stream_world(x, z, &wx, &wz);
    c = town_cell(wx, wz, &cell, &in_town);
    if (!in_town) { return 1; }
    /* A block still to be read: nowhere yet. */
    if (!c || !c->clear) { return 0; }
    /* pedestrian_spawn_spot_ok: the town's map clear there and its ground tile no water (ground_tile_at's low six bits not 0). Outside the walls the tiles are the grass put there. */
    row = cell / WILD_CELLS; col = cell % WILD_CELLS;
    return WILD_CLEAR_AT(c->clear, cell) && (c->tiles[WILD_CELL_TILE(row, col)] & WILD_TILE_RECORD) != WILD_TILE_WATER;
}

int wild_tile(double wx, double wz, float *ground)
{
    const Chunk *c;
    int cx;
    int cz;
    float lx;
    float lz;
    int col;
    int row;

    cx = (int)(wx / (double)STREAM_CHUNK);
    cz = (int)(wz / (double)STREAM_CHUNK);
    c = (wx < 0 || wz < 0) ? 0 : (const Chunk *)stream_chunk_data(cx, cz);
    if (!c) {
        return -1;
    }
    lx = (float)(wx - (double)cx * (double)STREAM_CHUNK);
    lz = (float)(wz - (double)cz * (double)STREAM_CHUNK);
    col = (int)(lx / (float)TERRAIN_TILE);
    /* Row 0 is the north edge, as an RMB block has its tiles. */
    row = TERRAIN_TILES - 1 - (int)(lz / (float)TERRAIN_TILE);
    col = col < 0 ? 0 : (col > TERRAIN_TILES - 1 ? TERRAIN_TILES - 1 : col);
    row = row < 0 ? 0 : (row > TERRAIN_TILES - 1 ? TERRAIN_TILES - 1 : row);
    if (ground) {
        *ground = terrain_height_in(&c->land, lx, lz);
    }
    return (int)(c->has_block ? c->tiles[row * TERRAIN_TILES + col] : c->land.tiles[row * TERRAIN_TILES + col]) & WILD_TILE_RECORD;
}

int wild_outside(double wx, double wz)
{
    double x0, z0, x1, z1;
    double bx, bz;
    const Chunk *c;
    int blocks, climate, type, col, row;

    if (!wild_town(wx, wz, &x0, &z0, &x1, &z1, &blocks, &climate, &type)
        || wx < x0 || wx >= x1 || wz < z0 || wz >= z1) {
        return 0;
    }
    bx = x0 + (double)((int)((wx - x0) / STREAM_CHUNK) * STREAM_CHUNK);
    bz = z0 + (double)((int)((wz - z0) / STREAM_CHUNK) * STREAM_CHUNK);
    c = (const Chunk *)stream_chunk_data((int)(bx / STREAM_CHUNK), (int)(bz / STREAM_CHUNK));
    if (!c || !c->nav) {
        return 0;
    }
    /* A ground tile is 4 cells of 64 units on a side. */
    col = (int)((wx - bx) / 256.0);
    row = 15 - (int)((wz - bz) / 256.0);
    col = col < 0 ? 0 : (col > 15 ? 15 : col);
    row = row < 0 ? 0 : (row > 15 ? 15 : row);
    return c->outside[row * 16 + col];
}

/* The nearest of the loaded blocks' temples (pyre 0) or burning stakes (pyre 1) to wx, wz within reach, its world point; 0 when none. */
static int block_point_near(int pyre, double wx, double wz, double reach, double *bx, double *bz)
{
    double best = reach * reach;
    int s, found = 0;

    if (!g_open) { return 0; }
    for (s = 0; s < stream_slots(); s++) {
        const Chunk *c;
        double x, z, dx, dz;
        float px, pz;
        int cx, cz;

        if (!stream_slot_chunk(s, &cx, &cz)) { continue; }
        /* The slot's own data: a search by its chunk was every slot again, each slot of every frame in a town. */
        c = (const Chunk *)stream_slot_data(s);
        if (!c || !c->has_block || !(pyre ? c->pyre_found : c->bell_found)) { continue; }
        px = pyre ? c->pyre_x : c->bell_x;
        pz = pyre ? c->pyre_z : c->bell_z;
        /* The block's frame to the chunk's, as its models are placed (wl_place_rest), then to the world's. */
        x = (double)cx * (double)STREAM_CHUNK + (double)(px + c->bx);
        z = (double)cz * (double)STREAM_CHUNK + (double)(pz + c->bz);
        dx = x - wx; dz = z - wz;
        if (dx * dx + dz * dz < best) { best = dx * dx + dz * dz; *bx = x; *bz = z; found = 1; }
    }
    return found;
}

int wild_bell_near(double wx, double wz, double reach, double *bx, double *bz) { return block_point_near(0, wx, wz, reach, bx, bz); }
int wild_pyre_near(double wx, double wz, double reach, double *bx, double *bz) { return block_point_near(1, wx, wz, reach, bx, bz); }

int wild_season_turned(void)
{
    return g_open && clock_season() != g_season;
}

void wild_reseason(Camera *cam)
{
    int k;

    if (!g_open) {
        return;
    }
    g_season = clock_season();
    wl_winter = g_season == CLOCK_WINTER;
    /* The meshes of the other season are another cache (wres_meshes); the land's tiles take it when made. */
    k = g_climate;
    g_climate = -1;
    set_climate(k);
    stream_reload();
    /* The ground round the camera before the next frame: the rest comes as it does on a walk. */
    wild_fill(cam);
    log_print(LOG_INFO, "wild: the season turned to %s, the chunks loaded again",
              clock_season_name(g_season));
}

void wild_here(const Camera *cam, int *px, int *py)
{
    int cx;
    int cz;

    stream_chunk_at(cam, &cx, &cz);
    *px = cx >= 0 ? cx / WORLDMAP_BLOCKS : -1;
    *py = cz >= 0 ? WORLDMAP_H - 1 - cz / WORLDMAP_BLOCKS : -1;
}

int wild_model_building(int model, int *block, int *record)
{
    df_u32 tag;

    tag = stream_model_tag(model);
    if (!(tag & WILD_TAG_BUILDING)) {
        return 0;
    }
    if (block) {
        *block = (int)((tag >> WILD_TAG_BLOCK_SHIFT) & WILD_TAG_FIELD);
    }
    if (record) {
        *record = (int)(tag & WILD_TAG_FIELD);
    }
    return 1;
}

/* ---- The towns' mood (wild.h, docs/game-events.md 7.1) ---- */

static TownMoodFn g_mood;
static unsigned g_mood_serial;

void wild_set_mood(TownMoodFn fn) { g_mood = fn; g_mood_serial++; }

int wild_mood(int region, int index, TownMood *out)
{
    mem_zero(out, sizeof(*out));
    if (!g_mood || !g_mood(region, index, out)) { mem_zero(out, sizeof(*out)); return 0; }
    return 1;
}

void wild_mood_changed(void) { g_mood_serial++; }
unsigned wild_mood_serial(void) { return g_mood_serial; }
