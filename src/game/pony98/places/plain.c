#include "game/pony98/places/plain.h"
#include "engine/core/mem.h"

/* See plain.h and docs/pony98.md. */

/* The hills: two waves of the engine's noise, this tall over this many units, about this height; the sea well under them. */
#define HILL_HEIGHT 600.0
#define HILL_SPAN 12000.0
#define BUMP_HEIGHT 120.0
#define BUMP_SPAN 2500.0
#define PLAIN_BASE 400.0
#define HILL_SEED 98u
#define BUMP_SEED 99u
#define SEA_Y 0.0f
/* The shore's line, under the lowest hills: the engine's rule then puts shore in patches on the grass, by its noise. */
#define SHORE_Y 120.0f
#define SHORE_RAGGED 30.0f
/* A ground picture: a wall of this many texels a side (LAND_TILE_TEXELS across a tile), its shade varied by a hash this many steps either way. */
#define TILE_SIDE LAND_TILE_TEXELS
#define TILE_SHADE_SPREAD 6
#define TILE_SEED 7u
/* Each ramp's middle, where a tile's shades sit. */
#define RAMP_MIDDLE (PLAIN_RAMP / 2)

static Palette g_pal;
static int g_pal_made;

/* A ramp from dark to light between two colours. */
static void ramp(int first, int r0, int g0, int b0, int r1, int g1, int b1)
{
    int i;

    for (i = 0; i < PLAIN_RAMP; i++) {
        g_pal.r[first + i] = (df_u8)(r0 + (r1 - r0) * i / (PLAIN_RAMP - 1));
        g_pal.g[first + i] = (df_u8)(g0 + (g1 - g0) * i / (PLAIN_RAMP - 1));
        g_pal.b[first + i] = (df_u8)(b0 + (b1 - b0) * i / (PLAIN_RAMP - 1));
    }
}

const Palette *plain_palette(void)
{
    if (!g_pal_made) {
        mem_zero(&g_pal, sizeof(g_pal));
        ramp(PLAIN_WATER_FIRST, 10, 30, 80, 90, 150, 220);
        ramp(PLAIN_SHORE_FIRST, 110, 95, 60, 235, 215, 160);
        ramp(PLAIN_GRASS_FIRST, 20, 60, 15, 120, 190, 80);
        ramp(PLAIN_ROCK_FIRST, 50, 50, 55, 190, 190, 195);
        g_pal_made = 1;
    }
    return &g_pal;
}

float plain_height(double wx, double wz)
{
    float hills = land_noise(wx / HILL_SPAN, wz / HILL_SPAN, HILL_SEED) - 0.5f;
    float bumps = land_noise(wx / BUMP_SPAN, wz / BUMP_SPAN, BUMP_SEED) - 0.5f;

    return (float)(PLAIN_BASE + 2.0 * HILL_HEIGHT * hills + 2.0 * BUMP_HEIGHT * bumps);
}

static float height_of(void *user, double wx, double wz)
{
    (void)user;
    return plain_height(wx, wz);
}

/* With no marching table a tile's record is its material (land.h): the key is the record. */
static df_u32 tile_key(void *user, int cx, int cz, int record)
{
    (void)user;
    (void)cx;
    (void)cz;
    return (df_u32)record;
}

static int ramp_first(df_u32 key)
{
    static const int first[LAND_MATERIALS] = { PLAIN_WATER_FIRST, PLAIN_SHORE_FIRST, PLAIN_GRASS_FIRST, PLAIN_ROCK_FIRST };

    return first[key < LAND_MATERIALS ? key : LAND_GRASS];
}

/* A ground picture made in code: its material's ramp about its middle, each texel's shade from a hash, so the ground is not flat colour. */
static Image *decode(void *user, df_u32 key, int use, int frame)
{
    Image *img = (Image *)mem_alloc(sizeof(Image));
    df_u8 *px = (df_u8 *)mem_alloc(TILE_SIDE * TILE_SIDE);
    int i, first = ramp_first(key);

    (void)user;
    (void)use;
    (void)frame;
    if (!img || !px) {
        return 0;
    }
    mem_zero(img, sizeof(Image));
    for (i = 0; i < TILE_SIDE * TILE_SIDE; i++) {
        int shade = (int)(land_hash(i % TILE_SIDE, i / TILE_SIDE, TILE_SEED + key) % (2 * TILE_SHADE_SPREAD + 1)) - TILE_SHADE_SPREAD;

        px[i] = (df_u8)(first + RAMP_MIDDLE + shade);
    }
    /* A wall's layout: already a power of two, so its pot is its pixels and it tiles (docs/world.md, What a game writes). */
    img->width = img->height = TILE_SIDE;
    img->pot_w = img->pot_h = TILE_SIDE;
    img->span_w = img->span_h = TILE_SIDE;
    img->index = px;
    img->pot = px;
    return img;
}

void plain_sources(WorldSource *src, PicSource *pics)
{
    mem_zero(src, sizeof(*src));
    src->land.height = height_of;
    src->land.sea_y = SEA_Y;
    src->land.shore_y = SHORE_Y;
    src->land.shore_ragged = SHORE_RAGGED;
    src->tile_key = tile_key;
    mem_zero(pics, sizeof(*pics));
    pics->decode = decode;
}
