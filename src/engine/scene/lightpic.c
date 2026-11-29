/*
 * The falloff pictures the decals are drawn with (docs/lighting.md, How
 * it is drawn): one for each height of the light above the face, and
 * how far from the centre each is still lit (light_lit, light_core), so
 * a decal is cut no larger than its picture's colour.
 */

#include "engine/scene/light_internal.h"

/*
 * Variant v is a light at height (v + 0.5) / LIGHT_VARIANTS of its reach
 * above the face. The picture spans the circle the light reaches on the
 * face, radius R' = R sqrt(1 - h^2); a texel at rho of that radius is at
 * distance R sqrt((1 - h^2) rho^2 + h^2). Its colour is the light added
 * to the wall, so the edge, and everything past the circle, is 0: the
 * blend dst + dst * src leaves the wall exactly as it was there.
 *
 * band_light is that light, 0..1, at rho^2 of variant v's picture.
 */
static float band_light(int variant, float rho2)
{
    float hb;
    float dr;

    if (rho2 >= 1.0f) {
        return 0.0f;
    }
    hb = ((float)variant + 0.5f) / (float)LIGHT_VARIANTS;
    dr = root((1.0f - hb * hb) * rho2 + hb * hb);
    return falloff(dr, dr > 0.0f ? hb / dr : 1.0f);
}

/*
 * The three pictures a decal is drawn with, as a texel's RGB 565 for the
 * light l (band_light) at it:
 *
 *   LIGHT_PLAIN  x = l * torch colour. A dungeon's one pass: the wall
 *                becomes wall * (1 + x).
 *   LIGHT_LAMP   A street lamp is two layers deep, wall * (1 + x)^2: a
 *                night street starts dark and one layer at most doubles
 *                it. Drawn as two passes of x that was every pool's fill
 *                twice. But (1 + x)^2 = 1 + (2x + x^2), and 2x + x^2 is
 *                1 or less wherever x is 0.414 or less, which is all of
 *                a pool but its hot middle: so the lamp picture holds
 *                a = min(1, 2x + x^2), and one pass of it is both layers.
 *   LIGHT_CORE   The hot middle, where one pass's doubling is not
 *                enough: b = (1 + x)^2 / (1 + a) - 1, 0 outside it. A
 *                second, small decal lays it over the middle alone
 *                (light_core), a few percent of the pool's area.
 *
 * (1 + a)(1 + b) is (1 + x)^2 exactly at full strength. Dimmed by the
 * tint t (dusk, distance, a flame) the two differ by x^2 (t - t^2) at
 * most, under 4% of the wall and smooth.
 */
#define LIGHT_PLAIN 0
#define LIGHT_LAMP 1
#define LIGHT_CORE 2

/*
 * A falloff texel. The plain pictures (dungeons, a building's inside) are
 * white: a light's colour is its decal pass's tint (light_tint), so one
 * set of pictures serves a torch and a blue lamp alike. The lamps' two
 * layers keep the torch's colour inside their square (outdoors, where
 * the tint is the lamps' level times a flame's colour).
 */
static df_u16 light_texel(float l, int kind)
{
    static const float torch[3] = { LIGHT_R, LIGHT_G, LIGHT_B };
    static const float white[3] = { 1.0f, 1.0f, 1.0f };
    static const float top[3] = { 31.0f, 63.0f, 31.0f };
    const float *colour;
    int q[3];
    int k;

    colour = kind == LIGHT_PLAIN ? white : torch;
    for (k = 0; k < 3; k++) {
        float x;
        float a;

        x = l * colour[k];
        if (kind != LIGHT_PLAIN) {
            a = 2.0f * x + x * x;
            a = a > 1.0f ? 1.0f : a;
            x = kind == LIGHT_LAMP ? a : (1.0f + x) * (1.0f + x) / (1.0f + a) - 1.0f;
        }
        q[k] = (int)(x * top[k] + 0.5f);
    }
    return (df_u16)((q[0] << 11) | (q[1] << 5) | q[2]);
}

/*
 * How far from its middle a picture of this kind has any colour at all,
 * as a fraction of its half side: past it every texel is 0 and a decal
 * adds nothing, yet the card would still read and write each pixel. The
 * light only falls with distance, so the last coloured ring is found
 * walking in from the edge. 0 when the whole picture is black.
 */
static float lit_edge(int variant, int kind)
{
    int k;

    for (k = 256; k > 0; k--) {
        float rho;

        rho = (float)k * (1.0f / 256.0f);
        if (light_texel(band_light(variant, rho * rho), kind)) {
            return rho;
        }
    }
    return 0.0f;
}

/*
 * Two texels past the last coloured one: a texel's own half diagonal,
 * and the one more that bilinear filtering spreads a colour over.
 */
#define LIT_MARGIN (4.0f / (float)LIGHT_TEX)

static float g_lit[2][LIGHT_VARIANTS];
static float g_core[LIGHT_VARIANTS];
static int g_lit_known;

static void lit_measure(void)
{
    int v;

    if (g_lit_known) {
        return;
    }
    for (v = 0; v < LIGHT_VARIANTS; v++) {
        int kind;
        float e;

        for (kind = 0; kind < 2; kind++) {
            e = lit_edge(v, kind);
            e = e > 0.0f ? e + LIT_MARGIN : 0.0f;
            g_lit[kind][v] = e > 1.0f ? 1.0f : e;
        }
        /*
         * The core's square, a quarter wider than its coloured middle: its
         * picture's border texels are then 0, and clamped addressing keeps
         * the edge of its decal dark.
         */
        e = lit_edge(v, LIGHT_CORE);
        e = e > 0.0f ? e * 1.25f + 0.02f : 0.0f;
        g_core[v] = e > 1.0f ? 1.0f : e;
    }
    g_lit_known = 1;
}

float light_lit(int variant, int lamp)
{
    lit_measure();
    return variant >= 0 && variant < LIGHT_VARIANTS ? g_lit[lamp ? 1 : 0][variant] : 0.0f;
}

float light_core(int variant)
{
    lit_measure();
    return variant >= 0 && variant < LIGHT_VARIANTS ? g_core[variant] : 0.0f;
}

/* A picture of side texels spanning +/- span of variant v's square. */
static void light_picture(int variant, int kind, int side, float span, df_u16 *out)
{
    int x;
    int y;

    variant = variant < 0 ? 0 : (variant >= LIGHT_VARIANTS ? LIGHT_VARIANTS - 1 : variant);
    for (y = 0; y < side; y++) {
        for (x = 0; x < side; x++) {
            float px;
            float py;

            px = (((float)x + 0.5f) / (float)side * 2.0f - 1.0f) * span;
            py = (((float)y + 0.5f) / (float)side * 2.0f - 1.0f) * span;
            out[y * side + x] = light_texel(band_light(variant, px * px + py * py), kind);
        }
    }
}

void light_texture(int variant, df_u16 *out)
{
    light_picture(variant, LIGHT_PLAIN, LIGHT_TEX, 1.0f, out);
}

void light_texture_lamp(int variant, df_u16 *out)
{
    light_picture(variant, LIGHT_LAMP, LIGHT_TEX, 1.0f, out);
}

void light_texture_core(int variant, df_u16 *out)
{
    light_picture(variant, LIGHT_CORE, LIGHT_CORE_TEX, light_core(variant), out);
}
