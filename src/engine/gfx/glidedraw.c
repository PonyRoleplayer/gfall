/*
 * What a triangle sends the card (docs/glide.md, Where a triangle's time
 * goes): the vertex filled, triangles, polygons and lines, the blend and
 * alpha states, the constant colour and its tints, each pass's own state
 * (decals, sky, water, glow, chroma, flat, the screen's pictures, a dim,
 * an overlay), and a picture bound before it is drawn.
 */

#include "engine/gfx/glide_internal.h"
#define PAL_OTHER -2
/*
 * The constant colour's RGB: the light the scene is drawn in, 0xRRGGBB.
 * White draws textures as they are. Anything else multiplies them,
 * without a gradient: see color_textured and docs/lighting.md.
 */
static GrColor_t g_tint = 0xffffffu;
/* 1 while color_flat is the colour path, so a tint change leaves it alone. */
static int g_flat_mode;
/* The decal pass is on: a tint change keeps its combine. */
static int g_decal_mode;
static int g_fade_tex;

/*
 * x and y are snapped to the 1/16 pixel the SST-1 rasterizes at, as the
 * Glide 2 guide asks. Unsnapped, two triangles that share an edge reach
 * the card a fraction apart, and its edge walker drops pixels along the
 * seam: sparkles in every wall joint. Snapped, a shared edge is shared
 * exactly and the card's fill rule leaves no gap. The occlusion seam
 * pass (sceneface.c, sceneseam.c) relies on that, and snaps its outlines the same way.
 */
static void fill_vertex(GrVertex *v, const DrawVert *s)
{
    v->x = df_snap16(s->x);
    v->y = df_snap16(s->y);
    v->z = 0.0f;
    v->r = s->r;
    v->g = s->g;
    v->b = s->b;
    v->ooz = s->ooz;
    /* Unused: alpha is a constant or the texture's. See gld_cut. */
    v->a = 255.0f;
    v->oow = s->oow;
    v->tmuvtx[0].sow = s->sow;
    v->tmuvtx[0].tow = s->tow;
    v->tmuvtx[0].oow = s->oow;
    v->tmuvtx[1].sow = 0.0f;
    v->tmuvtx[1].tow = 0.0f;
    v->tmuvtx[1].oow = s->oow;
}

void glide_triangle(const DrawVert *a, const DrawVert *b, const DrawVert *c)
{
    SETTLE;
    GrVertex va, vb, vc;

    if (!gld_opened) {
        return;
    }
    fill_vertex(&va, a);
    fill_vertex(&vb, b);
    fill_vertex(&vc, c);
    gld_api.triangle(&va, &vb, &vc);
}

/*
 * A convex planar polygon: one model face, a clipped triangle, or a
 * sprite. Each corner is converted once, not once per triangle that
 * shares it. grDrawPlanarPolygonVertexList computes the s/w, t/w, 1/w
 * gradients once, from its first three vertices, and sends only start
 * values for the rest: those parameters are exactly linear on the
 * glass across a plane. So the fan starts at the corner whose triangle
 * with its two successors has the largest area: snapping each corner
 * to 1/16 pixel moves the gradients least there.
 *
 * Glide wants the corners in one run from that start. They are converted
 * into g[0..n), and the ones before the start are copied again after the
 * end, so the run is g[start..start + n): no second copy of the whole
 * polygon, and none at all when the first corner is the start. The walk
 * round the polygon wraps with a compare, never `% n`: a divide is 46
 * cycles on the Pentium, and there were three a corner.
 */
/*
 * A corner's fields that change, into a vertex whose constant fields
 * (z, a, the second TMU's s and t) polygon set once: fill_vertex less
 * those, with x and y snapped already.
 */
static void fill_corner(GrVertex *g, const DrawVert *s, float x, float y)
{
    g->x = x;
    g->y = y;
    g->r = s->r;
    g->g = s->g;
    g->b = s->b;
    g->ooz = s->ooz;
    g->oow = s->oow;
    g->tmuvtx[0].sow = s->sow;
    g->tmuvtx[0].tow = s->tow;
    g->tmuvtx[0].oow = s->oow;
    g->tmuvtx[1].oow = s->oow;
}

static void polygon(const DrawVert *v, int n)
{
    /*
     * Static: one polygon at a time. Its constant fields are written once
     * (fill_corner leaves them); the corners are snapped first, the start
     * found from the snapped corners, and the vertices filled once in the
     * order Glide is given them, from the start round: the corners before
     * the start were copied whole after the end, 60 bytes each.
     */
    static GrVertex g[GLIDE_POLY_MAX];
    static int ready;
    float sx[GLIDE_POLY_MAX];
    float sy[GLIDE_POLY_MAX];
    df_i32 best;
    int start;
    int i;

    if (!gld_opened || n < 3 || n > GLIDE_POLY_MAX) {
        return;
    }
    if (!ready) {
        for (i = 0; i < GLIDE_POLY_MAX; i++) {
            g[i].z = 0.0f;
            /* Unused: alpha is a constant or the texture's. See gld_cut. */
            g[i].a = 255.0f;
            g[i].tmuvtx[1].sow = 0.0f;
            g[i].tmuvtx[1].tow = 0.0f;
        }
        ready = 1;
    }
    for (i = 0; i < n; i++) {
        sx[i] = df_snap16(v[i].x);
        sy[i] = df_snap16(v[i].y);
    }
    if (n == 3 || !gld_planar_on || !gld_api.planar) {
        for (i = 0; i < n; i++) {
            fill_corner(&g[i], &v[i], sx[i], sy[i]);
        }
        if (n == 3) {
            gld_api.triangle(&g[0], &g[1], &g[2]);
            return;
        }
        for (i = 1; i < n - 1; i++) {
            gld_api.triangle(&g[0], &g[i], &g[i + 1]);
        }
        return;
    }
    /*
     * The areas are |...| (fabs) and so never negative, and their bits
     * compare as they do (df_bits); best starts below any of them. Each
     * corner's two compares were an fcom and an fnstsw each.
     */
    best = df_bits(-1.0f);
    start = 0;
    for (i = 0; i < n; i++) {
        int b;
        int c;
        df_i32 area;

        b = i + 1 < n ? i + 1 : i + 1 - n;
        c = i + 2 < n ? i + 2 : i + 2 - n;
        area = df_bits(df_absf((sx[b] - sx[i]) * (sy[c] - sy[i]) - (sy[b] - sy[i]) * (sx[c] - sx[i])));
        if (area > best) {
            best = area;
            start = i;
        }
    }
    for (i = 0; i < n; i++) {
        int k;

        k = start + i < n ? start + i : start + i - n;
        fill_corner(&g[i], &v[k], sx[k], sy[k]);
    }
    gld_api.planar(n, g);
}

void glide_polygon(const DrawVert *v, int n)
{
    SETTLE;
    polygon(v, n);
}

void glide_line(const DrawVert *a, const DrawVert *b)
{
    SETTLE;
    GrVertex va, vb;

    if (!gld_opened) {
        return;
    }
    fill_vertex(&va, a);
    fill_vertex(&vb, b);
    gld_api.line(&va, &vb);
}

static void glide_blend(int on)
{
    if (!gld_opened) {
        return;
    }
    if (on) {
        gld_api.blend(
            GR_BLEND_SRC_ALPHA, GR_BLEND_ONE_MINUS_SRC_ALPHA,
            GR_BLEND_ZERO, GR_BLEND_ZERO);
        return;
    }
    gld_api.blend(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE, GR_BLEND_ZERO);
}

/* Sprites and text keep a texel only when its filtered alpha passes half. */
#define CUT_REF 127

/*
 * One place sets the alpha combine, the test, the constant, and the
 * blend, from gld_cut and gld_fade, so no mode can leave another's alpha
 * behind. Every path uses the constant or the texture alpha: never
 * GR_COMBINE_OTHER_ITERATED, which would make every triangle carry
 * alpha gradients.
 */
void gld_alpha_apply(void)
{
    int a;

    if (!gld_opened) {
        return;
    }
    a = gld_fade >= 0 ? gld_fade : 255;
    gld_api.constant(((GrColor_t)a << 24) | g_tint);
    if (gld_cut) {
        if (gld_fade >= 0 && g_fade_tex) {
            /* Texture alpha times the opacity: a fading glyph. */
            gld_api.alpha(
                GR_COMBINE_FUNCTION_SCALE_OTHER,
                GR_COMBINE_FACTOR_LOCAL,
                GR_COMBINE_LOCAL_CONSTANT,
                GR_COMBINE_OTHER_TEXTURE,
                FXFALSE);
        } else {
            gld_api.alpha(
                GR_COMBINE_FUNCTION_SCALE_OTHER,
                GR_COMBINE_FACTOR_ONE,
                GR_COMBINE_LOCAL_NONE,
                GR_COMBINE_OTHER_TEXTURE,
                FXFALSE);
        }
        gld_api.alpha_test(GR_CMP_GREATER);
        /* A fade scales alpha down, so the half test would cut it short. */
        gld_api.alpha_ref(gld_fade >= 0 ? 0 : CUT_REF);
    } else {
        gld_api.alpha(
            GR_COMBINE_FUNCTION_LOCAL,
            GR_COMBINE_FACTOR_NONE,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_NONE,
            FXFALSE);
        gld_api.alpha_test(GR_CMP_ALWAYS);
        gld_api.alpha_ref(0);
    }
    glide_blend(gld_fade >= 0);
}

void glide_sprite_alpha(int on)
{
    SETTLE;
    gld_cut = on ? 1 : 0;
    gld_alpha_apply();
}

/* The scene's colour path: texture times one, TMU0 passes its texel. */
static void color_textured(void)
{
    g_flat_mode = 0;
    /*
     * Texture times the constant colour when the scene is lit: the
     * constant is a register, so the triangles still carry no colour.
     * White keeps the plain texture path, exact and unchanged.
     */
    gld_api.color(
        GR_COMBINE_FUNCTION_SCALE_OTHER,
        g_tint == 0xffffffu ? GR_COMBINE_FACTOR_ONE : GR_COMBINE_FACTOR_LOCAL,
        GR_COMBINE_LOCAL_CONSTANT,
        GR_COMBINE_OTHER_TEXTURE,
        FXFALSE);
    gld_api.tex_combine(
        GR_TMU0,
        GR_COMBINE_FUNCTION_LOCAL,
        GR_COMBINE_FACTOR_NONE,
        GR_COMBINE_FUNCTION_LOCAL,
        GR_COMBINE_FACTOR_NONE,
        FXFALSE,
        FXFALSE);
}

/* Vertex colour only. TMU0 outputs zero, so no texel is fetched for it. */
static void color_flat(void)
{
    g_flat_mode = 1;
    gld_api.color(
        GR_COMBINE_FUNCTION_LOCAL,
        GR_COMBINE_FACTOR_NONE,
        GR_COMBINE_LOCAL_ITERATED,
        GR_COMBINE_OTHER_NONE,
        FXFALSE);
    gld_api.tex_combine(
        GR_TMU0,
        GR_COMBINE_FUNCTION_ZERO,
        GR_COMBINE_FACTOR_NONE,
        GR_COMBINE_FUNCTION_ZERO,
        GR_COMBINE_FACTOR_NONE,
        FXFALSE,
        FXFALSE);
}

/* on draws over the frame: no depth test, no depth write. */
static void depth_over(int on)
{
    gld_api.depth_func(on ? GR_CMP_ALWAYS : gld_depth_cmp);
    gld_api.depth_mask(on ? FXFALSE : FXTRUE);
}

void glide_tint(df_u32 rgb)
{
    SETTLE;
    GrColor_t was;

    rgb &= 0xffffffu;
    if (!gld_opened || rgb == g_tint) {
        g_tint = rgb;
        return;
    }
    was = g_tint;
    g_tint = rgb;
    /*
     * Only the constant carries the tint; the alpha state does not
     * change. Outdoors this runs once a face, so it is one register
     * write, not gld_alpha_apply's five calls.
     */
    gld_api.constant(((GrColor_t)(gld_fade >= 0 ? gld_fade : 255) << 24) | g_tint);
    /* Only a switch to or from white changes the combine. */
    if (!g_flat_mode && !g_decal_mode && ((was == 0xffffffu) != (rgb == 0xffffffu))) {
        color_textured();
    }
}

df_u32 glide_tinted(void)
{
    SETTLE;
    return g_tint;
}

/*
 * The light decal pass. The decal's colour is the light it adds, 0 at
 * its edge: blended DST_COLOR, ONE the pixel becomes dst + dst * src,
 * so the edge leaves the wall exactly as it was and the centre at most
 * doubles it. The texture is scaled by the tint, so street lamps can
 * fade in at dusk; white (indoors) is the texture as it is. No depth
 * write; the decal is pulled toward the eye so the depth test passes on
 * its own face. No fog: under a multiply, black fog already on the
 * wall stays right. Clamped addressing, so the falloff picture does not
 * wrap at its border.
 */
void glide_decal(int on)
{
    SETTLE;
    if (!gld_opened) {
        return;
    }
    g_decal_mode = on ? 1 : 0;
    if (on) {
        gld_api.color(
            GR_COMBINE_FUNCTION_SCALE_OTHER,
            GR_COMBINE_FACTOR_LOCAL,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_TEXTURE,
            FXFALSE);
        gld_api.blend(GR_BLEND_DST_COLOR, GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE);
        gld_api.depth_mask(FXFALSE);
        gld_api.fog_mode(GR_FOG_DISABLE);
        gld_api.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_CLAMP, GR_TEXTURECLAMP_CLAMP);
        return;
    }
    glide_blend(gld_fade >= 0);
    gld_api.depth_mask(FXTRUE);
    gld_api.fog_mode(gld_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
    gld_api.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
    color_textured();
}

void glide_water_tex(df_u32 handle, df_u32 rgb, int alpha)
{
    SETTLE;
    glide_water(1, rgb, alpha);
    if (!gld_opened || !handle) {
        return;
    }
    glide_bind(handle);
    /* The picture times the constant's colour; the alpha stays the constant's. */
    gld_api.color(
        GR_COMBINE_FUNCTION_SCALE_OTHER,
        GR_COMBINE_FACTOR_LOCAL,
        GR_COMBINE_LOCAL_CONSTANT,
        GR_COMBINE_OTHER_TEXTURE,
        FXFALSE);
    gld_api.tex_combine(
        GR_TMU0,
        GR_COMBINE_FUNCTION_LOCAL,
        GR_COMBINE_FACTOR_NONE,
        GR_COMBINE_FUNCTION_LOCAL,
        GR_COMBINE_FACTOR_NONE,
        FXFALSE,
        FXFALSE);
}

void glide_shadow(int on)
{
    SETTLE;
    if (!gld_opened) {
        return;
    }
    if (on) {
        /*
         * The texel taken toward white by the strength, multiplying what is there: src = texel * k + (1 - k), the constant's alpha k and its
         * grey 1 - k (glide_shadow_strength), then src * dst.
         */
        gld_api.color(
            GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL,
            GR_COMBINE_FACTOR_LOCAL_ALPHA,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_TEXTURE,
            FXFALSE);
        glide_shadow_strength(1.0f);
        gld_api.tex_combine(
            GR_TMU0,
            GR_COMBINE_FUNCTION_LOCAL,
            GR_COMBINE_FACTOR_NONE,
            GR_COMBINE_FUNCTION_LOCAL,
            GR_COMBINE_FACTOR_NONE,
            FXFALSE,
            FXFALSE);
        gld_api.alpha_test(GR_CMP_ALWAYS);
        gld_api.blend(GR_BLEND_DST_COLOR, GR_BLEND_ZERO, GR_BLEND_ZERO, GR_BLEND_ONE);
        gld_api.depth_func(gld_depth_cmp);
        gld_api.depth_mask(FXFALSE);
        gld_api.fog_mode(GR_FOG_DISABLE);
        gld_api.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_CLAMP, GR_TEXTURECLAMP_CLAMP);
        return;
    }
    gld_api.depth_mask(FXTRUE);
    gld_api.fog_mode(gld_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
    gld_api.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
    gld_alpha_apply();
    color_textured();
}

void glide_shadow_strength(float strength)
{
    int k, grey;

    SETTLE;
    if (!gld_opened) {
        return;
    }
    strength = strength < 0.0f ? 0.0f : (strength > 1.0f ? 1.0f : strength);
    k = df_iround(strength * 255.0f);
    grey = 255 - k;
    gld_api.constant(((GrColor_t)k << 24) | ((GrColor_t)grey << 16) | ((GrColor_t)grey << 8) | (GrColor_t)grey);
}

/*
 * The sky pass, first in the frame: the sky's palette on TMU0, no depth
 * test or write, no fog, clamped addressing, the texture times tint: the
 * walls' own combine with the constant colour, so a tinted sky costs the
 * card nothing more, and white is the texture as it is. Off puts back the
 * level's palette and the scene's state. Two palette downloads a frame,
 * 256 entries each.
 */
void glide_sky(int on, const df_u8 *rgb, df_u32 tint)
{
    SETTLE;
    FxU32 pal[256];
    int i;

    if (!gld_opened) {
        return;
    }
    if (on) {
        if (!rgb) {
            return;
        }
        for (i = 0; i < 256; i++) {
            pal[i] = ((FxU32)rgb[i * 3] << 16) | ((FxU32)rgb[i * 3 + 1] << 8)
                | (FxU32)rgb[i * 3 + 2];
        }
        gld_api.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, pal);
        gld_pal_on = PAL_OTHER;
        glide_tint(tint);
        depth_over(1);
        gld_api.fog_mode(GR_FOG_DISABLE);
        gld_api.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_CLAMP, GR_TEXTURECLAMP_CLAMP);
        return;
    }
    if (gld_have_pal) {
        gld_api.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, gld_pal);
    }
    gld_pal_on = PAL_LEVEL;
    depth_over(0);
    gld_api.fog_mode(gld_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
    gld_api.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
}

void glide_water(int on, df_u32 rgb, int alpha)
{
    SETTLE;
    if (!gld_opened) {
        return;
    }
    if (on) {
        alpha = alpha < 0 ? 0 : (alpha > 255 ? 255 : alpha);
        /* The constant's colour and alpha alone: no texel, no vertex colour. */
        gld_api.constant(((GrColor_t)alpha << 24) | (GrColor_t)(rgb & 0xffffffu));
        gld_api.color(
            GR_COMBINE_FUNCTION_LOCAL,
            GR_COMBINE_FACTOR_NONE,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_NONE,
            FXFALSE);
        gld_api.alpha(
            GR_COMBINE_FUNCTION_LOCAL,
            GR_COMBINE_FACTOR_NONE,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_NONE,
            FXFALSE);
        gld_api.tex_combine(
            GR_TMU0,
            GR_COMBINE_FUNCTION_ZERO,
            GR_COMBINE_FACTOR_NONE,
            GR_COMBINE_FUNCTION_ZERO,
            GR_COMBINE_FACTOR_NONE,
            FXFALSE,
            FXFALSE);
        gld_api.alpha_test(GR_CMP_ALWAYS);
        glide_blend(1);
        gld_api.depth_func(gld_depth_cmp);
        gld_api.depth_mask(FXFALSE);
        return;
    }
    gld_api.depth_mask(FXTRUE);
    gld_alpha_apply();
    color_textured();
}

void glide_glow(int on, df_u32 rgb)
{
    SETTLE;
    FxU32 pal[256];
    int i;

    if (!gld_opened) {
        return;
    }
    if (on) {
        for (i = 0; i < 256; i++) {
            pal[i] = 0;
        }
        pal[MIP_GLASS] = (FxU32)(rgb & 0xffffffu);
        gld_api.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, pal);
        gld_pal_on = PAL_OTHER;
        gld_api.color(
            GR_COMBINE_FUNCTION_SCALE_OTHER,
            GR_COMBINE_FACTOR_LOCAL,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_TEXTURE,
            FXFALSE);
        gld_api.blend(GR_BLEND_ONE, GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE);
        gld_api.depth_mask(FXFALSE);
        gld_api.depth_func(gld_wbuf ? GR_CMP_LEQUAL : GR_CMP_GEQUAL);
        gld_api.fog_mode(GR_FOG_DISABLE);
        return;
    }
    if (gld_have_pal) {
        gld_api.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, gld_pal);
    }
    gld_pal_on = PAL_LEVEL;
    glide_blend(gld_fade >= 0);
    gld_api.depth_mask(FXTRUE);
    gld_api.depth_func(gld_depth_cmp);
    gld_api.fog_mode(gld_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
    color_textured();
}

int glide_chroma_ok(void)
{
    SETTLE;
    return gld_opened && gld_api.chroma_mode && gld_api.chroma_value;
}

/*
 * A pixel whose colour out of the colour combine is rgb is not written.
 * The screen's cutout pictures (docs/pictures.md): P_8 with index 0 the
 * key, point sampled, the texel passed through as it is (tint white), so
 * the key reaches the test unchanged.
 */
void glide_chroma(int on, df_u32 rgb)
{
    SETTLE;
    if (!glide_chroma_ok()) {
        return;
    }
    if (on) {
        gld_api.chroma_value(gld_pack_rgb((int)((rgb >> 16) & 0xffu), (int)((rgb >> 8) & 0xffu), (int)(rgb & 0xffu)));
        gld_api.chroma_mode(GR_CHROMAKEY_ENABLE);
        return;
    }
    gld_api.chroma_mode(GR_CHROMAKEY_DISABLE);
}

void glide_flat(int on)
{
    SETTLE;
    if (!gld_opened) {
        return;
    }
    if (on) {
        color_flat();
        return;
    }
    color_textured();
}

/*
 * on: untextured iterated colour whose depth is written whatever is there
 * already, so a rectangle drawn this way is cleared to its colour and its
 * depth (gfx_automap's ground before its map). 0 restores the room.
 */
void glide_flat_reset(int on)
{
    SETTLE;
    if (!gld_opened) {
        return;
    }
    gld_api.depth_func(on ? GR_CMP_ALWAYS : gld_depth_cmp);
    gld_api.depth_mask(FXTRUE);
    if (on) {
        color_flat();
        return;
    }
    color_textured();
}

void glide_point_sample(int on)
{
    SETTLE;
    if (!gld_opened) {
        return;
    }
    gld_api.tex_filter(GR_TMU0, on ? GR_TEXTUREFILTER_POINT_SAMPLED : GR_TEXTUREFILTER_BILINEAR,
                     on ? GR_TEXTUREFILTER_POINT_SAMPLED : GR_TEXTUREFILTER_BILINEAR);
}

void glide_ui(int on)
{
    SETTLE;
    if (!gld_opened) {
        return;
    }
    depth_over(on);
    color_textured();
    if (on) {
        gld_api.tex_filter(GR_TMU0, GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED);
        return;
    }
    gld_api.tex_filter(GR_TMU0, GR_TEXTUREFILTER_BILINEAR, GR_TEXTUREFILTER_BILINEAR);
}

void glide_opacity(int alpha, int texture)
{
    SETTLE;
    if (alpha < 0) {
        gld_fade = -1;
        gld_alpha_apply();
        return;
    }
    if (alpha > 255) {
        alpha = 255;
    }
    gld_fade = alpha;
    g_fade_tex = texture ? 1 : 0;
    gld_alpha_apply();
}

void glide_dim(int on, int alpha)
{
    SETTLE;
    if (!gld_opened) {
        return;
    }
    if (on) {
        if (alpha < 0) {
            alpha = 0;
        }
        glide_overlay(1);
        glide_opacity(alpha, 0);
        return;
    }
    glide_opacity(-1, 0);
    glide_overlay(0);
}

void glide_plate(int on)
{
    SETTLE;
    /* 191/255 is about 75% opacity. */
    glide_dim(on, 191);
}

void glide_overlay(int on)
{
    SETTLE;
    if (!gld_opened) {
        return;
    }
    depth_over(on);
    if (on) {
        color_flat();
        return;
    }
    color_textured();
}

static void bind(df_u32 handle)
{
    int i;

    i = (int)handle;
    if (!gld_opened || i < 0 || i >= gld_ntex || !gld_tex[i].live || i == gld_bound) {
        return;
    }
    gld_api.tex_source(GR_TMU0, gld_tex[i].addr, GR_MIPMAPLEVELMASK_BOTH, &gld_tex[i].info);
    gld_bound = i;
}

void glide_bind(df_u32 handle)
{
    SETTLE;
    bind(handle);
}

void glide_pic_quad(df_u32 handle, const DrawVert *v, int n)
{
    /* No settle: this is the held state's own draw. */
    bind(handle);
    polygon(v, n);
}
