#include "game/dagger/places/wild_internal.h"

/*
 * A chunk's land (split from wild.c on 2026-11-29): the towns whose ground eases into it, its first step, the ground tiles baked small for the far ground (and a town block's tiles read a step at a time), and the near and far ground
 * meshes placed (docs/streaming.md, the chunk's steps in order; each step keeps its budget's comment with it).
 */
/*
 * A quad at y 0 from (0, 0) to (w, h), as rmb.c's ground: corners low x
 * low z, high x low z, high x high z, low x high z; v falls with z. Its
 * picture is su by sv texels across it (a tile is 64 across 256 units).
 * On the current heap.
 */
static Mesh *make_quad(int slot, int file, int record, float w, float h, float su, float sv)
{
    Mesh *mesh;
    Tri *t;
    Face *face;
    int k;

    mesh = (Mesh *)mem_alloc(sizeof(Mesh));
    t = (Tri *)mem_alloc(2u * (df_u32)sizeof(Tri));
    face = (Face *)mem_alloc(sizeof(Face));
    if (!mesh || !t || !face) {
        return 0;
    }
    mem_zero(mesh, sizeof(Mesh));
    mem_zero(t, 2u * (df_u32)sizeof(Tri));
    t[0].x[0] = 0.0f; t[0].z[0] = 0.0f; t[0].u[0] = 0.0f; t[0].v[0] = sv;
    t[0].x[1] = w;    t[0].z[1] = 0.0f; t[0].u[1] = su;   t[0].v[1] = sv;
    t[0].x[2] = w;    t[0].z[2] = h;    t[0].u[2] = su;   t[0].v[2] = 0.0f;
    t[1].x[0] = 0.0f; t[1].z[0] = 0.0f; t[1].u[0] = 0.0f; t[1].v[0] = sv;
    t[1].x[1] = w;    t[1].z[1] = h;    t[1].u[1] = su;   t[1].v[1] = 0.0f;
    t[1].x[2] = 0.0f; t[1].z[2] = h;    t[1].u[2] = 0.0f; t[1].v[2] = 0.0f;
    for (k = 0; k < 2; k++) {
        t[k].tex_file = (df_u16)file;
        t[k].tex_image = (df_u16)record;
        t[k].slot = (df_u16)slot;
    }
    face->nx = 0.0f;
    face->ny = 1.0f;
    face->nz = 0.0f;
    face->first = 0;
    face->ntris = 2;
    mesh->tris = t;
    mesh->ntris = 2;
    mesh->faces = face;
    mesh->nfaces = 1;
    mesh->face_cap = 1;
    mesh->slot_keys = (df_u16 *)mem_alloc(sizeof(df_u16));
    if (mesh->slot_keys) {
        mesh->slot_keys[0] = (df_u16)slot;
        mesh->nslot_keys = 1;
        mesh->have_keys = 1;
    }
    mesh_measure(mesh);
    return mesh;
}

/*
 * The towns whose ground reaches chunk (cx, cz): its pixel's, and on a
 * pixel's edge ring, the neighbours' over that edge (a town eases out
 * TERRAIN_BLEND, one chunk, past its rectangle).
 */
int wl_gather_flats(int cx, int cz, TerrainFlat *out)
{
    int px;
    int pz;
    int lx;
    int lz;
    int dx;
    int dz;
    int n;

    px = cx / WORLDMAP_BLOCKS;
    pz = cz / WORLDMAP_BLOCKS;
    lx = cx - px * WORLDMAP_BLOCKS;
    lz = cz - pz * WORLDMAP_BLOCKS;
    n = 0;
    for (dz = -1; dz <= 1; dz++) {
        for (dx = -1; dx <= 1; dx++) {
            if ((dx < 0 && lx > 0) || (dx > 0 && lx < WORLDMAP_BLOCKS - 1)
                || (dz < 0 && lz > 0) || (dz > 0 && lz < WORLDMAP_BLOCKS - 1)) {
                continue;
            }
            if (n < CHUNK_FLATS && wl_town_flat(px + dx, WORLDMAP_H - 1 - (pz + dz), &out[n], 0)) {
                n++;
            }
        }
    }
    return n;
}

/* Hold a picture for the chunk, once however many of its models use it. */
void wl_hold(Chunk *c, int slot)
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
    if (c->npics < CHUNK_PICS) {
        c->pics[c->npics++] = (df_u16)slot;
        /* Counted in now, read later, one a call (step_pictures). */
        wres_hold(slot);
    }
}

/*
 * Step: the chunk's heap, the towns whose ground reaches it, and which
 * block of its own pixel's town, if any, has its corner in it.
 */
int wl_start_chunk(int cx, int cz, StreamOut *out)
{
    Chunk *c;
    MemHeap *heap;
    MemHeap *was;
    TerrainFlat own;
    const Dungeon *dun;
    int px;
    int py;
    int f;

    heap = mem_heap_new();
    if (!heap) {
        return 0;
    }
    was = mem_heap_use(heap);
    c = (Chunk *)mem_alloc(sizeof(Chunk));
    mem_heap_use(was);
    if (!c) {
        mem_heap_delete(heap);
        return 0;
    }
    mem_zero(c, sizeof(Chunk));
    c->town_type = -1;
    c->heap = heap;
    c->far_slot = -1;
    c->land_slot = -1;
    out->data = c;
    px = cx / WORLDMAP_BLOCKS;
    py = WORLDMAP_H - 1 - cz / WORLDMAP_BLOCKS;
    c->nflats = wl_gather_flats(cx, cz, c->flats);
    f = climate_family(worldmap_climate(px, py));
    c->land_family = f >= 0 ? f : TEX_WOODLAND;
    if (wl_town_flat(px, py, &own, &dun)) {
        double lx;
        double lz;
        int b;

        /* The chunk's corner in the world. */
        lx = (double)cx * STREAM_CHUNK;
        lz = (double)cz * STREAM_CHUNK;
        for (b = 0; b < dun->nblocks; b++) {
            double bx;
            double bz;

            bx = own.x0 + (double)(dun->block[b].x * STREAM_CHUNK);
            bz = own.z0 + (double)(dun->block[b].z * STREAM_CHUNK);
            if (bx >= lx && bx < lx + STREAM_CHUNK && bz >= lz && bz < lz + STREAM_CHUNK) {
                c->has_block = 1;
                c->dun = dun;
                c->block = b;
                c->bx = (float)(bx - lx);
                c->bz = (float)(bz - lz);
                c->family = climate_family(dun->climate);
                c->town_y = terrain_y(own.s);
                c->town_type = worldmap_location_type(px, py);
                break;
            }
        }
    }
    return 1;
}

/*
 * The far ground (docs/streaming.md, Far ground). A chunk two rings out
 * or more draws a few quads instead of its tiles: its wilderness patches
 * merged into rectangles, its tile repeated across them, and its block's
 * ground as one quad under a picture baked from the block's tiles, each
 * tile FAR_TILE texels a side (FAR_SIDE for the block: 32 units a texel,
 * two or three pixels at the nearest a far chunk can be).
 */
#define FAR_SIDE 128
#define FAR_TILE 8
/* Ground archives: four families, summer and winter; records a ground archive can have. */
#define GROUND_ARCHIVES 8
#define GROUND_RECORDS 64

/* Existing archive/record cache: keep each FAR_TILE square (and failed reads) across stream loads. */
static df_u8 g_tile_small[GROUND_ARCHIVES][GROUND_RECORDS][FAR_TILE * FAR_TILE];
static df_u8 g_tile_have[GROUND_ARCHIVES][GROUND_RECORDS];

static int ground_archive(int archive)
{
    int f;
    int k;

    f = wl_family_index((archive / 100) * 100);
    k = archive % 100 - 2;
    return f < FAMILIES && (k == 0 || k == 1) ? f * 2 + k : -1;
}

/* A ground tile at FAR_TILE a side: each texel the mean of what it covers, nearest in the palette. */
static const df_u8 *tile_small(int archive, int record)
{
    df_u8 *out;
    MemHeap *h;
    MemHeap *was;
    Image *img;
    int a;

    a = ground_archive(archive);
    if (a < 0 || record < 0 || record >= GROUND_RECORDS) {
        return 0;
    }
    out = g_tile_small[a][record];
    if (g_tile_have[a][record]) {
        return g_tile_have[a][record] == 1 ? out : 0;
    }
    g_tile_have[a][record] = 2;
    /* Read into a heap of its own and thrown away: only the small copy stays. */
    h = mem_heap_new();
    if (!h) {
        return 0;
    }
    was = mem_heap_use(h);
    img = texture_load(archive, record);
    mem_heap_use(was);
    if (img && img->index && img->width >= FAR_TILE && img->height >= FAR_TILE) {
        df_u8 rgb[FAR_TILE * FAR_TILE * 3];
        int i;

        /*
         * Keep the original fixed rectangles and truncation, including
         * ignored right/bottom remainders for non-divisible pictures.
         * The engine gathers palette colours directly (optional MMX),
         * never expands a whole image. Only these 192 RGB bytes are
         * temporary; the same 64 nearest-palette indices stay cached.
         */
        if (mip_box_rgb(img->index, img->width, img->height, FAR_TILE, FAR_TILE,
                        wl_pal.r, wl_pal.g, wl_pal.b, rgb)) {
            for (i = 0; i < FAR_TILE * FAR_TILE; i++) {
                out[i] = mip_nearest(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]);
            }
            g_tile_have[a][record] = 1;
        }
    }
    mem_heap_delete(h);
    return g_tile_have[a][record] == 1 ? out : 0;
}

/*
 * Ground tiles as one picture of the chunk (a block's, or the land's):
 * column x east, row y from the north edge, as the quad's u and v run. A tile's rotate (0x40) and
 * flip (0x80) bits turn its small copy as rmb.c's corner_uv turns the
 * tile's corners: with a and b the column and row in the tile, none
 * reads (a, b); flip (7-a, 7-b); rotate (7-b, a); both (b, 7-a).
 */
static Image *bake_tiles(Chunk *c, const df_u8 *tiles, int family)
{
    Image *img;
    df_u8 *px;
    MemHeap *was;
    int t;

    was = mem_heap_use(c->heap);
    img = (Image *)mem_alloc(sizeof(Image));
    px = (df_u8 *)mem_alloc(FAR_SIDE * FAR_SIDE);
    mem_heap_use(was);
    if (!img || !px) {
        return 0;
    }
    mem_zero(img, sizeof(Image));
    for (t = 0; t < 256; t++) {
        const df_u8 *small;
        df_u8 *at;
        int bits;
        int record;
        int rot;
        int flip;
        int a;
        int b;

        bits = (int)tiles[t];
        record = bits & 0x3f;
        rot = (bits & 0x40) != 0;
        flip = (bits & 0x80) != 0;
        small = tile_small(swap_climate(family + 2, record, family, wl_winter, texture_record_count),
                           record);
        /* Tile row t / 16 is its row from the north, as rmb.c places it. */
        at = px + (t / 16) * FAR_TILE * FAR_SIDE + (t % 16) * FAR_TILE;
        for (b = 0; b < FAR_TILE; b++) {
            for (a = 0; a < FAR_TILE; a++) {
                int sa;
                int sb;

                if (rot && flip) {
                    sa = b;
                    sb = FAR_TILE - 1 - a;
                } else if (rot) {
                    sa = FAR_TILE - 1 - b;
                    sb = a;
                } else if (flip) {
                    sa = FAR_TILE - 1 - a;
                    sb = FAR_TILE - 1 - b;
                } else {
                    sa = a;
                    sb = b;
                }
                at[b * FAR_SIDE + a] = small ? small[sb * FAR_TILE + sa] : 0;
            }
        }
    }
    img->width = img->height = FAR_SIDE;
    img->pot_w = img->pot_h = FAR_SIDE;
    img->span_w = img->span_h = FAR_SIDE;
    img->index = px;
    img->pot = px;
    return img;
}

static void add_model(StreamOut *out, Mesh *mesh, float x, float y, float z)
{
    Instance *in;

    if (!mesh || out->models_n >= CAP_MODELS) {
        return;
    }
    in = &out->models[out->models_n++];
    in->mesh = mesh;
    in->x = x;
    in->y = y;
    in->z = z;
    instance_set_rotation(in, 0.0f, 0.0f, 0.0f);
}

/* A tile record of the land: its picture in the land's family and the season, held for the chunk. */
static int land_slot_of(int record, void *user)
{
    Chunk *c;
    int slot;

    c = (Chunk *)user;
    slot = wres_slot(swap_climate(c->land_family + 2, record, c->land_family, wl_winter,
                                  texture_record_count), record, WRES_WALL);
    wl_hold(c, slot);
    return slot;
}

/* Step: the near ground: the land's tiles, then the block's ground raised to its level. */
void wl_place_near(Chunk *c, StreamOut *out)
{
    MemHeap *was;
    int i;
    int k;

    was = mem_heap_use(c->heap);
    add_model(out, terrain_near_mesh(&c->land, land_slot_of, c), 0.0f, 0.0f, 0.0f);
    mem_heap_use(was);
    for (i = 0; c->blk && i < c->blk->ninst && out->models_n < CAP_MODELS; i++) {
        Instance *in;

        if (c->blk->inst[i].mesh->id != 0) {
            continue;
        }
        in = &out->models[out->models_n++];
        *in = c->blk->inst[i];
        in->x += c->bx;
        in->y += c->town_y;
        in->z += c->bz;
        for (k = 0; k < in->mesh->nslot_keys; k++) {
            wl_hold(c, (int)in->mesh->slot_keys[k]);
        }
    }
    out->near_n = out->models_n;
}

/*
 * Step: the far ground: the land as two by two quads under its picture,
 * then the block's ground as one quad under its own, at its level.
 */
void wl_place_far(Chunk *c, StreamOut *out)
{
    MemHeap *was;

    was = mem_heap_use(c->heap);
    if (c->land.covered != 0xffffu) {
        Image *img;

        img = bake_tiles(c, c->land.tiles, c->land_family);
        c->land_slot = img ? wres_dynamic(img, (float)FAR_SIDE / (float)STREAM_CHUNK) : -1;
        if (c->land_slot >= 0) {
            add_model(out, terrain_far_mesh(&c->land, c->land_slot, FAR_SIDE), 0.0f, 0.0f, 0.0f);
        }
    }
    if (c->blk) {
        Image *img;

        img = bake_tiles(c, c->tiles, c->family);
        c->far_slot = img ? wres_dynamic(img, (float)FAR_SIDE / (float)STREAM_CHUNK) : -1;
        if (c->far_slot >= 0) {
            add_model(out, make_quad(c->far_slot, 0, 0, (float)STREAM_CHUNK, (float)STREAM_CHUNK,
                                     (float)FAR_SIDE, (float)FAR_SIDE),
                      c->bx, c->town_y, c->bz);
        }
    }
    mem_heap_use(was);
    out->far_n = out->models_n - out->near_n;
}

/*
 * Step, again and again: the next ground tile the far pictures need
 * shrunk, one a call: the land's 256, then the block's. 1 when none is left.
 */
int wl_next_tile(Chunk *c)
{
    while (c->at < 512) {
        int record;
        int family;
        int archive;
        int a;

        if (c->at >= 256 && !c->blk) {
            break;
        }
        record = (int)(c->at < 256 ? c->land.tiles[c->at] : c->tiles[c->at - 256]) & 0x3f;
        family = c->at < 256 ? c->land_family : c->family;
        c->at++;
        archive = swap_climate(family + 2, record, family, wl_winter, texture_record_count);
        a = ground_archive(archive);
        if (a >= 0 && record < GROUND_RECORDS && !g_tile_have[a][record]) {
            tile_small(archive, record);
            return 0;
        }
    }
    return 1;
}
