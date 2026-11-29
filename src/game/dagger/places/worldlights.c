#include "game/dagger/places/world_internal.h"

/*
 * A place's water, lights and sounds (split from world.c on 2026-11-29): a dungeon's flooded rooms as rectangles, the lights that flicker by a flame, the emitters of torches and
 * animals, and the lamps that light a town's streets and a house's rooms (docs/water.md, docs/lighting.md, docs/daylight.md, docs/sound.md).
 */
/*
 * A block's water over the parts of it that have rooms under its level:
 * its square in cells of WATER_CELL, a cell wet when a model of the block
 * meets it and reaches below the level (a room or a passage it floods);
 * solid rock and rooms above the water have none, so the surface is not
 * drawn under every floor of the block, a full screen of fill on the
 * Voodoo. Each row's runs of wet cells are one rectangle.
 */
#define WATER_CELL 256
#define WATER_CELLS (TILE / WATER_CELL)
/* Dungeon water: a murky green-blue, its surface and the fog under it. */
#define DUNGEON_WATER 0x1c4652u
#define MAX_WATER 1024

int wld_add_water(World *world, int nblocks)
{
    int b;

    for (b = 0; b < nblocks; b++) {
        df_u8 wet[WATER_CELLS][WATER_CELLS];
        float x0;
        float z0;
        int i;
        int cx;
        int cz;

        if (!world->block_wet[b]) {
            continue;
        }
        x0 = (float)(world->block_gx[b] * TILE);
        z0 = (float)(world->block_gz[b] * TILE);
        for (cz = 0; cz < WATER_CELLS; cz++) {
            for (cx = 0; cx < WATER_CELLS; cx++) {
                wet[cz][cx] = 0;
            }
        }
        for (i = 0; i < world->ninst; i++) {
            const Bound *bd;
            int ax, az, bx, bz;

            bd = &world->bounds[i];
            if (world->blk[i] != b || bd->cy - bd->ey >= world->block_water[b]) {
                continue;
            }
            ax = df_ifloor((bd->cx - bd->ex - x0) / (float)WATER_CELL);
            bx = df_ifloor((bd->cx + bd->ex - x0) / (float)WATER_CELL);
            az = df_ifloor((bd->cz - bd->ez - z0) / (float)WATER_CELL);
            bz = df_ifloor((bd->cz + bd->ez - z0) / (float)WATER_CELL);
            ax = ax < 0 ? 0 : ax;
            az = az < 0 ? 0 : az;
            bx = bx >= WATER_CELLS ? WATER_CELLS - 1 : bx;
            bz = bz >= WATER_CELLS ? WATER_CELLS - 1 : bz;
            for (cz = az; cz <= bz; cz++) {
                for (cx = ax; cx <= bx; cx++) {
                    wet[cz][cx] = 1;
                }
            }
        }
        for (cz = 0; cz < WATER_CELLS; cz++) {
            for (cx = 0; cx < WATER_CELLS; cx++) {
                int run;
                Water *w;

                if (!wet[cz][cx]) {
                    continue;
                }
                for (run = cx; run < WATER_CELLS && wet[cz][run]; run++) {
                }
                if (!world->water) {
                    world->water = (Water *)mem_alloc(MAX_WATER * (df_u32)sizeof(Water));
                    if (!world->water) {
                        wld_why("out of memory");
                        return 0;
                    }
                }
                if (world->nwater < MAX_WATER) {
                    w = &world->water[world->nwater++];
                    w->x0 = x0 + (float)(cx * WATER_CELL);
                    w->x1 = x0 + (float)(run * WATER_CELL);
                    w->z0 = z0 + (float)(cz * WATER_CELL);
                    w->z1 = w->z0 + (float)WATER_CELL;
                    w->y = world->block_water[b];
                    w->color = DUNGEON_WATER;
                }
                cx = run;
            }
        }
    }
    return 1;
}

/*
 * Which of a dungeon's lights flicker. The records do not say; the
 * pictures do. TEXTURE.210's flames, the torches, candles, braziers and
 * fires, are records of several frames, and its lanterns, chandeliers
 * and lamp posts a single one. So a light flickers when the light flat
 * nearest it, within FLAME_NEAR, is a moving flame; a light with none
 * near lights its room steadily. After paint, which builds the sheets.
 */
#define FLAME_NEAR 64.0f

void wld_flame_lights(World *world)
{
    int i;

    for (i = 0; i < world->nlight; i++) {
        Light *li;
        float best;
        int f;

        li = &world->light[i];
        li->flicker = 0;
        best = FLAME_NEAR * FLAME_NEAR;
        for (f = 0; f < world->nflat; f++) {
            const Flat *fl;
            float dx, dy, dz, d2;

            fl = &world->flat[f];
            if (fl->file != LIGHT_FLATS) {
                continue;
            }
            dx = fl->x - li->x;
            dy = fl->y - li->y;
            dz = fl->z - li->z;
            d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < best) {
                best = d2;
                li->flicker = (df_u8)(world->images[fl->slot]->frames > 1);
            }
        }
    }
}

/*
 * RMB blocks carry no light records. Outdoors the lights are the
 * TEXTURE.210 flats, the lamp posts, braziers and fires: one each, a
 * quarter of the flat's height above its centre, where the flame is.
 * After paint, which sizes the flats. See docs/daylight.md.
 */
#define LAMP_RADIUS 160.0f

/*
 * A sound from each flat that makes one: a flaming torch's fire, an
 * animal's call (sounds_flat). At the flat's centre, where it is drawn.
 */
void wld_add_emitters(World *world)
{
    int i;

    world->nemit = 0;
    world->emit = (Emitter *)mem_alloc(MAX_EMITTERS * (df_u32)sizeof(Emitter));
    if (!world->emit) {
        return;
    }
    for (i = 0; i < world->nflat && world->nemit < MAX_EMITTERS; i++) {
        const Flat *fl;

        fl = &world->flat[i];
        if (sounds_flat((int)fl->file, (int)fl->image, fl->x, fl->y, fl->z,
                        &world->emit[world->nemit])) {
            world->nemit++;
        }
    }
}

/*
 * A building's inside: each light flat's light is its own (Flat.lamp,
 * the flat's faction field), as FALL.EXE lights it (decomp
 * func_000830C7, case 43, a building's inside): the low byte its
 * intensity, 0 for none, at most LAMP_INTENSITY_FULL (xn_light_add
 * clamps it there); the high byte its radius in world units.
 */
#define LAMP_INTENSITY_FULL 32
/*
 * A light flat whose file gives no light (intensity 0) gets this one, so
 * every lamp inside a building gives light, as in Daggerfall Unity
 * (DaggerfallInterior.cs, AddLight at every TEXTURE.210 flat): the
 * means of Daggerfall city's 1,722 interior light flats, 13.9 and 119.
 * The Knights of the Dragon's turquoise lamp is one; in FALL.EXE it is dark.
 */
#define LAMP_INTENSITY_DEFAULT 14
#define LAMP_RADIUS_DEFAULT 120
/*
 * The intensity a pool is drawn at full strength from. A pool is one
 * multiplied pass: it brightens a wall at most twice (docs/lighting.md),
 * well short of what FALL.EXE's strongest lights (LAMP_INTENSITY_FULL) do
 * to its software shading. Strength as intensity / LAMP_INTENSITY_FULL
 * left the city's lamps, 8 to 20, at a quarter to two thirds of that and
 * every inside dull. So the typical lamp, the city's mean, is drawn at
 * full, as every lamp was before the lamps took their own light, a
 * dimmer one less (8: 57%), and a brighter one at full too.
 */
#define LAMP_INTENSITY_SHOWN LAMP_INTENSITY_DEFAULT
/*
 * TEXTURE.210's unlit pictures (Daggerfall Unity's names): a wooden and a
 * metal chandelier with their candles out, and an extinguished lamp. One
 * gives light only when its file says so.
 */
#define LAMP_UNLIT_WOOD 7
#define LAMP_UNLIT_METAL 10
#define LAMP_UNLIT_LAMP 12
/* A lamp's colour is the mean of its picture's brightest share of texels, one in this many: its flame, its glass. */
#define LAMP_HUE_SHARE 5
/* The eye's weights of red, green and blue in a texel's brightness, of LUMA_WHOLE. */
#define LUMA_R 3
#define LUMA_G 6
#define LUMA_B 1
#define LUMA_WHOLE 10
/*
 * How far a lamp's colour is pushed from its own grey: each channel's
 * distance from the colour's brightness times this. A picture's
 * brightest texels are its glass and flame with their white highlights,
 * so their mean is pale (the Knights' turquoise lamp aef3ff, nearly
 * white), and a pale pool on Daggerfall's warm walls is only a
 * brightening. Pushed, the turquoise lamp casts blue-green and a flame
 * the torch's orange.
 */
#define LAMP_SATURATION 1.8f

/*
 * The colour of the light a lamp's picture shows: the mean of its
 * brightest fifth of drawn texels under the place's palette, pushed from
 * its grey by LAMP_SATURATION, then scaled so its brightest channel is
 * full. A flame comes out warm orange, the Knights' turquoise lamp
 * blue-green. White when the picture has nothing drawn.
 */
static df_u32 lamp_hue(const World *world, const Image *img)
{
    /* 4 KB: static, not on the stack (no stack probes on the target); a place loads on one thread. */
    static df_u32 count[256];
    static df_u32 sum[256][3];
    df_u32 n;
    df_u32 want;
    df_u32 got;
    df_u32 r, g, b;
    float c[3];
    float grey;
    float top;
    int i;

    if (!img || !img->index || img->width < 1 || img->height < 1) {
        return 0xffffffu;
    }
    mem_zero(count, sizeof(count));
    mem_zero(sum, sizeof(sum));
    n = 0;
    /* Texels by brightness (0..255, the eye's weights), with their colours summed. */
    for (i = 0; i < img->width * img->height; i++) {
        int k;
        int lum;

        k = img->index[i];
        if (!k) {
            continue;
        }
        lum = ((int)world->pal.r[k] * LUMA_R + (int)world->pal.g[k] * LUMA_G + (int)world->pal.b[k] * LUMA_B) / LUMA_WHOLE;
        count[lum]++;
        sum[lum][0] += world->pal.r[k];
        sum[lum][1] += world->pal.g[k];
        sum[lum][2] += world->pal.b[k];
        n++;
    }
    if (!n) {
        return 0xffffffu;
    }
    want = (n + LAMP_HUE_SHARE - 1) / LAMP_HUE_SHARE;
    got = 0;
    r = g = b = 0;
    for (i = 255; i >= 0 && got < want; i--) {
        got += count[i];
        r += sum[i][0];
        g += sum[i][1];
        b += sum[i][2];
    }
    /* The sums stand for the mean: only the channels' ratios are kept. Once a lamp, at load. */
    c[0] = (float)r;
    c[1] = (float)g;
    c[2] = (float)b;
    grey = (c[0] * (float)LUMA_R + c[1] * (float)LUMA_G + c[2] * (float)LUMA_B) / (float)LUMA_WHOLE;
    top = 0.0f;
    for (i = 0; i < 3; i++) {
        c[i] = grey + (c[i] - grey) * LAMP_SATURATION;
        if (c[i] < 0.0f) {
            c[i] = 0.0f;
        }
        top = c[i] > top ? c[i] : top;
    }
    if (top <= 0.0f) {
        return 0xffffffu;
    }
    return ((df_u32)df_iround(c[0] * 255.0f / top) << 16) | ((df_u32)df_iround(c[1] * 255.0f / top) << 8)
        | (df_u32)df_iround(c[2] * 255.0f / top);
}

/* A building's inside: lamp's light from its own word, its colour from its picture. 0 when it gives none. */
static int inside_lamp(const World *world, const Flat *fl, Light *li)
{
    int intensity;
    int radius;
    df_u32 hue;

    intensity = fl->lamp & 255;
    radius = fl->lamp >> 8;
    if (!intensity) {
        if (fl->image == LAMP_UNLIT_WOOD || fl->image == LAMP_UNLIT_METAL || fl->image == LAMP_UNLIT_LAMP) {
            return 0;
        }
        intensity = LAMP_INTENSITY_DEFAULT;
        radius = LAMP_RADIUS_DEFAULT;
    }
    if (intensity > LAMP_INTENSITY_SHOWN) {
        intensity = LAMP_INTENSITY_SHOWN;
    }
    if (!radius) {
        radius = LAMP_RADIUS_DEFAULT;
    }
    /* The file's radius is where the light ends: the engine reaches radius times its range. */
    li->radius = (float)radius / (float)LIGHT_RANGE_DEFAULT;
    hue = lamp_hue(world, world->images[fl->slot]);
    li->rgb = ((((hue >> 16) & 255u) * (df_u32)intensity / LAMP_INTENSITY_SHOWN) << 16)
        | ((((hue >> 8) & 255u) * (df_u32)intensity / LAMP_INTENSITY_SHOWN) << 8)
        | ((hue & 255u) * (df_u32)intensity / LAMP_INTENSITY_SHOWN);
    /* A colour of 0 is a torch's at full strength (Light.rgb): the dimmest light is one step of blue. */
    if (!li->rgb) {
        li->rgb = 1;
    }
    return 1;
}

void wld_add_lamps(World *world)
{
    int i;

    for (i = 0; i < world->nflat && world->nlight < MAX_LIGHTS; i++) {
        const Flat *fl;
        Light *li;

        fl = &world->flat[i];
        if (!fl->glow) {
            continue;
        }
        li = &world->light[world->nlight];
        li->x = fl->x;
        li->y = fl->y + fl->h * 0.25f;
        li->z = fl->z;
        li->radius = LAMP_RADIUS;
        li->rgb = 0;
        if (world->place == PLACE_INSIDE && !inside_lamp(world, fl, li)) {
            continue;
        }
        /* A brazier or a fire flickers; a lantern on its post burns steady. */
        li->flicker = (df_u8)(world->images[fl->slot]->frames > 1);
        world->nlight++;
    }
}
