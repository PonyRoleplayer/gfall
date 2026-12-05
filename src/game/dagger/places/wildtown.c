#include "game/dagger/places/wild_internal.h"
#include "game/dagger/tables/buildingtypes.h"

/*
 * A town's block on a chunk (split from wild.c on 2026-11-29): the location's record and size, the block's bytes, its walking cells, the gates' meshes by the hour, and the block's
 * steps one a frame: its meshes, its pictures, its flats, its lamps, its doors (docs/streaming.md, the chunk's steps in order; each step keeps its budget's comment with it).
 */
static DunEnt g_dun[DUN_CACHE];
static int g_dun_stamp;

int wl_family_index(int family)
{
    int f;

    for (f = 0; f < FAMILIES && wl_family[f] != family; f++) {
    }
    return f;
}

/* A location's record, read once while it is among the last DUN_CACHE met: its cache entry. */
static DunEnt *location(int region, int index)
{
    int i;
    int old;

    old = 0;
    for (i = 0; i < DUN_CACHE; i++) {
        if (g_dun[i].stamp && g_dun[i].region == region && g_dun[i].index == index) {
            g_dun[i].stamp = ++g_dun_stamp;
            return &g_dun[i];
        }
        if (g_dun[i].stamp < g_dun[old].stamp) {
            old = i;
        }
    }
    {
        MemHeap *scratch;
        MemHeap *was;
        int ok;

        /* The region's files it reads are megabytes: in a heap of their own, gone when it returns. */
        scratch = mem_heap_new();
        was = mem_heap_use(scratch);
        ok = scratch && exterior_load_at(region, index, &g_dun[old].dun);
        mem_heap_use(was);
        mem_heap_delete(scratch);
        if (!ok) {
            g_dun[old].stamp = 0;
            return 0;
        }
    }
    g_dun[old].region = region;
    g_dun[old].index = index;
    g_dun[old].stamp = ++g_dun_stamp;
    g_dun[old].have_level = 0;
    return &g_dun[old];
}

/* A location's size in blocks, from its blocks' places. */
void wl_location_size(const Dungeon *dun, int *w, int *h)
{
    int i;

    *w = 0;
    *h = 0;
    for (i = 0; i < dun->nblocks; i++) {
        *w = dun->block[i].x + 1 > *w ? dun->block[i].x + 1 : *w;
        *h = dun->block[i].z + 1 > *h ? dun->block[i].z + 1 : *h;
    }
}

/*
 * The town on pixel (px, py), as the land sees it: its rectangle in
 * world units and its level. 0 when the pixel has none (or not a town
 * outside, or one that does not read). dun, when asked, its record.
 */
int wl_town_flat(int px, int py, TerrainFlat *f, const Dungeon **dun)
{
    const Dungeon *d;
    DunEnt *e;
    int region;
    int index;
    int w;
    int h;

    if (px < 0 || py < 0 || px >= WORLDMAP_W || py >= WORLDMAP_H
        || !worldmap_location(px, py, &region, &index)) {
        return 0;
    }
    e = location(region, index);
    d = e ? &e->dun : 0;
    if (!d || !d->outdoor || d->nblocks < 1) {
        return 0;
    }
    wl_location_size(d, &w, &h);
    /* Centred: (128 - width x 16) / 2 tiles from the pixel's corner (GetLocationTerrainTileOrigin). */
    f->x0 = (double)(px * WORLDMAP_BLOCKS * STREAM_CHUNK + (WORLDMAP_BLOCKS - w) * STREAM_CHUNK / 2);
    f->z0 = (double)((WORLDMAP_H - 1 - py) * WORLDMAP_BLOCKS * STREAM_CHUNK
                     + (WORLDMAP_BLOCKS - h) * STREAM_CHUNK / 2);
    f->x1 = f->x0 + (double)(w * STREAM_CHUNK);
    f->z1 = f->z0 + (double)(h * STREAM_CHUNK);
    if (!e->have_level) {
        e->level = terrain_level(f->x0, f->z0, f->x1, f->z1);
        e->have_level = 1;
    }
    f->s = e->level;
    if (dun) {
        *dun = d;
    }
    return 1;
}

/*
 * The block's bytes, in scratch, its missing ground tiles made grass.
 * Read again by each step that needs them: scratch is the next read's.
 */
static df_u8 *block_bytes(Chunk *c, df_u32 *size)
{
    const BsaRec *rec;
    df_u8 *bytes;
    int count;
    int i;

    rec = bsa_find_name(wl_blocks, c->dun->block[c->block].name);
    if (!rec) {
        return 0;
    }
    bytes = bsa_read_scratch(wl_blocks, rec, BSA_SCRATCH_BLOCK);
    if (!bytes || rec->size < RMB_GROUND + 256u) {
        return 0;
    }
    /*
     * A ground tile past the archive's records (63) is no tile: outside a
     * city's walls the land is the wilderness's. Those become its grass
     * here, so the block's ground covers its square whole and the
     * wilderness's patches under a location are never needed (nor drawn
     * twice, in the same plane). Scratch, so the bytes are ours to change.
     */
    count = texture_record_count(c->family + 2);
    for (i = 0; i < 256; i++) {
        c->outside[i] = (df_u8)((int)(bytes[RMB_GROUND + i] & 0x3f) >= count);
        if (c->outside[i]) {
            bytes[RMB_GROUND + i] = (df_u8)REC_GRASS;
        }
        c->tiles[i] = bytes[RMB_GROUND + i];
    }
    *size = rec->size;
    return bytes;
}

/*
 * A ground tile's walking weight, as Daggerfall Unity's CityNavigation
 * has it: roads best, then grass, then dirt, stone worst of what can be
 * walked; water and its edges never. By the tile's record.
 */
static int tile_weight(int record)
{
    switch (record) {
    case 0:
    case 5:
    case 6:
    case 20:
    case 21:
    case 30:
    case 31:
        return 0;
    case 3:
        return 4;
    case 1:
        return 6;
    case 2:
        return 12;
    case 46:
    case 47:
    case 55:
        return 15;
    default:
        return 7;
    }
}

/*
 * The block's walking cells: its automap (64 x 64 at +2251, row 0
 * north, 0 where nothing stands, a building or a prop elsewhere) and
 * under each cell its ground tile's weight. In the chunk's heap.
 */
static void make_nav(Chunk *c, const df_u8 *bytes, df_u32 size)
{
    MemHeap *was;
    int i;

    if (size < (df_u32)(RMB_AUTOMAP + WILD_CELLS * WILD_CELLS)) {
        return;
    }
    was = mem_heap_use(c->heap);
    c->nav = (df_u8 *)mem_alloc(WILD_CELLS * WILD_CELLS);
    c->clear = (df_u8 *)mem_alloc(WILD_CLEAR_BYTES);
    mem_heap_use(was);
    if (c->clear) { mem_zero(c->clear, WILD_CLEAR_BYTES); }
    for (i = 0; c->clear && i < WILD_CELLS * WILD_CELLS; i++) {
        if (!bytes[RMB_AUTOMAP + i]) { c->clear[i / WILD_CLEAR_BITS] |= (df_u8)(1 << (i % WILD_CLEAR_BITS)); }
    }
    for (i = 0; c->nav && i < WILD_CELLS * WILD_CELLS; i++) {
        int row;
        int col;

        row = i / WILD_CELLS;
        col = i % WILD_CELLS;
        /* Not where something stands, and not outside the walls: the city's own ground only (a wall block's far side has the wilderness's tile, which is no tile of the city's). */
        c->nav[i] = bytes[RMB_AUTOMAP + i] != 0 || c->outside[WILD_CELL_TILE(row, col)]
            ? 0 : (df_u8)tile_weight((int)c->tiles[WILD_CELL_TILE(row, col)] & WILD_TILE_RECORD);
    }
}

int wl_gate_mesh_id(df_u32 id)
{
    return id == GATE_OPEN_MESH || id == GATE_CLOSED_MESH;
}

int wl_gates_open(void)
{
    float minute = clock_minute();

    return minute >= GATE_OPEN_MINUTE && minute < GATE_CLOSE_MINUTE;
}

/* Step: which meshes the block names, and where its townspeople may walk. */
int wl_list_meshes(Chunk *c)
{
    df_u8 *bytes;
    df_u32 size;
    int i, open = 0, closed = 0;

    bytes = block_bytes(c, &size);
    if (!bytes) {
        return 0;
    }
    make_nav(c, bytes, size);
    c->nids = rmb_model_ids(bytes, size, c->ids, CHUNK_MESHES);
    for (i = 0; i < c->nids; i++) {
        open |= c->ids[i] == GATE_OPEN_MESH;
        closed |= c->ids[i] == GATE_CLOSED_MESH;
    }
    if (open != closed && c->nids < CHUNK_MESHES) {
        c->ids[c->nids++] = open ? GATE_CLOSED_MESH : GATE_OPEN_MESH;
    }
    c->at = 0;
    return 1;
}

/*
 * Step, again and again: the next mesh not in the session's cache is
 * parsed into it and given its climate's pictures; one a call (a big
 * model is milliseconds on the host, a frame's budget many times over on
 * the 233). 1 when none is left.
 */
int wl_next_mesh(Chunk *c)
{
    ArchEnt *cache;
    int *ncache;

    cache = wres_meshes(c->family, wl_winter, &ncache);
    if (!cache) {
        return 1;
    }
    while (c->at < c->nids) {
        MemHeap *was;
        int before;
        df_u32 id = c->ids[c->at++];
        Mesh *mesh;

        before = *ncache;
        was = mem_heap_use(wres_mesh_heap());
        mesh = arch_cached(cache, ncache, wl_arch, id);
        if (wl_gate_mesh_id(id)) { c->gate[id == GATE_OPEN_MESH] = mesh; }
        if (*ncache > before) {
            wres_paint(cache[*ncache - 1].mesh, c->family, wl_winter);
            mem_heap_use(was);
            return 0;
        }
        mem_heap_use(was);
    }
    return 1;
}

/* Step: the block placed (its meshes all in the cache now) into the chunk's heap. */
int wl_read_block(Chunk *c, int cx, int cz)
{
    df_u8 *bytes;
    df_u32 size;
    ArchEnt *cache;
    int *ncache;
    int before;
    MemHeap *was;
    int i;

    bytes = block_bytes(c, &size);
    cache = wres_meshes(c->family, wl_winter, &ncache);
    if (!bytes || !cache) {
        return 0;
    }
    before = *ncache;
    was = mem_heap_use(c->heap);
    arch_cache_heap(wres_mesh_heap());
    /* The nature archive the land's flora takes here (wl_plan_flora sets it again, the same): the block's own trees and rocks are its pictures. */
    c->nature = climate_nature(wl_chunk_climate(cx, cz), wl_winter);
    c->blk = rmb_load(bytes, size, wl_arch, c->family + 2, c->nature, cache, ncache);
    arch_cache_heap(0);
    /*
     * The block's own trees and rocks (FLAT_SCENERY) are flora: drawn
     * within FLORA_SIGHT and thinned by the console's density as the
     * land's plants are, ranked by their tile.
     */
    for (i = 0; c->blk && i < c->blk->nflat; i++) {
        Flat *fl;

        fl = &c->blk->flat[i];
        if (fl->tag == FLAT_SCENERY) {
            fl->sight = (df_u16)(FLORA_SIGHT / FLAT_SIGHT_UNIT);
            fl->thin = wl_flora_rank(cx * TERRAIN_TILES + (int)(fl->x / (float)TERRAIN_TILE),
                                     cz * TERRAIN_TILES + (int)(fl->z / (float)TERRAIN_TILE));
        }
    }
    /* The town's mood as the block is read (docs/game-events.md 7.1), and, for a persecution, where its temple stands in this block (the building record of that faction). */
    wild_mood(c->dun->region, c->dun->index, &c->mood);
    c->temple_found = 0;
    if (c->mood.props[PROPS_TEMPLE_CROSSES] && c->mood.temple_faction) {
        int type, faction, quality;
        float x, z;

        for (i = 0; !c->temple_found && rmb_building_at(bytes, size, i, &type, &faction, &quality, &x, &z); i++) {
            if (faction == c->mood.temple_faction) { c->temple_found = 1; c->temple_x = x; c->temple_z = z; }
        }
    }
    /* The block's first temple, whatever its god: the bell the town's hours are rung from (docs/game-additions.md 65). Read from the bytes the block was read from, under the stream's budget. */
    c->bell_found = 0;
    c->pyre_found = 0;
    {
        int type, faction, quality;
        float x, z;

        for (i = 0; !c->bell_found && rmb_building_at(bytes, size, i, &type, &faction, &quality, &x, &z); i++) {
            if (type == BUILDING_TEMPLE) { c->bell_found = 1; c->bell_x = x; c->bell_z = z; }
        }
    }
    /* The ground's patches are the chunk's own: their faces' pictures in its heap. */
    for (i = 0; c->blk && i < c->blk->ninst; i++) {
        if (c->blk->inst[i].mesh->id == 0) {
            wres_paint(c->blk->inst[i].mesh, c->family, wl_winter);
        }
    }
    mem_heap_use(was);
    /* Any mesh the list missed: its pictures, once for the session. */
    was = mem_heap_use(wres_mesh_heap());
    for (i = before; i < *ncache; i++) {
        wres_paint(cache[i].mesh, c->family, wl_winter);
    }
    mem_heap_use(was);
    return c->blk != 0;
}

/*
 * Step, again and again: the next part of the next held picture not in
 * RAM (its pixels, then its chain), one part a call. 1 when none is left.
 */
int wl_next_picture(Chunk *c)
{
    while (c->at < c->npics + c->nfolk) {
        if (wres_load((int)(c->at < c->npics ? c->pics[c->at] : c->folk[c->at - c->npics]))) {
            return 0;
        }
        c->at++;
    }
    return 1;
}

/* Step: the flats' pictures held, to be read before the flats are placed (they need their sizes). */
void wl_hold_flats(Chunk *c)
{
    int i;

    for (i = 0; i < c->blk->nflat; i++) {
        wl_hold(c, wres_slot((int)c->blk->flat[i].file, (int)c->blk->flat[i].image, WRES_SPRITE));
    }
    /* A settlement's people, while the engine lets walkers come (docs/entities.md). */
    if (people_settle(c->town_type) && entity_population()) {
        c->nfolk = people_slots(c->dun->climate, PEOPLE_TOWN(c->dun->region, c->dun->index), c->folk, PEOPLE_SLOTS);
        for (i = 0; i < c->nfolk; i++) {
            wres_hold((int)c->folk[i]);
        }
    }
    wl_props_hold(c);
}

/* Step: the block's buildings and props, after the far ground; their pictures held. */
void wl_place_rest(Chunk *c, StreamOut *out)
{
    Block *b;
    int i;

    b = c->blk;
    c->rest = out->models_n;
    for (i = 0; i < b->ninst && out->models_n < CAP_MODELS; i++) {
        Instance *in;
        int k;

        if (b->inst[i].mesh->id == 0) {
            continue;
        }
        /* The building it is part of, by its block and record: wild_model_building. */
        if (out->model_tags && b->act && b->act[i].record >= 0 && b->act[i].record <= WILD_TAG_FIELD
            && c->block >= 0 && c->block <= WILD_TAG_FIELD) {
            out->model_tags[out->models_n] = WILD_TAG_BUILDING | ((df_u32)c->block << WILD_TAG_BLOCK_SHIFT)
                | (df_u32)b->act[i].record;
        }
        in = &out->models[out->models_n++];
        *in = b->inst[i];
        in->x += c->bx;
        in->y += c->town_y;
        in->z += c->bz;
        for (k = 0; k < in->mesh->nslot_keys; k++) {
            wl_hold(c, (int)in->mesh->slot_keys[k]);
        }
    }
    /* The other pose can have its own pictures. Warm both under the chunk's usual budget. */
    for (i = 0; i < 2; i++) {
        Mesh *mesh = c->gate[i];
        int k;

        for (k = 0; mesh && k < mesh->nslot_keys; k++) { wl_hold(c, (int)mesh->slot_keys[k]); }
    }
}

int wl_place_one(Chunk *c, StreamOut *out, const Flat *src, int hang)
{
    Flat *fl;
    const Image *img;
    int slot;
    int w;
    int h;

    if (out->sprites_n >= CAP_SPRITES) {
        return 0;
    }
    fl = &out->sprites[out->sprites_n];
    *fl = *src;
    fl->x += c->bx;
    fl->y += c->town_y;
    fl->z += c->bz;
    slot = wres_slot((int)fl->file, (int)fl->image, WRES_SPRITE);
    wl_hold(c, slot);
    img = wres_image(slot);
    if (!img) {
        return 0;
    }
    w = texture_extent(img->width, img->xscale);
    h = texture_extent(img->height, img->yscale);
    if (w < 1 || h < 1) {
        return 0;
    }
    fl->slot = (df_u16)slot;
    fl->w = (float)w;
    fl->h = (float)h;
    /* An RMB flat's point is its base (docs/sprites.md); a hanging one's is its top. */
    fl->y += (float)h * (hang ? -0.5f : 0.5f);
    fl->rate = 0;
    fl->phase = 0;
    if (img->frames > 1) {
        fl->rate = (df_u8)(fl->file == LIGHT_FLATS ? FLAME_RATE : FLAT_RATE);
        fl->phase = (df_u8)(((unsigned int)df_iround(fl->x) * 7u
                             + (unsigned int)df_iround(fl->z) * 13u) & 255u);
    }
    if (fl->glow && out->lights_n < CAP_LIGHTS) {
        Light *li;

        li = &out->lights[out->lights_n++];
        li->x = fl->x;
        li->y = fl->y + fl->h * 0.25f;
        li->z = fl->z;
        li->radius = LAMP_RADIUS;
        li->flicker = (df_u8)(img->frames > 1);
        li->rgb = 0;
    }
    if (out->emitters_n < CAP_EMITTERS
        && sounds_flat((int)fl->file, (int)fl->image, fl->x, fl->y, fl->z,
                       &out->emitters[out->emitters_n])) {
        out->emitters_n++;
    }
    out->sprites_n++;
    return 1;
}

/* Step: the block's flats (their pictures read): sprites standing on their base, lamps, torches and animals heard; then the props of the town's events after them. */
void wl_place_flats(Chunk *c, StreamOut *out)
{
    Block *b;
    int i;

    b = c->blk;
    for (i = 0; b && i < b->nflat && out->sprites_n < CAP_SPRITES; i++) {
        wl_place_one(c, out, &b->flat[i], 0);
    }
    if (b) {
        wl_props_place(c, out);
    }
}

/* Step: the block's doors (into its buildings, down to a dungeon) and its people. */
void wl_place_doors(Chunk *c, StreamOut *out)
{
    DoorBuild d;
    ModelAct *act;
    df_u8 *blk;
    MemHeap *was;
    Block *b;
    int n;
    int i;
    int k;

    b = c->blk;
    n = out->models_n - c->rest;
    if (n < 1) {
        return;
    }
    was = mem_heap_use(c->heap);
    act = (ModelAct *)mem_alloc((df_u32)n * (df_u32)sizeof(ModelAct));
    blk = (df_u8 *)mem_alloc((df_u32)n);
    if (act && blk) {
        /* Every field the build reads: no markers, and no keys until the stream's towns are keyed. */
        mem_zero(&d, sizeof(d));
        /* What the file said of each building model, in the order they were placed. */
        k = 0;
        for (i = 0; i < b->ninst && k < n; i++) {
            if (b->inst[i].mesh->id != 0) {
                act[k] = b->act[i];
                blk[k] = (df_u8)c->block;
                k++;
            }
        }
        d.inst = out->models + c->rest;
        d.act = act;
        d.block = blk;
        d.ninst = k;
        d.flat = out->sprites;
        d.nflat = out->sprites_n;
        d.place = PLACE_TOWN;
        d.use = out->usables;
        d.use_cap = CAP_USABLES;
        d.mover = out->movers;
        d.mover_cap = CAP_MOVERS;
        if (doors_build(&d)) {
            /* Counted from the buildings: the stream counts from the slot. */
            for (i = 0; i < d.nuse; i++) {
                if (out->usables[i].model >= 0) {
                    out->usables[i].model += c->rest;
                }
            }
            for (i = 0; i < d.nmover; i++) {
                out->movers[i].model += c->rest;
            }
            out->usables_n = d.nuse;
            out->movers_n = d.nmover;
        }
    }
    mem_heap_use(was);
}
