#include "game/dagger/places/wild_internal.h"

/*
 * A chunk's flora (split from wild.c on 2026-11-29): the nature archive by climate and season, where the plants stand (planned from a hash of the tile, thinned by rank) and their flats
 * placed (docs/streaming.md, Flora).
 */
/* The nature archive of a climate in the season (Daggerfall Unity's ClimateSwaps and climate settings). */
static int nature_archive(int climate, int winter)
{
    int archive;

    switch (climate) {
    case CLIMATE_DESERT:
    case CLIMATE_DESERT2:
        archive = 503;
        break;
    case CLIMATE_MOUNTAIN:
        archive = 510;
        break;
    case CLIMATE_RAINFOREST:
        archive = 500;
        break;
    case CLIMATE_SWAMP:
        archive = 502;
        break;
    case CLIMATE_SUBTROPICAL:
        archive = 501;
        break;
    case CLIMATE_MOUNTAIN_WOODS:
        archive = 506;
        break;
    case CLIMATE_HAUNTED:
        archive = 508;
        break;
    default:
        /* The woodlands, and the sea's few islands. */
        archive = 504;
        break;
    }
    /* Only the four woodland and mountain sets have snow. */
    if (winter && (archive == 504 || archive == 506 || archive == 508 || archive == 510)) {
        archive++;
    }
    return archive;
}

static df_u32 flora_hash(int x, int z)
{
    df_u32 h;

    h = (df_u32)x * 0x9e3779b1u ^ (df_u32)z * 0x85ebca77u ^ 0x27d4eb2fu;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return h;
}

/*
 * Step: where the chunk's flora stands. Daggerfall Unity's rules: a
 * chance on each tile of dirt (0.2), grass (0.9) or stone (0.05), less
 * on low land and a quarter in the desert, none on transitions, the
 * beach, steep ground, or near a town; then FLORA_DENSITY of that. The
 * same for a tile every time (a hash of its place, not a random run).
 * Their pictures held, to be read before they stand.
 */
void wl_plan_flora(Chunk *c, int cx, int cz)
{
    /* Every tile's plant that could stand, before the cap: static, 3.5 KB; one chunk is planned at a time. */
    static float cand[FLORA_TILES][3];
    static df_u8 cand_rec[FLORA_TILES];
    static df_u8 cand_thin[FLORA_TILES];
    static int per_rank[FLORA_RANKS];
    float base[4] = { 0.0f, 0.2f, 0.9f, 0.05f };
    float scale;
    float beach;
    int climate;
    int px;
    int py;
    int t;
    int ncand;
    int cut;
    int pass;

    px = cx / WORLDMAP_BLOCKS;
    py = WORLDMAP_H - 1 - cz / WORLDMAP_BLOCKS;
    climate = worldmap_climate(px, py);
    c->nature = nature_archive(climate, wl_winter);
    scale = (float)worldmap_height(px, py) / 128.0f;
    scale = scale < 0.4f ? 0.4f : (scale > 1.0f ? 1.0f : scale);
    if (climate == CLIMATE_DESERT || climate == CLIMATE_DESERT2 || climate == CLIMATE_SUBTROPICAL) {
        scale *= 0.25f;
    }
    scale *= FLORA_DENSITY;
    beach = terrain_y(TERRAIN_BEACH);
    c->nflora = 0;
    ncand = 0;
    for (t = 0; t < FLORA_TILES; t++) {
        int kind;
        int tx;
        int tz;
        df_u32 h;
        float lx;
        float lz;
        float y;
        float slope;
        double wx;
        double wz;
        int k;
        int clear;

        kind = c->land.tiles[t];
        /* A plain tile, not turned: dirt, grass or stone, not water, not a transition. */
        if (kind < 1 || kind > 3) {
            continue;
        }
        tx = cx * TERRAIN_TILES + t % TERRAIN_TILES;
        tz = cz * TERRAIN_TILES + (TERRAIN_TILES - 1 - t / TERRAIN_TILES);
        h = flora_hash(tx, tz);
        if ((float)(h & 0xffffu) * (1.0f / 65536.0f) >= base[kind] * scale) {
            continue;
        }
        /* Somewhere in the tile, not on its corner. */
        lx = ((float)(t % TERRAIN_TILES) + 0.15f + 0.7f * (float)((h >> 16) & 255u) / 255.0f)
            * (float)TERRAIN_TILE;
        lz = ((float)(TERRAIN_TILES - 1 - t / TERRAIN_TILES) + 0.15f
              + 0.7f * (float)((h >> 24) & 255u) / 255.0f) * (float)TERRAIN_TILE;
        if (c->land.covered & (1u << ((int)(lz / TERRAIN_CELL) * TERRAIN_CELLS + (int)(lx / TERRAIN_CELL)))) {
            continue;
        }
        wx = (double)cx * STREAM_CHUNK + lx;
        wz = (double)cz * STREAM_CHUNK + lz;
        clear = 1;
        for (k = 0; k < c->nflats; k++) {
            const TerrainFlat *f;

            f = &c->flats[k];
            if (wx > f->x0 - FLORA_CLEAR && wx < f->x1 + FLORA_CLEAR
                && wz > f->z0 - FLORA_CLEAR && wz < f->z1 + FLORA_CLEAR) {
                clear = 0;
            }
        }
        slope = terrain_slope_in(&c->land, lx, lz);
        y = terrain_height_in(&c->land, lx, lz);
        if (!clear || slope > FLORA_STEEP || y < beach) {
            continue;
        }
        /* Sunk a little, more on a slope, so a trunk does not float over the low side. */
        cand[ncand][0] = lx;
        cand[ncand][1] = y - 8.0f - slope * 64.0f;
        cand[ncand][2] = lz;
        /* Records 1 to 31 (0 is not a plant), as Daggerfall Unity picks them. */
        cand_rec[ncand] = (df_u8)(1u + ((h >> 8) ^ (h >> 20)) % 31u);
        /* Its rank for the console's density, from a hash of its own: even over 0..255. */
        cand_thin[ncand] = (df_u8)(flora_hash(tz, tx) >> 24);
        ncand++;
    }
    /*
     * More than FLORA_MAX: the lowest ranks stand, the cut at the rank where
     * they fill it (the ones on that rank in tile order), so a chunk is
     * thinned evenly over its ground.
     */
    cut = FLORA_RANKS;
    if (ncand > FLORA_MAX) {
        int below;

        mem_zero(per_rank, sizeof(per_rank));
        for (t = 0; t < ncand; t++) {
            per_rank[cand_thin[t]]++;
        }
        below = 0;
        for (cut = 0; cut < FLORA_RANKS && below + per_rank[cut] <= FLORA_MAX; cut++) {
            below += per_rank[cut];
        }
    }
    /* Two passes: every rank under the cut, then the cut's own rank until the chunk is full. */
    for (pass = 0; pass < 2; pass++) {
        for (t = 0; t < ncand && c->nflora < FLORA_MAX; t++) {
            if (pass == 0 ? (int)cand_thin[t] >= cut : (int)cand_thin[t] != cut) {
                continue;
            }
            c->flora[c->nflora][0] = cand[t][0];
            c->flora[c->nflora][1] = cand[t][1];
            c->flora[c->nflora][2] = cand[t][2];
            c->flora_rec[c->nflora] = cand_rec[t];
            c->flora_thin[c->nflora] = cand_thin[t];
            wl_hold(c, wres_slot(c->nature, (int)cand_rec[t], WRES_SPRITE));
            c->nflora++;
        }
    }
}

/* With the flats: the flora standing, drawn only within FLORA_SIGHT. */
void wl_place_flora(Chunk *c, StreamOut *out)
{
    int i;

    for (i = 0; i < c->nflora && out->sprites_n < CAP_SPRITES; i++) {
        Flat *fl;
        const Image *img;
        int slot;
        int w;
        int h;

        slot = wres_slot(c->nature, (int)c->flora_rec[i], WRES_SPRITE);
        img = wres_image(slot);
        if (!img) {
            continue;
        }
        w = texture_extent(img->width, img->xscale);
        h = texture_extent(img->height, img->yscale);
        if (w < 1 || h < 1) {
            continue;
        }
        fl = &out->sprites[out->sprites_n++];
        mem_zero(fl, sizeof(Flat));
        fl->x = c->flora[i][0];
        fl->y = c->flora[i][1] + (float)h * 0.5f;
        fl->z = c->flora[i][2];
        fl->w = (float)w;
        fl->h = (float)h;
        fl->file = (df_u16)c->nature;
        fl->image = (df_u16)c->flora_rec[i];
        fl->slot = (df_u16)slot;
        fl->sight = (df_u16)(FLORA_SIGHT / 16);
        fl->thin = c->flora_thin[i];
    }
}
