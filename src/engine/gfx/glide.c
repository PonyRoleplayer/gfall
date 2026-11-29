/*
 * The card's state (docs/glide.md, Glide's files): the hold and SETTLE,
 * depth and the W-buffer, planar polygons, vsync, the background and the
 * sky's colour, the fog table, the clear, the swap and the frames queued,
 * Alt-Tab, and the frame buffer read and written. Opening the card is
 * glideopen.c's, its texture memory glidetex.c's, and what a triangle
 * sends it glidedraw.c's.
 */

#include "engine/gfx/glide_internal.h"

typedef char gfall_two_tmus[(GLIDE_NUM_TMU == 2) ? 1 : -1];
typedef char gfall_vertex_is_glide2[
    (sizeof(GrVertex) == (9 + 3 * GLIDE_NUM_TMU) * sizeof(float)) ? 1 : -1];
typedef char gfall_fog_table_is_64[(GR_FOG_TABLE_SIZE == 64) ? 1 : -1];

GlideApi gld_api;
int gld_opened;
int gld_fog = 1;
static float g_fog_near = DF_FOG_NEAR;
static float g_fog_far = DF_FOG_FAR;
const char *gld_why = "glide failed";
static GrColor_t g_clear_color;
/*
 * The sky's horizon colour, while an outdoor place draws its sky: the
 * clear and the fog take it instead of the viewer's background, so the
 * far town fades into the bottom of the sky. See docs/daylight.md.
 */
static GrColor_t g_sky_color;
static int g_sky_color_on;
/* The level's palette, kept so the sky pass can put it back. */
FxU32 gld_pal[256];
int gld_have_pal;
int gld_pal_on = PAL_LEVEL;
/*
 * Alpha state. Models take a constant alpha, not the iterated one, so
 * the triangle setup never computes or sends alpha gradients for them.
 * gld_cut is on for sprites and text: alpha comes from the texture and
 * is tested. gld_fade is a blend opacity 0..255, or -1 for no blending;
 * it lives in the constant colour too, never in the vertices.
 */
int gld_cut;
int gld_fade = -1;
/*
 * Depth. W-buffering stores the 1/w every textured vertex already
 * carries, as a 16-bit float, so precision follows distance. It also
 * drops ooz from each triangle's parameters. Z-buffering is linear in
 * 1/z: with camera_project's near-scaled ooz a depth step is z^2 /
 * (65535 * DF_NEAR), 4 units at 1000 and 256 at 8192. See docs/glide.md.
 */
int gld_wbuf = 1;
GrCmpFnc_t gld_depth_cmp = GR_CMP_LESS;
static FxU16 g_depth_far = GR_WDEPTHVALUE_FARTHEST;
int gld_planar_on = 1;
/* Mip chains on uploads and GR_MIPMAP_NEAREST. texcache reads it. */
int gld_mip = 1;
/* Handle of the texture on TMU0, so a repeat bind is free. -1 none. */
int gld_bound = -1;
df_u32 gld_addr;
df_u32 gld_addr_max;
/*
 * texcap: a debug ceiling on TMU0, in bytes from grTexMinAddress, so a
 * card with a 4 MB TMU can show what a 2 MB Voodoo 1 gets. 0 is the
 * card's own grTexMaxAddress. See docs/memory.md.
 */
df_u32 gld_tex_cap;
df_u32 gld_addr_card;
int gld_ntex;
df_u32 gld_mark_addr;
int gld_mark_ntex;
/*
 * grBufferSwap(1) waits for the vertical retrace. At 60 Hz a frame that
 * takes 17 ms then shows at 30 fps, so a counter that averages swaps
 * reads values like 35 that the scene never ran at. 0 swaps at once,
 * tearing, and the counter then reads the real rate.
 */
int gld_vsync = 1;
/*
 * Swaps the card may have queued once one is sent: the driver lets the
 * CPU run frames ahead of the picture, and each frame queued is one more
 * frame between the mouse and the glass. 1 lets the CPU make the next
 * frame while the card draws this one, and no more. 3 is the driver's
 * own depth, no wait (docs/glide.md, Frames queued).
 */
int gld_swap_ahead = 1;
/* The open mode's refresh in hertz: with vsync, what already paces the swap (pace.h). */
int gld_hz = 60;

/*
 * A state left on between draws (glide_hold): the screen's pictures',
 * set once for a run of picture draws instead of on and off for each
 * glyph (docs/pictures.md, Batching). release puts the card back as
 * everything else expects it. Every public call here but the held
 * draw's own (glide_pic_quad, glide_pic_palette) and the hold's calls
 * settles first: whoever comes next, a model, a rectangle, a tint, a
 * query, the swap, finds the card as it was before the pictures.
 * SETTLE is a declaration, so it can open a function's block in C90.
 */
void (*gld_held)(void);

void glide_hold(void (*release)(void))
{
    if (gld_held != release) {
        settle();
    }
    gld_held = release;
}

int glide_held(void (*release)(void))
{
    return release && gld_held == release;
}

void glide_settle(void)
{
    settle();
}

void gld_depth_apply(void)
{
    gld_depth_cmp = gld_wbuf ? GR_CMP_LESS : GR_CMP_GREATER;
    g_depth_far = gld_wbuf ? GR_WDEPTHVALUE_FARTHEST : GR_ZDEPTHVALUE_FARTHEST;
    if (!gld_opened) {
        return;
    }
    gld_api.depth_mode(gld_wbuf ? GR_DEPTHBUFFER_WBUFFER : GR_DEPTHBUFFER_ZBUFFER);
    gld_api.depth_func(gld_depth_cmp);
}

void glide_set_wbuffer(int on)
{
    SETTLE;
    gld_wbuf = on ? 1 : 0;
    gld_depth_apply();
}

int glide_wbuffer(void)
{
    SETTLE;
    return gld_wbuf;
}

void glide_set_planar(int on)
{
    SETTLE;
    gld_planar_on = on ? 1 : 0;
}

int glide_planar(void)
{
    SETTLE;
    return gld_planar_on && gld_api.planar;
}

void glide_set_vsync(int on)
{
    SETTLE;
    gld_vsync = on ? 1 : 0;
}

int glide_vsync(void)
{
    SETTLE;
    return gld_vsync;
}

static int clamp_byte(int v)
{
    if (v < 0) {
        return 0;
    }
    if (v > 255) {
        return 255;
    }
    return v;
}

GrColor_t gld_pack_rgb(int r, int g, int b)
{
    /* grSstWinOpen was asked for GR_COLORFORMAT_ARGB. */
    return ((GrColor_t)clamp_byte(r) << 16)
        | ((GrColor_t)clamp_byte(g) << 8)
        | (GrColor_t)clamp_byte(b);
}

static GrColor_t clear_color(void)
{
    return g_sky_color_on ? g_sky_color : g_clear_color;
}

void glide_background(int r, int g, int b)
{
    SETTLE;
    g_clear_color = gld_pack_rgb(r, g, b);
    if (gld_opened && gld_api.fog_color) {
        gld_api.fog_color(clear_color());
    }
}

void glide_sky_color(int on, int r, int g, int b)
{
    SETTLE;
    GrColor_t was;

    was = clear_color();
    g_sky_color_on = on ? 1 : 0;
    if (on) {
        g_sky_color = gld_pack_rgb(r, g, b);
    }
    if (gld_opened && gld_api.fog_color && clear_color() != was) {
        gld_api.fog_color(clear_color());
    }
}

void gld_fog_upload(void)
{
    GrFog_t table[GR_FOG_TABLE_SIZE];
    int i;
    float span;

    if (!gld_opened || !gld_api.fog_table || !gld_api.fog_mode) {
        return;
    }
    span = g_fog_far - g_fog_near;
    if (span < 1.0f) {
        span = 1.0f;
    }
    for (i = 0; i < GR_FOG_TABLE_SIZE; i++) {
        int q;
        float w;
        float density;

        q = i >> 2;
        w = (float)(8u << q) / (float)(8 - (i & 3));
        density = (w - g_fog_near) / span;
        if (density < 0.0f) {
            density = 0.0f;
        }
        if (density > 1.0f) {
            density = 1.0f;
        }
        table[i] = (GrFog_t)(density * 255.0f);
    }
    gld_api.fog_color(clear_color());
    gld_api.fog_table(table);
    gld_api.fog_mode(gld_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
}

void glide_fog(int on)
{
    SETTLE;
    gld_fog = on ? 1 : 0;
    if (gld_opened && gld_api.fog_mode) {
        gld_api.fog_mode(gld_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
    }
}

void glide_fog_range(float near_z, float far_z)
{
    SETTLE;
    if (near_z < 1.0f) {
        near_z = 1.0f;
    }
    if (far_z < near_z + 1.0f) {
        far_z = near_z + 1.0f;
    }
    g_fog_near = near_z;
    g_fog_far = far_z;
    gld_fog_upload();
}

int glide_fog_on(void)
{
    SETTLE;
    return gld_fog;
}

void glide_clear(void)
{
    SETTLE;
    if (!gld_opened) {
        return;
    }
    gld_api.clear(clear_color(), 0, g_depth_far);
}

void glide_swap(void)
{
    SETTLE;
    /* Every swap counted, and held to the frame limit (pace.h). */
    pace_swap(gld_vsync ? gld_hz : 0);
    gld_api.swap(gld_vsync ? 1 : 0);
    /* The wait shows in PROF_SWAP, where the card's time already does. */
    if (gld_api.pending && gld_swap_ahead < 3) {
        while (gld_api.pending() > gld_swap_ahead) {
        }
    }
}

void glide_activate(int on)
{
    SETTLE;
    if (!gld_opened || !gld_api.control) {
        return;
    }
    /* The pass-through: the monitor back to the desktop's card, or to the Voodoo. Its memory is kept. */
    gld_api.control(on ? GR_CONTROL_ACTIVATE : GR_CONTROL_DEACTIVATE);
    log_print(LOG_INFO, "glide: %s", on ? "the screen is back" : "the screen given back to the desktop");
}

void glide_set_swap_ahead(int n)
{
    SETTLE;
    gld_swap_ahead = n < 0 ? 0 : (n > 3 ? 3 : n);
}

int glide_swap_ahead(void)
{
    SETTLE;
    return gld_swap_ahead;
}

int glide_lfb_read(void *dst, int stride_bytes)
{
    SETTLE;
    if (!gld_opened || !dst || !gld_api.lfb_read || stride_bytes < 2) {
        return 0;
    }
    return gld_api.lfb_read(
        GR_BUFFER_FRONTBUFFER, 0, 0,
        (FxU32)df_view_w(), (FxU32)df_view_h(),
        (FxU32)stride_bytes, dst) ? 1 : 0;
}

int glide_lfb_write(const void *src, int stride_bytes)
{
    SETTLE;
    if (!gld_opened || !src || !gld_api.lfb_write || stride_bytes < 2) {
        return 0;
    }
    return gld_api.lfb_write(
        GR_BUFFER_BACKBUFFER, 0, 0, GR_LFB_SRC_FMT_565,
        (FxU32)df_view_w(), (FxU32)df_view_h(),
        (FxI32)stride_bytes, (void *)src) ? 1 : 0;
}
