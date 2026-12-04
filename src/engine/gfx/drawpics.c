/*
 * The pictures the draw passes make by code (docs/water.md, Water that moves; docs/sprites.md, Blob shadows): the water's ripple and the
 * entities' shadow disc, as 565 texels. Plain C with no Glide, so hostcheck reads them; drawlight.c and drawflat.c upload them.
 */

#include "engine/gfx/draw.h"
#include "engine/core/df.h"

/* The ripple's three waves, whole periods across the picture so it tiles: along u, along v, and on the diagonal. */
#define WATER_WAVE_U 2
#define WATER_WAVE_V 3
#define WATER_WAVE_UV 1
#define WATER_WAVE_PHASE 1.3f
#define WATER_WAVES 3.0f
/* A 565 texel's channels: red and blue in 5 bits, green in 6. */
#define TEXEL_5 31.0f
#define TEXEL_6 63.0f

void draw_water_picture(df_u16 *pixels)
{
    int x, y;

    for (y = 0; y < DRAW_WATER_TEX; y++) {
        for (x = 0; x < DRAW_WATER_TEX; x++) {
            float a = DF_TAU * (float)x / (float)DRAW_WATER_TEX, b = DF_TAU * (float)y / (float)DRAW_WATER_TEX, w, g;
            int r5, g6;

            w = (df_sin(a * (float)WATER_WAVE_U) + df_sin(b * (float)WATER_WAVE_V + WATER_WAVE_PHASE) + df_sin((a + b) * (float)WATER_WAVE_UV)) / WATER_WAVES;
            g = DRAW_WATER_LOW + (1.0f - DRAW_WATER_LOW) * (w * 0.5f + 0.5f);
            r5 = df_iround(g * TEXEL_5);
            g6 = df_iround(g * TEXEL_6);
            pixels[y * DRAW_WATER_TEX + x] = (df_u16)((r5 << 11) | (g6 << 5) | r5);
        }
    }
}

void draw_shadow_picture(df_u16 *pixels)
{
    int x, y;
    float half = (float)DRAW_SHADOW_TEX * 0.5f;

    for (y = 0; y < DRAW_SHADOW_TEX; y++) {
        for (x = 0; x < DRAW_SHADOW_TEX; x++) {
            float dx = ((float)x + 0.5f - half) / half, dy = ((float)y + 0.5f - half) / half, r2 = dx * dx + dy * dy, g = 1.0f;
            int r5, g6;

            /* Darkest at the middle, easing to white at the rim: 1 - depth (1 - r^2)^2. */
            if (r2 < 1.0f) { g = 1.0f - DRAW_SHADOW_DEPTH * (1.0f - r2) * (1.0f - r2); }
            r5 = df_iround(g * TEXEL_5);
            g6 = df_iround(g * TEXEL_6);
            pixels[y * DRAW_SHADOW_TEX + x] = (df_u16)((r5 << 11) | (g6 << 5) | r5);
        }
    }
}
