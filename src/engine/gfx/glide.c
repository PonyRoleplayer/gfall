/*
 * Glide 2 binding. Retail glide2x.dll exports plain stdcall names, so the
 * loader tries the plain name, the @N name, and the _name@N name.
 */

#define WINVER 0x0400
#define _WIN32_WINNT 0x0400
#define WIN32_LEAN_AND_MEAN
#define FX_GLIDE_NO_FUNC_PROTO

#include <windows.h>
#include <glide.h>

#include "engine/gfx/glide.h"
#include "engine/gfx/mip.h"
#include "engine/gfx/pace.h"
#include "engine/core/log.h"
#include "engine/core/mem.h"

typedef char gfall_two_tmus[(GLIDE_NUM_TMU == 2) ? 1 : -1];
typedef char gfall_vertex_is_glide2[
    (sizeof(GrVertex) == (9 + 3 * GLIDE_NUM_TMU) * sizeof(float)) ? 1 : -1];
typedef char gfall_fog_table_is_64[(GR_FOG_TABLE_SIZE == 64) ? 1 : -1];

/*
 * One entry per uploaded map. A place keeps a small copy of every
 * picture, then a second copy of the ones close to the camera.
 * The image table is TEXCACHE_PICTURES in texcache.h (1024). This array
 * has to hold that table, the font, and the near copies.
 */
/* Records: a place's pictures, or a streamed world's two copies of each (docs/streaming.md). */
#define GPU_SLOTS 4608

typedef void (FX_CALL *gr_init_fn)(void);
typedef void (FX_CALL *gr_shutdown_fn)(void);
typedef FxBool (FX_CALL *gr_query_fn)(GrHwConfiguration *hw);
typedef void (FX_CALL *gr_select_fn)(int which);
typedef FxBool (FX_CALL *gr_open_fn)(
    FxU32 hwnd, GrScreenResolution_t res, GrScreenRefresh_t refresh,
    GrColorFormat_t fmt, GrOriginLocation_t origin, int n_color, int n_aux);
typedef void (FX_CALL *gr_close_fn)(void);
typedef void (FX_CALL *gr_cull_fn)(GrCullMode_t mode);
typedef void (FX_CALL *gr_depth_mode_fn)(GrDepthBufferMode_t mode);
typedef void (FX_CALL *gr_depth_func_fn)(GrCmpFnc_t func);
typedef void (FX_CALL *gr_depth_mask_fn)(FxBool mask);
typedef void (FX_CALL *gr_color_fn)(
    GrCombineFunction_t function, GrCombineFactor_t factor,
    GrCombineLocal_t local, GrCombineOther_t other, FxBool invert);
typedef void (FX_CALL *gr_clear_fn)(GrColor_t color, GrAlpha_t alpha, FxU16 depth);
typedef void (FX_CALL *gr_swap_fn)(int interval);
typedef void (FX_CALL *gr_tri_fn)(const GrVertex *a, const GrVertex *b, const GrVertex *c);
typedef FxU32 (FX_CALL *gr_tex_calc_fn)(
    GrLOD_t lodmin, GrLOD_t lodmax, GrAspectRatio_t aspect, GrTextureFormat_t fmt);
typedef FxU32 (FX_CALL *gr_tex_mem_fn)(FxU32 even_odd, GrTexInfo *info);
typedef FxU32 (FX_CALL *gr_tex_min_fn)(GrChipID_t tmu);
typedef FxU32 (FX_CALL *gr_tex_max_fn)(GrChipID_t tmu);
typedef void (FX_CALL *gr_tex_source_fn)(
    GrChipID_t tmu, FxU32 start, FxU32 even_odd, GrTexInfo *info);
typedef void (FX_CALL *gr_tex_clamp_fn)(
    GrChipID_t tmu, GrTextureClampMode_t s, GrTextureClampMode_t t);
typedef void (FX_CALL *gr_tex_combine_fn)(
    GrChipID_t tmu,
    GrCombineFunction_t rgb_fn, GrCombineFactor_t rgb_fac,
    GrCombineFunction_t a_fn, GrCombineFactor_t a_fac,
    FxBool rgb_inv, FxBool a_inv);
typedef void (FX_CALL *gr_tex_filter_fn)(
    GrChipID_t tmu, GrTextureFilterMode_t minf, GrTextureFilterMode_t magf);
typedef void (FX_CALL *gr_tex_down_fn)(
    GrChipID_t tmu, FxU32 start, FxU32 even_odd, GrTexInfo *info);
typedef void (FX_CALL *gr_tex_table_fn)(GrChipID_t tmu, GrTexTable_t type, void *data);
typedef void (FX_CALL *gr_tex_mip_fn)(GrChipID_t tmu, GrMipMapMode_t mode, FxBool blend);
typedef void (FX_CALL *gr_fog_mode_fn)(GrFogMode_t mode);
typedef void (FX_CALL *gr_fog_color_fn)(GrColor_t color);
typedef void (FX_CALL *gr_fog_table_fn)(const GrFog_t *table);
typedef void (FX_CALL *gr_alpha_fn)(
    GrCombineFunction_t function, GrCombineFactor_t factor,
    GrCombineLocal_t local, GrCombineOther_t other, FxBool invert);
typedef void (FX_CALL *gr_alpha_test_fn)(GrCmpFnc_t function);
typedef void (FX_CALL *gr_alpha_ref_fn)(GrAlpha_t value);
typedef void (FX_CALL *gr_blend_fn)(
    GrAlphaBlendFnc_t rgb_sf, GrAlphaBlendFnc_t rgb_df,
    GrAlphaBlendFnc_t alpha_sf, GrAlphaBlendFnc_t alpha_df);
typedef void (FX_CALL *gr_line_fn)(const GrVertex *a, const GrVertex *b);
typedef void (FX_CALL *gr_planar_fn)(int nverts, const GrVertex vlist[]);
typedef int (FX_CALL *gr_pending_fn)(void);
typedef FxBool (FX_CALL *gr_control_fn)(FxU32 code);
typedef void (FX_CALL *gr_constant_fn)(GrColor_t value);
typedef FxBool (FX_CALL *gr_lfb_read_fn)(
    GrBuffer_t src, FxU32 x, FxU32 y, FxU32 w, FxU32 h, FxU32 stride, void *dst);
typedef FxBool (FX_CALL *gr_lfb_write_fn)(
    GrBuffer_t dst, FxU32 x, FxU32 y, GrLfbSrcFmt_t fmt,
    FxU32 w, FxU32 h, FxI32 stride, void *src);
typedef void (FX_CALL *gr_chroma_mode_fn)(GrChromakeyMode_t mode);
typedef void (FX_CALL *gr_chroma_value_fn)(GrColor_t value);

static struct {
    HMODULE dll;
    gr_init_fn init;
    gr_shutdown_fn shutdown;
    gr_query_fn query;
    gr_select_fn select;
    gr_open_fn open;
    gr_close_fn close;
    gr_cull_fn cull;
    gr_depth_mode_fn depth_mode;
    gr_depth_func_fn depth_func;
    gr_depth_mask_fn depth_mask;
    gr_color_fn color;
    gr_clear_fn clear;
    gr_swap_fn swap;
    gr_tri_fn triangle;
    gr_tex_calc_fn tex_calc;
    gr_tex_mem_fn tex_mem;
    gr_tex_min_fn tex_min;
    gr_tex_max_fn tex_max;
    gr_tex_source_fn tex_source;
    gr_tex_clamp_fn tex_clamp;
    gr_tex_combine_fn tex_combine;
    gr_tex_filter_fn tex_filter;
    gr_tex_down_fn tex_down;
    gr_tex_table_fn tex_table;
    gr_tex_mip_fn tex_mip;
    gr_fog_mode_fn fog_mode;
    gr_fog_color_fn fog_color;
    gr_fog_table_fn fog_table;
    gr_alpha_fn alpha;
    gr_alpha_test_fn alpha_test;
    gr_alpha_ref_fn alpha_ref;
    gr_blend_fn blend;
    gr_line_fn line;
    gr_planar_fn planar;
    gr_pending_fn pending;
    gr_control_fn control;
    gr_constant_fn constant;
    gr_lfb_read_fn lfb_read;
    gr_lfb_write_fn lfb_write;
    gr_chroma_mode_fn chroma_mode;
    gr_chroma_value_fn chroma_value;
} glide;

static int g_inited;
static int g_opened;
static int g_fog = 1;
static float g_fog_near = DF_FOG_NEAR;
static float g_fog_far = DF_FOG_FAR;
static const char *g_why = "glide failed";
static GrColor_t g_clear_color;
/*
 * The sky's horizon colour, while an outdoor place draws its sky: the
 * clear and the fog take it instead of the viewer's background, so the
 * far town fades into the bottom of the sky. See docs/daylight.md.
 */
static GrColor_t g_sky_color;
static int g_sky_color_on;
/* The level's palette, kept so the sky pass can put it back. */
static FxU32 g_pal[256];
static int g_have_pal;
/* The level palette's glass entry (MIP_GLASS), glide_glass: black but outdoors by day. */
static FxU32 g_glass_rgb;
/*
 * Which palette TMU0 holds: PAL_LEVEL the level's, PAL_OTHER the sky's
 * or the glow's, or a picture palette's key (glide_pic_palette: a slot
 * and its version), so a run of pictures under one palette sends it once
 * and a slot whose colours changed is sent again.
 */
#define PAL_LEVEL -1
#define PAL_OTHER -2
static int g_pal_on = PAL_LEVEL;
/*
 * Alpha state. Models take a constant alpha, not the iterated one, so
 * the triangle setup never computes or sends alpha gradients for them.
 * g_cut is on for sprites and text: alpha comes from the texture and
 * is tested. g_fade is a blend opacity 0..255, or -1 for no blending;
 * it lives in the constant colour too, never in the vertices.
 */
static int g_cut;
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
static int g_fade = -1;
static int g_fade_tex;
/*
 * Depth. W-buffering stores the 1/w every textured vertex already
 * carries, as a 16-bit float, so precision follows distance. It also
 * drops ooz from each triangle's parameters. Z-buffering is linear in
 * 1/z: with camera_project's near-scaled ooz a depth step is z^2 /
 * (65535 * DF_NEAR), 4 units at 1000 and 256 at 8192. See docs/glide.md.
 */
static int g_wbuf = 1;
static GrCmpFnc_t g_depth_cmp = GR_CMP_LESS;
static FxU16 g_depth_far = GR_WDEPTHVALUE_FARTHEST;
static int g_planar_on = 1;
/* Mip chains on uploads and GR_MIPMAP_NEAREST. texcache reads it. */
static int g_mip = 1;
/* Handle of the texture on TMU0, so a repeat bind is free. -1 none. */
static int g_bound = -1;
static df_u32 g_addr;
static df_u32 g_addr_max;
/*
 * texcap: a debug ceiling on TMU0, in bytes from grTexMinAddress, so a
 * card with a 4 MB TMU can show what a 2 MB Voodoo 1 gets. 0 is the
 * card's own grTexMaxAddress. See docs/memory.md.
 */
static df_u32 g_tex_cap;
static df_u32 g_addr_card;
static int g_ntex;
static df_u32 g_mark_addr;
static int g_mark_ntex;
/*
 * grBufferSwap(1) waits for the vertical retrace. At 60 Hz a frame that
 * takes 17 ms then shows at 30 fps, so a counter that averages swaps
 * reads values like 35 that the scene never ran at. 0 swaps at once,
 * tearing, and the counter then reads the real rate.
 */
static int g_vsync = 1;
/*
 * Swaps the card may have queued once one is sent: the driver lets the
 * CPU run frames ahead of the picture, and each frame queued is one more
 * frame between the mouse and the glass. 1 lets the CPU make the next
 * frame while the card draws this one, and no more. 3 is the driver's
 * own depth, no wait (docs/glide.md, Frames queued).
 */
static int g_swap_ahead = 1;
/* The open mode's refresh in hertz: with vsync, what already paces the swap (pace.h). */
static int g_hz = 60;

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
static void (*g_held)(void);

static int settle(void)
{
    void (*release)(void);

    release = g_held;
    if (release) {
        g_held = 0;
        release();
    }
    return 0;
}

#define SETTLE int settled_ __attribute__((unused)) = settle()

void glide_hold(void (*release)(void))
{
    if (g_held != release) {
        settle();
    }
    g_held = release;
}

int glide_held(void (*release)(void))
{
    return release && g_held == release;
}

void glide_settle(void)
{
    settle();
}
/* Which export spelling find_export matched last: 0 plain, 1 @N, 2 _name@N. */
static int g_form;
/* What grSstQueryHardware said, for glide_report. */
static GrHwConfiguration g_hw;
static int g_have_hw;

/*
 * The modes the game may ask for, all square pixels on a 4:3 screen: the
 * view's width over its height is 4/3, so one focal length serves both
 * axes. 320 x 200 and 640 x 400 have tall pixels and wait for a vertical
 * focal length of their own. A Voodoo 1 holds two colour buffers and the
 * depth buffer in its frame buffer, 2 bytes a pixel each: 640 x 480 is
 * 1.8 MB of a 2 MB board, 800 x 600 2.7 MB, so it needs a 4 MB one.
 *
 * Which a board shows: the Voodoo Graphics (SST-1) and the Voodoo 2 have
 * no video timing below 512 x 384 (512 x 256 is an arcade timing), so
 * for them 320 x 240 and 400 x 300 are not listed: on the user's 86Box
 * Voodoo 1, 512 x 384 and 640 x 480 opened and those two did not; Glide
 * 2.46's SST-1 settings offer only 512 x 384, 640 x 480 and 800 x 600.
 * The small ones are listed only for a board known to be neither (an
 * SST-96, or a type this table does not know). Before glide_open's query
 * the board is unknown and only the modes every Voodoo has are listed.
 * A board that still refuses a listed mode at open gets 640 x 480
 * (glide_open). The frame buffer is apart from the texture memory: a
 * smaller mode leaves the TMU's 2 MB as it was.
 */
typedef struct GlideMode {
    short w;
    short h;
    GrScreenResolution_t res;
    /* MB of frame buffer it needs: 2 for all but 800 x 600. */
    short fb_mb;
    /* 1: below 512 x 384, which an SST-1 or a Voodoo 2 has no timing for. */
    short low;
    /* 1: a probe, never listed, opened only when asked for by its size. */
    short hidden;
    GrScreenRefresh_t refresh;
    /* The refresh in hertz, for the log. */
    short hz;
} GlideMode;

/*
 * 640 x 400 is a probe (docs/glide.md, The screen's mode): the SST-1's
 * init code is remembered, not checked, to time it at 70 Hz and up but
 * not 60, so it is asked for at 70. Its pixels are 1.2 times taller than
 * wide on a 4:3 screen and nothing corrects that yet: the picture is
 * stretched up and down. It is opened only when a game asks for it by
 * hand (gfall.cfg's resolution=640x400), so the log says whether a board
 * has it before anything is built for it.
 */
static const GlideMode g_modes[] = {
    { 320, 240, GR_RESOLUTION_320x240, 2, 1, 0, GR_REFRESH_60Hz, 60 },
    { 400, 300, GR_RESOLUTION_400x300, 2, 1, 0, GR_REFRESH_60Hz, 60 },
    { 512, 384, GR_RESOLUTION_512x384, 2, 0, 0, GR_REFRESH_60Hz, 60 },
    { 640, 400, GR_RESOLUTION_640x400, 2, 0, 1, GR_REFRESH_70Hz, 70 },
    { 640, 480, GR_RESOLUTION_640x480, 2, 0, 0, GR_REFRESH_60Hz, 60 },
    { 800, 600, GR_RESOLUTION_800x600, 4, 0, 0, GR_REFRESH_60Hz, 60 }
};
#define MODE_COUNT ((int)(sizeof(g_modes) / sizeof(g_modes[0])))
/* 640 x 480: what every program opens unless asked. */
#define MODE_DEFAULT 4

static int g_want_w = 640;
static int g_want_h = 480;

/* MB of frame buffer on the board found, 0 before glide_open's query. */
static int board_fb_mb(void)
{
    if (!g_have_hw || g_hw.num_sst < 1) {
        return 0;
    }
    if (g_hw.SSTs[0].type == GR_SSTTYPE_VOODOO || g_hw.SSTs[0].type == GR_SSTTYPE_Voodoo2) {
        return g_hw.SSTs[0].sstBoard.VoodooConfig.fbRam;
    }
    if (g_hw.SSTs[0].type == GR_SSTTYPE_SST96) {
        return g_hw.SSTs[0].sstBoard.SST96Config.fbRam;
    }
    return 0;
}

/* 1 when a board was found and it is neither an SST-1 nor a Voodoo 2: one that may have the modes below 512 x 384. */
static int board_has_low(void)
{
    return g_have_hw && g_hw.num_sst >= 1 && g_hw.SSTs[0].type != GR_SSTTYPE_VOODOO
        && g_hw.SSTs[0].type != GR_SSTTYPE_Voodoo2;
}

/*
 * 1 when mode m may be listed and asked for: a low mode only on a board
 * that may have it, a mode past 2 MB of frame buffer only on a board
 * known to have that much, the rest always.
 */
static int mode_allowed(int m)
{
    if (g_modes[m].low && !board_has_low()) {
        return 0;
    }
    return g_modes[m].fb_mb <= 2 || board_fb_mb() >= g_modes[m].fb_mb;
}

/* 1 when mode m is shown to a game's selector: allowed, and not a probe. */
static int mode_listed(int m)
{
    return mode_allowed(m) && !g_modes[m].hidden;
}

void glide_want_mode(int w, int h)
{
    SETTLE;
    g_want_w = w;
    g_want_h = h;
}

int glide_mode_count(void)
{
    SETTLE;
    int n;
    int m;

    n = 0;
    for (m = 0; m < MODE_COUNT; m++) {
        n += mode_listed(m);
    }
    return n;
}

int glide_mode(int i, int *w, int *h)
{
    SETTLE;
    int m;

    for (m = 0; m < MODE_COUNT; m++) {
        if (!mode_listed(m)) {
            continue;
        }
        if (i-- == 0) {
            *w = g_modes[m].w;
            *h = g_modes[m].h;
            return 1;
        }
    }
    return 0;
}

/* grSstWinOpen in mode m: double buffered, one aux buffer (depth), lower left origin. */
static int open_mode(void *hwnd, int m)
{
    return glide.open(
        (FxU32)(UINT_PTR)hwnd,
        g_modes[m].res,
        g_modes[m].refresh,
        GR_COLORFORMAT_ARGB,
        GR_ORIGIN_LOWER_LEFT,
        2,
        1) ? 1 : 0;
}

static struct {
    df_u32 addr;
    GrTexInfo info;
    int live;
} g_tex[GPU_SLOTS];

static FARPROC find_export(HMODULE dll, const char *plain, const char *atn, const char *uscore)
{
    FARPROC sym;

    sym = GetProcAddress(dll, plain);
    if (sym) {
        g_form = 0;
        return sym;
    }
    sym = GetProcAddress(dll, atn);
    if (sym) {
        g_form = 1;
        return sym;
    }
    g_form = 2;
    return GetProcAddress(dll, uscore);
}

#define BIND(dst, ty, plain, atn, uscore) \
    do { \
        FARPROC sym; \
        sym = find_export(glide.dll, plain, atn, uscore); \
        if (!sym) { \
            g_why = "glide2x.dll has no " plain; \
            log_text(LOG_ERROR, g_why); \
            FreeLibrary(glide.dll); \
            glide.dll = 0; \
            return 0; \
        } \
        dst = (ty)sym; \
    } while (0)

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcast-function-type"
static int load_glide(void)
{
    glide.dll = LoadLibraryA("glide2x.dll");
    if (!glide.dll) {
        g_why = "Could not load glide2x.dll.";
        log_text(LOG_ERROR, g_why);
        return 0;
    }
    BIND(glide.init, gr_init_fn, "grGlideInit", "grGlideInit@0", "_grGlideInit@0");
    {
        static const char *form_name[3] = { "plain", "@N", "_name@N" };
        char path[260];
        DWORD len;

        len = GetModuleFileNameA(glide.dll, path, (DWORD)sizeof(path));
        if (len == 0 || len >= sizeof(path)) {
            df_copy(path, "glide2x.dll", (int)sizeof(path));
        }
        log_print(LOG_INFO, "glide: %s, %s exports", path, form_name[g_form]);
    }
    BIND(glide.shutdown, gr_shutdown_fn, "grGlideShutdown", "grGlideShutdown@0", "_grGlideShutdown@0");
    BIND(glide.query, gr_query_fn, "grSstQueryHardware", "grSstQueryHardware@4", "_grSstQueryHardware@4");
    BIND(glide.select, gr_select_fn, "grSstSelect", "grSstSelect@4", "_grSstSelect@4");
    BIND(glide.open, gr_open_fn, "grSstWinOpen", "grSstWinOpen@28", "_grSstWinOpen@28");
    BIND(glide.close, gr_close_fn, "grSstWinClose", "grSstWinClose@0", "_grSstWinClose@0");
    BIND(glide.cull, gr_cull_fn, "grCullMode", "grCullMode@4", "_grCullMode@4");
    BIND(glide.depth_mode, gr_depth_mode_fn, "grDepthBufferMode", "grDepthBufferMode@4", "_grDepthBufferMode@4");
    BIND(glide.depth_func, gr_depth_func_fn, "grDepthBufferFunction", "grDepthBufferFunction@4", "_grDepthBufferFunction@4");
    BIND(glide.depth_mask, gr_depth_mask_fn, "grDepthMask", "grDepthMask@4", "_grDepthMask@4");
    BIND(glide.color, gr_color_fn, "grColorCombine", "grColorCombine@20", "_grColorCombine@20");
    BIND(glide.clear, gr_clear_fn, "grBufferClear", "grBufferClear@12", "_grBufferClear@12");
    BIND(glide.swap, gr_swap_fn, "grBufferSwap", "grBufferSwap@4", "_grBufferSwap@4");
    BIND(glide.triangle, gr_tri_fn, "grDrawTriangle", "grDrawTriangle@12", "_grDrawTriangle@12");
    BIND(glide.tex_calc, gr_tex_calc_fn, "grTexCalcMemRequired", "grTexCalcMemRequired@16", "_grTexCalcMemRequired@16");
    /*
     * Optional. This one counts the even/odd mip slot the TMU actually
     * reserves. CalcMemRequired is only the host image.
     */
    glide.tex_mem = (gr_tex_mem_fn)(void *)find_export(
        glide.dll,
        "grTexTextureMemRequired",
        "grTexTextureMemRequired@8",
        "_grTexTextureMemRequired@8");
    BIND(glide.tex_min, gr_tex_min_fn, "grTexMinAddress", "grTexMinAddress@4", "_grTexMinAddress@4");
    BIND(glide.tex_max, gr_tex_max_fn, "grTexMaxAddress", "grTexMaxAddress@4", "_grTexMaxAddress@4");
    BIND(glide.tex_source, gr_tex_source_fn, "grTexSource", "grTexSource@16", "_grTexSource@16");
    BIND(glide.tex_clamp, gr_tex_clamp_fn, "grTexClampMode", "grTexClampMode@12", "_grTexClampMode@12");
    BIND(glide.tex_combine, gr_tex_combine_fn, "grTexCombine", "grTexCombine@28", "_grTexCombine@28");
    BIND(glide.tex_filter, gr_tex_filter_fn, "grTexFilterMode", "grTexFilterMode@12", "_grTexFilterMode@12");
    BIND(glide.tex_down, gr_tex_down_fn, "grTexDownloadMipMap", "grTexDownloadMipMap@16", "_grTexDownloadMipMap@16");
    BIND(glide.tex_table, gr_tex_table_fn, "grTexDownloadTable", "grTexDownloadTable@12", "_grTexDownloadTable@12");
    BIND(glide.tex_mip, gr_tex_mip_fn, "grTexMipMapMode", "grTexMipMapMode@12", "_grTexMipMapMode@12");
    BIND(glide.fog_mode, gr_fog_mode_fn, "grFogMode", "grFogMode@4", "_grFogMode@4");
    BIND(glide.fog_color, gr_fog_color_fn, "grFogColorValue", "grFogColorValue@4", "_grFogColorValue@4");
    BIND(glide.fog_table, gr_fog_table_fn, "grFogTable", "grFogTable@4", "_grFogTable@4");
    BIND(glide.alpha, gr_alpha_fn, "grAlphaCombine", "grAlphaCombine@20", "_grAlphaCombine@20");
    BIND(glide.alpha_test, gr_alpha_test_fn, "grAlphaTestFunction", "grAlphaTestFunction@4", "_grAlphaTestFunction@4");
    BIND(glide.alpha_ref, gr_alpha_ref_fn, "grAlphaTestReferenceValue", "grAlphaTestReferenceValue@4", "_grAlphaTestReferenceValue@4");
    BIND(glide.blend, gr_blend_fn, "grAlphaBlendFunction", "grAlphaBlendFunction@16", "_grAlphaBlendFunction@16");
    BIND(glide.line, gr_line_fn, "grDrawLine", "grDrawLine@8", "_grDrawLine@8");
    BIND(glide.constant, gr_constant_fn, "grConstantColorValue", "grConstantColorValue@4",
         "_grConstantColorValue@4");
    /* Optional. Without it a polygon goes as a fan of grDrawTriangle. */
    glide.planar = (gr_planar_fn)(void *)find_export(
        glide.dll, "grDrawPlanarPolygonVertexList", "grDrawPlanarPolygonVertexList@8",
        "_grDrawPlanarPolygonVertexList@8");
    /* Optional. Without it the swaps queue as deep as the driver lets them (glide_set_swap_ahead). */
    glide.pending = (gr_pending_fn)(void *)find_export(
        glide.dll, "grBufferNumPending", "grBufferNumPending@0", "_grBufferNumPending@0");
    /* Optional. Without it Alt-Tab leaves the monitor on the Voodoo (glide_activate). */
    glide.control = (gr_control_fn)(void *)find_export(
        glide.dll, "grSstControl", "grSstControl@4", "_grSstControl@4");
    /* Optional. A console can freeze the picture without them. */
    glide.lfb_read = (gr_lfb_read_fn)(void *)find_export(
        glide.dll, "grLfbReadRegion", "grLfbReadRegion@28", "_grLfbReadRegion@28");
    glide.lfb_write = (gr_lfb_write_fn)(void *)find_export(
        glide.dll, "grLfbWriteRegion", "grLfbWriteRegion@32", "_grLfbWriteRegion@32");
    /* Optional. Without them a cutout picture goes on the card as ARGB 1555 (docs/pictures.md). */
    glide.chroma_mode = (gr_chroma_mode_fn)(void *)find_export(
        glide.dll, "grChromakeyMode", "grChromakeyMode@4", "_grChromakeyMode@4");
    glide.chroma_value = (gr_chroma_value_fn)(void *)find_export(
        glide.dll, "grChromakeyValue", "grChromakeyValue@4", "_grChromakeyValue@4");
    return 1;
}
#pragma GCC diagnostic pop

/*
 * x and y are snapped to the 1/16 pixel the SST-1 rasterizes at, as the
 * Glide 2 guide asks. Unsnapped, two triangles that share an edge reach
 * the card a fraction apart, and its edge walker drops pixels along the
 * seam: sparkles in every wall joint. Snapped, a shared edge is shared
 * exactly and the card's fill rule leaves no gap. The occlusion seam
 * pass in scene.c relies on that, and snaps its outlines the same way.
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
    /* Unused: alpha is a constant or the texture's. See g_cut. */
    v->a = 255.0f;
    v->oow = s->oow;
    v->tmuvtx[0].sow = s->sow;
    v->tmuvtx[0].tow = s->tow;
    v->tmuvtx[0].oow = s->oow;
    v->tmuvtx[1].sow = 0.0f;
    v->tmuvtx[1].tow = 0.0f;
    v->tmuvtx[1].oow = s->oow;
}

static int lod_of(int n, GrLOD_t *lod)
{
    switch (n) {
    case 256: *lod = GR_LOD_256; return 1;
    case 128: *lod = GR_LOD_128; return 1;
    case 64: *lod = GR_LOD_64; return 1;
    case 32: *lod = GR_LOD_32; return 1;
    case 16: *lod = GR_LOD_16; return 1;
    case 8: *lod = GR_LOD_8; return 1;
    case 4: *lod = GR_LOD_4; return 1;
    case 2: *lod = GR_LOD_2; return 1;
    case 1: *lod = GR_LOD_1; return 1;
    default: return 0;
    }
}

static int aspect_of(int w, int h, GrAspectRatio_t *aspect)
{
    int ratio;

    if (w == h) {
        *aspect = GR_ASPECT_1x1;
        return 1;
    }
    if (w > h) {
        if (h == 0 || (w % h) != 0) {
            return 0;
        }
        ratio = w / h;
        if (ratio == 2) { *aspect = GR_ASPECT_2x1; return 1; }
        if (ratio == 4) { *aspect = GR_ASPECT_4x1; return 1; }
        if (ratio == 8) { *aspect = GR_ASPECT_8x1; return 1; }
        return 0;
    }
    if (w == 0 || (h % w) != 0) {
        return 0;
    }
    ratio = h / w;
    if (ratio == 2) { *aspect = GR_ASPECT_1x2; return 1; }
    if (ratio == 4) { *aspect = GR_ASPECT_1x4; return 1; }
    if (ratio == 8) { *aspect = GR_ASPECT_1x8; return 1; }
    return 0;
}

const char *glide_error(void)
{
    SETTLE;
    return g_why;
}

static void fog_upload(void);
static void depth_apply(void);
static void alpha_apply(void);

int glide_open(void *hwnd)
{
    SETTLE;
    GrHwConfiguration hw;

    g_why = "glide failed";
    g_ntex = 0;
    g_mark_ntex = 0;
    g_mark_addr = 0;
    if (!load_glide()) {
        return 0;
    }
    glide.init();
    g_inited = 1;
    if (!glide.query(&hw)) {
        g_why = "grSstQueryHardware found no Voodoo.";
        log_text(LOG_ERROR, g_why);
        glide_close();
        return 0;
    }
    g_hw = hw;
    g_have_hw = 1;
    glide.select(0);
    {
        int m;
        int got;

        /* The mode asked for, if the board may have it (a probe too); else the default. */
        for (m = 0; m < MODE_COUNT; m++) {
            if (g_modes[m].w == g_want_w && g_modes[m].h == g_want_h && mode_allowed(m)) {
                break;
            }
        }
        if (m == MODE_COUNT) {
            if (g_want_w != 640 || g_want_h != 480) {
                log_print(LOG_WARN, "glide: %dx%d is not a mode of this board, 640x480 instead",
                          g_want_w, g_want_h);
            }
            m = MODE_DEFAULT;
        }
        got = open_mode(hwnd, m) ? m : -1;
        /* Refused (no video timing for it on this board): the default, which every Voodoo has. */
        if (got < 0 && m != MODE_DEFAULT) {
            log_print(LOG_WARN, "glide: the card refused %dx%d, 640x480 instead",
                      g_modes[m].w, g_modes[m].h);
            got = open_mode(hwnd, MODE_DEFAULT) ? MODE_DEFAULT : -1;
        }
        if (got < 0) {
            g_why = "grSstWinOpen failed. Wanted 640x480 at 60 Hz.";
            log_text(LOG_ERROR, g_why);
            glide_close();
            return 0;
        }
        df_set_view(g_modes[got].w, g_modes[got].h);
        g_hz = g_modes[got].hz;
        /* One line for what opened, and the refusal above for what did not: a probe reads its answer here. */
        log_print(LOG_INFO, "glide: %dx%d at %d Hz opened", g_modes[got].w, g_modes[got].h,
                  g_modes[got].hz);
        log_print(LOG_INFO, "glide: %d MB of frame buffer", board_fb_mb());
    }
    g_opened = 1;

    /* Winding is still unproven, so the depth buffer holds the room. */
    glide.cull(GR_CULL_DISABLE);
    g_bound = -1;
    depth_apply();
    glide.depth_mask(FXTRUE);
    glide.color(
        GR_COMBINE_FUNCTION_SCALE_OTHER,
        GR_COMBINE_FACTOR_ONE,
        GR_COMBINE_LOCAL_NONE,
        GR_COMBINE_OTHER_TEXTURE,
        FXFALSE);
    glide.tex_combine(
        GR_TMU0,
        GR_COMBINE_FUNCTION_LOCAL,
        GR_COMBINE_FACTOR_NONE,
        GR_COMBINE_FUNCTION_LOCAL,
        GR_COMBINE_FACTOR_NONE,
        FXFALSE,
        FXFALSE);
    glide.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
    /* Nearest sampling turns a 64-wide brick course into vertical
       streaks once the wall is edge-on. Bilinear keeps the courses. */
    glide.tex_filter(GR_TMU0, GR_TEXTUREFILTER_BILINEAR, GR_TEXTUREFILTER_BILINEAR);
    /*
     * Nearest level, picked per pixel by the card: no blend between
     * levels, so it runs at full fill rate. A texture of one level (the
     * font, or every picture with mipmap off) is clamped to that level.
     * See docs/glide.md for the scramble that once kept this off.
     */
    glide_set_mipmap(g_mip);

    /*
     * Table entry i is eye-space w = 2^(3 + i/4) / (8 - (i % 4)).
     * That is the Glide 2 fog-table spacing. Density is 0 at g_fog_near
     * and solid at g_fog_far. The colour matches the clear.
     */
    fog_upload();
    g_cut = 0;
    g_fade = -1;
    alpha_apply();

    g_addr = glide.tex_min(GR_TMU0);
    g_addr_card = glide.tex_max(GR_TMU0);
    glide_set_tex_cap(g_tex_cap / 1024u);
    glide_report(LOG_INFO);
    return 1;
}

void glide_set_tex_cap(df_u32 kb)
{
    SETTLE;
    df_u32 lo;

    g_tex_cap = kb * 1024u;
    if (!g_opened) {
        return;
    }
    lo = glide.tex_min(GR_TMU0);
    g_addr_max = g_addr_card;
    if (g_tex_cap > 0u && lo + g_tex_cap < g_addr_card) {
        g_addr_max = lo + g_tex_cap;
    }
}

df_u32 glide_tex_cap(void)
{
    SETTLE;
    return g_tex_cap / 1024u;
}

df_u32 glide_tex_card(void)
{
    SETTLE;
    if (!g_opened) {
        return 0;
    }
    return (g_addr_card - glide.tex_min(GR_TMU0)) / 1024u;
}

static const char *board_name(GrSstType type)
{
    switch (type) {
    case GR_SSTTYPE_VOODOO: return "Voodoo Graphics";
    case GR_SSTTYPE_SST96: return "Voodoo Rush";
    case GR_SSTTYPE_AT3D: return "AT3D";
    case GR_SSTTYPE_Voodoo2: return "Voodoo2";
    default: return "unknown board";
    }
}

void glide_report(int level)
{
    SETTLE;
    if (!log_wants(level)) {
        return;
    }
    if (!g_have_hw) {
        log_text(level, "glide: not open yet");
        return;
    }
    if (g_hw.SSTs[0].type == GR_SSTTYPE_VOODOO || g_hw.SSTs[0].type == GR_SSTTYPE_Voodoo2) {
        const GrVoodooConfig_t *v;

        v = &g_hw.SSTs[0].sstBoard.VoodooConfig;
        log_print(level, "board: %s, 1 of %d, frame buffer %d MB, FBI rev %d%s",
                  board_name(g_hw.SSTs[0].type), g_hw.num_sst, v->fbRam, v->fbiRev,
                  v->sliDetect ? ", SLI" : "");
        log_print(level, "texture: %d TMU, TMU0 %d MB rev %d",
                  v->nTexelfx, v->tmuConfig[0].tmuRam, v->tmuConfig[0].tmuRev);
    } else if (g_hw.SSTs[0].type == GR_SSTTYPE_SST96) {
        const GrSst96Config_t *r;

        r = &g_hw.SSTs[0].sstBoard.SST96Config;
        log_print(level, "board: %s, frame buffer %d MB, TMU %d MB",
                  board_name(g_hw.SSTs[0].type), r->fbRam, r->tmuConfig.tmuRam);
    } else {
        log_print(level, "board: %s", board_name(g_hw.SSTs[0].type));
    }
    if (!g_opened) {
        log_text(level, "mode: closed");
        return;
    }
    log_print(level, "mode: %dx%d %d Hz, 2 colour buffers, %s, vsync %s, %s",
              df_view_w(), df_view_h(), g_hz,
              g_wbuf ? "W-buffer" : "Z-buffer", g_vsync ? "on" : "off",
              glide.planar ? (g_planar_on ? "planar polygons" : "planar polygons off")
                           : "no planar polygons in this DLL");
    if (glide.pending) {
        log_print(level, "swaps: at most %d queued ahead (swapahead)", g_swap_ahead);
    } else {
        log_text(level, "swaps: no grBufferNumPending, queued as deep as the driver lets them");
    }
    log_print(level, "textures: %u KB of %u KB left on TMU0; frame grab %s",
              (unsigned int)((g_addr_max > g_addr ? g_addr_max - g_addr : 0u) / 1024u),
              (unsigned int)((g_addr_max - glide.tex_min(GR_TMU0)) / 1024u),
              glide.lfb_read && glide.lfb_write ? "yes" : "no, the console shows black");
}

static void depth_apply(void)
{
    g_depth_cmp = g_wbuf ? GR_CMP_LESS : GR_CMP_GREATER;
    g_depth_far = g_wbuf ? GR_WDEPTHVALUE_FARTHEST : GR_ZDEPTHVALUE_FARTHEST;
    if (!g_opened) {
        return;
    }
    glide.depth_mode(g_wbuf ? GR_DEPTHBUFFER_WBUFFER : GR_DEPTHBUFFER_ZBUFFER);
    glide.depth_func(g_depth_cmp);
}

void glide_set_wbuffer(int on)
{
    SETTLE;
    g_wbuf = on ? 1 : 0;
    depth_apply();
}

int glide_wbuffer(void)
{
    SETTLE;
    return g_wbuf;
}

void glide_set_planar(int on)
{
    SETTLE;
    g_planar_on = on ? 1 : 0;
}

int glide_planar(void)
{
    SETTLE;
    return g_planar_on && glide.planar;
}

void glide_set_vsync(int on)
{
    SETTLE;
    g_vsync = on ? 1 : 0;
}

int glide_vsync(void)
{
    SETTLE;
    return g_vsync;
}

void glide_close(void)
{
    SETTLE;
    if (g_opened && glide.close) {
        glide.close();
    }
    g_opened = 0;
    if (g_inited && glide.shutdown) {
        glide.shutdown();
    }
    g_inited = 0;
    if (glide.dll) {
        FreeLibrary(glide.dll);
        glide.dll = 0;
    }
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

static GrColor_t pack_rgb(int r, int g, int b)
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
    g_clear_color = pack_rgb(r, g, b);
    if (g_opened && glide.fog_color) {
        glide.fog_color(clear_color());
    }
}

void glide_sky_color(int on, int r, int g, int b)
{
    SETTLE;
    GrColor_t was;

    was = clear_color();
    g_sky_color_on = on ? 1 : 0;
    if (on) {
        g_sky_color = pack_rgb(r, g, b);
    }
    if (g_opened && glide.fog_color && clear_color() != was) {
        glide.fog_color(clear_color());
    }
}

static void fog_upload(void)
{
    GrFog_t table[GR_FOG_TABLE_SIZE];
    int i;
    float span;

    if (!g_opened || !glide.fog_table || !glide.fog_mode) {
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
    glide.fog_color(clear_color());
    glide.fog_table(table);
    glide.fog_mode(g_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
}

void glide_fog(int on)
{
    SETTLE;
    g_fog = on ? 1 : 0;
    if (g_opened && glide.fog_mode) {
        glide.fog_mode(g_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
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
    fog_upload();
}

int glide_fog_on(void)
{
    SETTLE;
    return g_fog;
}

void glide_clear(void)
{
    SETTLE;
    if (!g_opened) {
        return;
    }
    glide.clear(clear_color(), 0, g_depth_far);
}

void glide_swap(void)
{
    SETTLE;
    /* Every swap counted, and held to the frame limit (pace.h). */
    pace_swap(g_vsync ? g_hz : 0);
    glide.swap(g_vsync ? 1 : 0);
    /* The wait shows in PROF_SWAP, where the card's time already does. */
    if (glide.pending && g_swap_ahead < 3) {
        while (glide.pending() > g_swap_ahead) {
        }
    }
}

void glide_activate(int on)
{
    SETTLE;
    if (!g_opened || !glide.control) {
        return;
    }
    /* The pass-through: the monitor back to the desktop's card, or to the Voodoo. Its memory is kept. */
    glide.control(on ? GR_CONTROL_ACTIVATE : GR_CONTROL_DEACTIVATE);
    log_print(LOG_INFO, "glide: %s", on ? "the screen is back" : "the screen given back to the desktop");
}

void glide_set_swap_ahead(int n)
{
    SETTLE;
    g_swap_ahead = n < 0 ? 0 : (n > 3 ? 3 : n);
}

int glide_swap_ahead(void)
{
    SETTLE;
    return g_swap_ahead;
}

int glide_lfb_read(void *dst, int stride_bytes)
{
    SETTLE;
    if (!g_opened || !dst || !glide.lfb_read || stride_bytes < 2) {
        return 0;
    }
    return glide.lfb_read(
        GR_BUFFER_FRONTBUFFER, 0, 0,
        (FxU32)df_view_w(), (FxU32)df_view_h(),
        (FxU32)stride_bytes, dst) ? 1 : 0;
}

int glide_lfb_write(const void *src, int stride_bytes)
{
    SETTLE;
    if (!g_opened || !src || !glide.lfb_write || stride_bytes < 2) {
        return 0;
    }
    return glide.lfb_write(
        GR_BUFFER_BACKBUFFER, 0, 0, GR_LFB_SRC_FMT_565,
        (FxU32)df_view_w(), (FxU32)df_view_h(),
        (FxI32)stride_bytes, (void *)src) ? 1 : 0;
}

void glide_triangle(const DrawVert *a, const DrawVert *b, const DrawVert *c)
{
    SETTLE;
    GrVertex va, vb, vc;

    if (!g_opened) {
        return;
    }
    fill_vertex(&va, a);
    fill_vertex(&vb, b);
    fill_vertex(&vc, c);
    glide.triangle(&va, &vb, &vc);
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
static void polygon(const DrawVert *v, int n)
{
    /* Static: 3.8 KB, and one polygon at a time. */
    static GrVertex g[2 * GLIDE_POLY_MAX];
    float best;
    int start;
    int i;

    if (!g_opened || n < 3 || n > GLIDE_POLY_MAX) {
        return;
    }
    for (i = 0; i < n; i++) {
        fill_vertex(&g[i], &v[i]);
    }
    if (n == 3) {
        glide.triangle(&g[0], &g[1], &g[2]);
        return;
    }
    if (!g_planar_on || !glide.planar) {
        for (i = 1; i < n - 1; i++) {
            glide.triangle(&g[0], &g[i], &g[i + 1]);
        }
        return;
    }
    best = -1.0f;
    start = 0;
    for (i = 0; i < n; i++) {
        const GrVertex *a;
        const GrVertex *b;
        const GrVertex *c;
        float area;

        a = &g[i];
        b = i + 1 < n ? &g[i + 1] : &g[i + 1 - n];
        c = i + 2 < n ? &g[i + 2] : &g[i + 2 - n];
        area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
        if (area < 0.0f) {
            area = -area;
        }
        if (area > best) {
            best = area;
            start = i;
        }
    }
    for (i = 0; i < start; i++) {
        g[n + i] = g[i];
    }
    glide.planar(n, &g[start]);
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

    if (!g_opened) {
        return;
    }
    fill_vertex(&va, a);
    fill_vertex(&vb, b);
    glide.line(&va, &vb);
}

static void glide_blend(int on)
{
    if (!g_opened) {
        return;
    }
    if (on) {
        glide.blend(
            GR_BLEND_SRC_ALPHA, GR_BLEND_ONE_MINUS_SRC_ALPHA,
            GR_BLEND_ZERO, GR_BLEND_ZERO);
        return;
    }
    glide.blend(GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE, GR_BLEND_ZERO);
}

int glide_palette(const df_u8 *r, const df_u8 *g, const df_u8 *b)
{
    SETTLE;
    FxU32 pal[256];
    int i;

    if (!g_opened) {
        g_why = "palette before open";
        return 0;
    }
    /*
     * grTexDownloadTable keeps the low 24 bits and writes them straight
     * into the palette. That is 8-bit RGB, red in bits 16..23.
     * A 565 pack lands in the blue and green bytes only, so the room
     * comes out cyan.
     */
    for (i = 0; i < 256; i++) {
        pal[i] = ((FxU32)r[i] << 16) | ((FxU32)g[i] << 8) | (FxU32)b[i];
        g_pal[i] = pal[i];
    }
    /* The glass's colour of the moment, over the palette's black (glide_glass). */
    pal[MIP_GLASS] = g_pal[MIP_GLASS] = g_glass_rgb;
    g_have_pal = 1;
    glide.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, pal);
    g_pal_on = PAL_LEVEL;
    return 1;
}

void glide_glass(df_u32 rgb)
{
    SETTLE;
    rgb &= 0xffffffu;
    if ((FxU32)rgb == g_glass_rgb) {
        return;
    }
    g_glass_rgb = (FxU32)rgb;
    if (!g_opened || !g_have_pal) {
        return;
    }
    g_pal[MIP_GLASS] = g_glass_rgb;
    /* On the card now if the level's palette is; else with it, when it goes back (glide_level_palette). */
    if (g_pal_on == PAL_LEVEL) {
        glide.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, g_pal);
    }
}

void glide_pic_palette(int id, const df_u32 *table)
{
    FxU32 pal[256];
    int i;

    if (!g_opened || !table || id < 0 || id == g_pal_on) {
        return;
    }
    for (i = 0; i < 256; i++) {
        pal[i] = (FxU32)(table[i] & 0xffffffu);
    }
    glide.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, pal);
    g_pal_on = id;
}

void glide_level_palette(void)
{
    SETTLE;
    if (!g_opened || g_pal_on == PAL_LEVEL) {
        return;
    }
    if (g_have_pal) {
        glide.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, g_pal);
    }
    g_pal_on = PAL_LEVEL;
}

/*
 * SST-1 has no GR_TEXFMT_AP_88. Those bytes were sampled as ordinary
 * texels, which shredded the picture. Index 0 is the margin the sprite
 * decoder writes for a zero run (one frame, not the whole animation).
 * ARGB1555 is a Voodoo 1 format: the high bit is alpha, so a black
 * opaque pixel stays. A colour key of black would punch that pixel too,
 * because index 255 is also RGB 0. Walls stay P_8.
 *
 * Every upload is built by mip_build into this buffer: the levels the
 * card gets, largest first. Download copies it onto the card.
 */
static df_u8 g_levels[MIP_MAX_BYTES];

/*
 * side is the first level's. chain runs the levels down to 1 x 1,
 * otherwise the texture is that one level.
 */
static int shape_bytes(int side, int cutout, int chain, GrTexInfo *info, df_u32 *bytes_out)
{
    GrLOD_t lod;
    GrAspectRatio_t aspect;
    FxU32 bytes;

    if (!lod_of(side, &lod) || !aspect_of(side, side, &aspect)) {
        return 0;
    }
    info->largeLod = lod;
    info->smallLod = chain ? GR_LOD_1 : lod;
    info->aspectRatio = aspect;
    info->format = cutout ? GR_TEXFMT_ARGB_1555 : GR_TEXFMT_P_8;
    info->data = &g_levels[0];
    if (!glide.tex_calc) {
        return 0;
    }
    /* lodmin is the smallest level, lodmax the largest. */
    bytes = glide.tex_calc(info->smallLod, info->largeLod, info->aspectRatio, info->format);
    if (glide.tex_mem) {
        FxU32 need;

        need = glide.tex_mem(GR_MIPMAPLEVELMASK_BOTH, info);
        if (need > bytes) {
            bytes = need;
        }
    }
    if (bytes == 0) {
        return 0;
    }
    *bytes_out = ((df_u32)bytes + 7u) & ~7u;
    return 1;
}

int glide_texture_bytes(int side, int cutout, int chain, df_u32 *bytes)
{
    SETTLE;
    GrTexInfo info;

    if (!bytes) {
        return 0;
    }
    return shape_bytes(side, cutout, chain, &info, bytes);
}

void glide_mark(void)
{
    SETTLE;
    g_mark_addr = g_addr;
    g_mark_ntex = g_ntex;
}

void glide_rewind(void)
{
    SETTLE;
    int i;

    for (i = g_mark_ntex; i < g_ntex; i++) {
        g_tex[i].live = 0;
    }
    /* A rewound handle will name a new picture after the next upload. */
    if (g_bound >= g_mark_ntex) {
        g_bound = -1;
    }
    g_ntex = g_mark_ntex;
    g_addr = g_mark_addr;
}

df_u32 glide_detail_room(void)
{
    SETTLE;
    df_u32 room;

    if (g_addr_max <= g_mark_addr) {
        return 0;
    }
    room = g_addr_max - g_mark_addr;
    /* A download that would cross a 2MB edge is pushed past it. Leave a gap. */
    if (room > 65536u) {
        return room - 65536u;
    }
    return 0;
}

void glide_tex_reset(void)
{
    SETTLE;
    int i;

    for (i = 0; i < g_ntex; i++) {
        g_tex[i].live = 0;
    }
    g_ntex = 0;
    g_mark_ntex = 0;
    g_mark_addr = 0;
    g_bound = -1;
    if (g_opened) {
        g_addr = glide.tex_min(GR_TMU0);
    }
}

void glide_set_mipmap(int on)
{
    SETTLE;
    g_mip = on ? 1 : 0;
    if (g_opened) {
        glide.tex_mip(GR_TMU0, g_mip ? GR_MIPMAP_NEAREST : GR_MIPMAP_DISABLE, FXFALSE);
    }
}

int glide_mipmap(void)
{
    SETTLE;
    return g_mip;
}

df_u32 glide_tex_free(void)
{
    SETTLE;
    if (!g_opened || g_addr_max <= g_addr) {
        return 0;
    }
    return g_addr_max - g_addr;
}

int glide_tex_take(df_u32 bytes, df_u32 *lo)
{
    SETTLE;
    df_u32 at;

    if (!g_opened || !lo || bytes == 0 || bytes > 0x200000u) {
        return 0;
    }
    bytes = (bytes + 7u) & ~7u;
    at = (g_addr + 7u) & ~7u;
    /* Inside one 2 MB half, so no tile placed in it crosses the edge. */
    if (at + bytes > ((at & ~0x1fffffu) + 0x200000u)) {
        at = (at & ~0x1fffffu) + 0x200000u;
    }
    if (at + bytes > g_addr_max) {
        g_why = "texture memory is full";
        return 0;
    }
    *lo = at;
    g_addr = at + bytes;
    return 1;
}

/*
 * One square picture of one level, in format, from data: what the
 * falloff, the sky's tiles, the dome and the font send. Not budgeted
 * by texcache; upload before texcache_upload so the budget sees the
 * room it leaves. data must stay valid until the call returns; Glide
 * copies it to the card.
 */
static int upload_one(GrTextureFormat_t format, const void *data, int side, df_u32 *handle)
{
    df_u32 size;
    df_u32 at;
    GrLOD_t lod;
    GrAspectRatio_t aspect;
    GrTexInfo info;

    if (!g_opened || !data || !handle || g_ntex >= GPU_SLOTS
        || !lod_of(side, &lod) || !aspect_of(side, side, &aspect)) {
        return 0;
    }
    info.largeLod = lod;
    info.smallLod = lod;
    info.aspectRatio = aspect;
    info.format = format;
    info.data = (void *)data;
    size = glide.tex_calc(lod, lod, aspect, format);
    if (glide.tex_mem) {
        FxU32 need;

        need = glide.tex_mem(GR_MIPMAPLEVELMASK_BOTH, &info);
        if (need > size) {
            size = need;
        }
    }
    size = (size + 7u) & ~7u;
    at = (g_addr + 7u) & ~7u;
    if (at + size > ((at & ~0x1fffffu) + 0x200000u)) {
        at = (at & ~0x1fffffu) + 0x200000u;
    }
    if (at + size > g_addr_max) {
        g_why = "texture memory is full";
        return 0;
    }
    glide.tex_down(GR_TMU0, at, GR_MIPMAPLEVELMASK_BOTH, &info);
    g_tex[g_ntex].addr = at;
    g_tex[g_ntex].info = info;
    g_tex[g_ntex].info.data = 0;
    g_tex[g_ntex].live = 1;
    *handle = (df_u32)g_ntex;
    g_addr = at + size;
    g_ntex++;
    return 1;
}

/* RGB 565: the light decals' falloff and the sky's dome. */
int glide_upload_565(const df_u16 *pixels, int side, df_u32 *handle)
{
    SETTLE;
    int i;

    if (!pixels || side < 1 || side > 256) {
        return 0;
    }
    /* Glide reads the texels little-endian, as df_u16 already is on x86. */
    for (i = 0; i < side * side; i++) {
        g_levels[i * 2] = (df_u8)(pixels[i] & 0xff);
        g_levels[i * 2 + 1] = (df_u8)(pixels[i] >> 8);
    }
    return upload_one(GR_TEXFMT_RGB_565, g_levels, side, handle);
}

/*
 * P_8, read through whatever palette is on TMU0 when it is drawn: the
 * sky's tiles, drawn under their own palette (glide_sky).
 */
int glide_upload_p8(const df_u8 *pixels, int side, df_u32 *handle)
{
    SETTLE;
    return upload_one(GR_TEXFMT_P_8, pixels, side, handle);
}

/*
 * ALPHA_INTENSITY_44, one byte a texel: a texel of ink is white and
 * opaque (0xff), anything else clear (0x00). The font sheet: its glyphs
 * are ink or nothing, and the ink's colour comes from the constant
 * colour (glide_tint) when the text is drawn. Half the bytes of the
 * ARGB 1555 it was sent as.
 */
int glide_upload_ai44(const df_u8 *ink, int side, df_u32 *handle)
{
    SETTLE;
    int i;

    if (!ink || side < 1 || side > 256) {
        return 0;
    }
    for (i = 0; i < side * side; i++) {
        g_levels[i] = ink[i] ? 0xffu : 0x00u;
    }
    return upload_one(GR_TEXFMT_ALPHA_INTENSITY_44, g_levels, side, handle);
}

int glide_replace(df_u32 handle, const df_u8 *pixels)
{
    SETTLE;
    GrTexInfo info;
    int i;

    i = (int)handle;
    if (!g_opened || !pixels || i < 0 || i >= g_ntex || !g_tex[i].live) {
        return 0;
    }
    info = g_tex[i].info;
    info.data = (void *)pixels;
    glide.tex_down(GR_TMU0, g_tex[i].addr, GR_MIPMAPLEVELMASK_BOTH, &info);
    return 1;
}

int glide_upload(const df_u8 *pixels, int side, int cutout, int drop, int chain,
                 const df_u8 *pr, const df_u8 *pg, const df_u8 *pb, df_u32 *handle)
{
    SETTLE;
    df_u32 size;
    df_u32 at;
    df_u32 boundary;
    GrTexInfo info;

    if (!pixels || !handle || g_ntex >= GPU_SLOTS || drop < 0 || (side >> drop) < 1) {
        g_why = "texture upload failed";
        return 0;
    }
    if (!shape_bytes(side >> drop, cutout, chain, &info, &size)) {
        g_why = "texture size is not a Voodoo shape";
        return 0;
    }
    if (!mip_build(pixels, side, cutout, drop, chain, pr, pg, pb, g_levels)) {
        g_why = "texture upload failed";
        return 0;
    }
    info.data = (void *)g_levels;
    /*
     * startAddress is a byte offset between grTexMinAddress and
     * grTexMaxAddress. grTexTextureMemRequired returns the bytes to
     * add for the next free address, and that address stays 8-byte
     * aligned. Shrinking the byte count to 8-byte units packs eight
     * maps into one slot, so a wall reads the font. A download that
     * crosses a 2MB boundary blanks the frame, so a map that would
     * land on the boundary starts after it. MIPMAPLEVELMASK_BOTH puts
     * the whole chain at that one address, largest level first.
     */
    at = (g_addr + 7u) & ~7u;
    boundary = (at & ~0x1fffffu) + 0x200000u;
    if (at + size > boundary) {
        at = boundary;
    }
    if (at < g_addr || at + size < at || at + size > g_addr_max) {
        g_why = "texture memory is full";
        return 0;
    }
    glide.tex_down(GR_TMU0, at, GR_MIPMAPLEVELMASK_BOTH, &info);
    g_tex[g_ntex].addr = at;
    g_tex[g_ntex].info = info;
    g_tex[g_ntex].live = 1;
    /* The record index, so glide_bind is a lookup, not a search. */
    *handle = (df_u32)g_ntex;
    g_addr = at + size;
    g_ntex++;
    return 1;
}

/* Sprites and text keep a texel only when its filtered alpha passes half. */
#define CUT_REF 127

/*
 * One place sets the alpha combine, the test, the constant, and the
 * blend, from g_cut and g_fade, so no mode can leave another's alpha
 * behind. Every path uses the constant or the texture alpha: never
 * GR_COMBINE_OTHER_ITERATED, which would make every triangle carry
 * alpha gradients.
 */
static void alpha_apply(void)
{
    int a;

    if (!g_opened) {
        return;
    }
    a = g_fade >= 0 ? g_fade : 255;
    glide.constant(((GrColor_t)a << 24) | g_tint);
    if (g_cut) {
        if (g_fade >= 0 && g_fade_tex) {
            /* Texture alpha times the opacity: a fading glyph. */
            glide.alpha(
                GR_COMBINE_FUNCTION_SCALE_OTHER,
                GR_COMBINE_FACTOR_LOCAL,
                GR_COMBINE_LOCAL_CONSTANT,
                GR_COMBINE_OTHER_TEXTURE,
                FXFALSE);
        } else {
            glide.alpha(
                GR_COMBINE_FUNCTION_SCALE_OTHER,
                GR_COMBINE_FACTOR_ONE,
                GR_COMBINE_LOCAL_NONE,
                GR_COMBINE_OTHER_TEXTURE,
                FXFALSE);
        }
        glide.alpha_test(GR_CMP_GREATER);
        /* A fade scales alpha down, so the half test would cut it short. */
        glide.alpha_ref(g_fade >= 0 ? 0 : CUT_REF);
    } else {
        glide.alpha(
            GR_COMBINE_FUNCTION_LOCAL,
            GR_COMBINE_FACTOR_NONE,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_NONE,
            FXFALSE);
        glide.alpha_test(GR_CMP_ALWAYS);
        glide.alpha_ref(0);
    }
    glide_blend(g_fade >= 0);
}

void glide_sprite_alpha(int on)
{
    SETTLE;
    g_cut = on ? 1 : 0;
    alpha_apply();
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
    glide.color(
        GR_COMBINE_FUNCTION_SCALE_OTHER,
        g_tint == 0xffffffu ? GR_COMBINE_FACTOR_ONE : GR_COMBINE_FACTOR_LOCAL,
        GR_COMBINE_LOCAL_CONSTANT,
        GR_COMBINE_OTHER_TEXTURE,
        FXFALSE);
    glide.tex_combine(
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
    glide.color(
        GR_COMBINE_FUNCTION_LOCAL,
        GR_COMBINE_FACTOR_NONE,
        GR_COMBINE_LOCAL_ITERATED,
        GR_COMBINE_OTHER_NONE,
        FXFALSE);
    glide.tex_combine(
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
    glide.depth_func(on ? GR_CMP_ALWAYS : g_depth_cmp);
    glide.depth_mask(on ? FXFALSE : FXTRUE);
}

void glide_tint(df_u32 rgb)
{
    SETTLE;
    GrColor_t was;

    rgb &= 0xffffffu;
    if (!g_opened || rgb == g_tint) {
        g_tint = rgb;
        return;
    }
    was = g_tint;
    g_tint = rgb;
    /*
     * Only the constant carries the tint; the alpha state does not
     * change. Outdoors this runs once a face, so it is one register
     * write, not alpha_apply's five calls.
     */
    glide.constant(((GrColor_t)(g_fade >= 0 ? g_fade : 255) << 24) | g_tint);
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
    if (!g_opened) {
        return;
    }
    g_decal_mode = on ? 1 : 0;
    if (on) {
        glide.color(
            GR_COMBINE_FUNCTION_SCALE_OTHER,
            GR_COMBINE_FACTOR_LOCAL,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_TEXTURE,
            FXFALSE);
        glide.blend(GR_BLEND_DST_COLOR, GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE);
        glide.depth_mask(FXFALSE);
        glide.fog_mode(GR_FOG_DISABLE);
        glide.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_CLAMP, GR_TEXTURECLAMP_CLAMP);
        return;
    }
    glide_blend(g_fade >= 0);
    glide.depth_mask(FXTRUE);
    glide.fog_mode(g_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
    glide.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
    color_textured();
}

/*
 * The sky pass, first in the frame: the sky's palette on TMU0, no depth
 * test or write, no fog, clamped addressing, the texture as it is. Off
 * puts back the level's palette and the scene's state. Two palette
 * downloads a frame, 256 entries each.
 */
void glide_sky(int on, const df_u8 *rgb)
{
    SETTLE;
    FxU32 pal[256];
    int i;

    if (!g_opened) {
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
        glide.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, pal);
        g_pal_on = PAL_OTHER;
        glide_tint(0xffffffu);
        depth_over(1);
        glide.fog_mode(GR_FOG_DISABLE);
        glide.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_CLAMP, GR_TEXTURECLAMP_CLAMP);
        return;
    }
    if (g_have_pal) {
        glide.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, g_pal);
    }
    g_pal_on = PAL_LEVEL;
    depth_over(0);
    glide.fog_mode(g_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
    glide.tex_clamp(GR_TMU0, GR_TEXTURECLAMP_WRAP, GR_TEXTURECLAMP_WRAP);
}

void glide_water(int on, df_u32 rgb, int alpha)
{
    SETTLE;
    if (!g_opened) {
        return;
    }
    if (on) {
        alpha = alpha < 0 ? 0 : (alpha > 255 ? 255 : alpha);
        /* The constant's colour and alpha alone: no texel, no vertex colour. */
        glide.constant(((GrColor_t)alpha << 24) | (GrColor_t)(rgb & 0xffffffu));
        glide.color(
            GR_COMBINE_FUNCTION_LOCAL,
            GR_COMBINE_FACTOR_NONE,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_NONE,
            FXFALSE);
        glide.alpha(
            GR_COMBINE_FUNCTION_LOCAL,
            GR_COMBINE_FACTOR_NONE,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_NONE,
            FXFALSE);
        glide.tex_combine(
            GR_TMU0,
            GR_COMBINE_FUNCTION_ZERO,
            GR_COMBINE_FACTOR_NONE,
            GR_COMBINE_FUNCTION_ZERO,
            GR_COMBINE_FACTOR_NONE,
            FXFALSE,
            FXFALSE);
        glide.alpha_test(GR_CMP_ALWAYS);
        glide_blend(1);
        glide.depth_func(g_depth_cmp);
        glide.depth_mask(FXFALSE);
        return;
    }
    glide.depth_mask(FXTRUE);
    alpha_apply();
    color_textured();
}

void glide_glow(int on, df_u32 rgb)
{
    SETTLE;
    FxU32 pal[256];
    int i;

    if (!g_opened) {
        return;
    }
    if (on) {
        for (i = 0; i < 256; i++) {
            pal[i] = 0;
        }
        pal[MIP_GLASS] = (FxU32)(rgb & 0xffffffu);
        glide.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, pal);
        g_pal_on = PAL_OTHER;
        glide.color(
            GR_COMBINE_FUNCTION_SCALE_OTHER,
            GR_COMBINE_FACTOR_LOCAL,
            GR_COMBINE_LOCAL_CONSTANT,
            GR_COMBINE_OTHER_TEXTURE,
            FXFALSE);
        glide.blend(GR_BLEND_ONE, GR_BLEND_ONE, GR_BLEND_ZERO, GR_BLEND_ONE);
        glide.depth_mask(FXFALSE);
        glide.depth_func(g_wbuf ? GR_CMP_LEQUAL : GR_CMP_GEQUAL);
        glide.fog_mode(GR_FOG_DISABLE);
        return;
    }
    if (g_have_pal) {
        glide.tex_table(GR_TMU0, GR_TEXTABLE_PALETTE, g_pal);
    }
    g_pal_on = PAL_LEVEL;
    glide_blend(g_fade >= 0);
    glide.depth_mask(FXTRUE);
    glide.depth_func(g_depth_cmp);
    glide.fog_mode(g_fog ? GR_FOG_WITH_TABLE : GR_FOG_DISABLE);
    color_textured();
}

int glide_chroma_ok(void)
{
    SETTLE;
    return g_opened && glide.chroma_mode && glide.chroma_value;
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
        glide.chroma_value(pack_rgb((int)((rgb >> 16) & 0xffu), (int)((rgb >> 8) & 0xffu), (int)(rgb & 0xffu)));
        glide.chroma_mode(GR_CHROMAKEY_ENABLE);
        return;
    }
    glide.chroma_mode(GR_CHROMAKEY_DISABLE);
}

void glide_flat(int on)
{
    SETTLE;
    if (!g_opened) {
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
    if (!g_opened) {
        return;
    }
    glide.depth_func(on ? GR_CMP_ALWAYS : g_depth_cmp);
    glide.depth_mask(FXTRUE);
    if (on) {
        color_flat();
        return;
    }
    color_textured();
}

void glide_point_sample(int on)
{
    SETTLE;
    if (!g_opened) {
        return;
    }
    glide.tex_filter(GR_TMU0, on ? GR_TEXTUREFILTER_POINT_SAMPLED : GR_TEXTUREFILTER_BILINEAR,
                     on ? GR_TEXTUREFILTER_POINT_SAMPLED : GR_TEXTUREFILTER_BILINEAR);
}

void glide_ui(int on)
{
    SETTLE;
    if (!g_opened) {
        return;
    }
    depth_over(on);
    color_textured();
    if (on) {
        glide.tex_filter(GR_TMU0, GR_TEXTUREFILTER_POINT_SAMPLED, GR_TEXTUREFILTER_POINT_SAMPLED);
        return;
    }
    glide.tex_filter(GR_TMU0, GR_TEXTUREFILTER_BILINEAR, GR_TEXTUREFILTER_BILINEAR);
}

void glide_opacity(int alpha, int texture)
{
    SETTLE;
    if (alpha < 0) {
        g_fade = -1;
        alpha_apply();
        return;
    }
    if (alpha > 255) {
        alpha = 255;
    }
    g_fade = alpha;
    g_fade_tex = texture ? 1 : 0;
    alpha_apply();
}

void glide_dim(int on, int alpha)
{
    SETTLE;
    if (!g_opened) {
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
    if (!g_opened) {
        return;
    }
    depth_over(on);
    if (on) {
        color_flat();
        return;
    }
    color_textured();
}

/*
 * handle is what glide_upload returned: an index, so this is a lookup.
 * A bind of the texture already on TMU0 sends nothing, which is why
 * texcache keeps no cache of its own and text needs no forget.
 */
void glide_tex_range(df_u32 *lo, df_u32 *hi)
{
    SETTLE;
    *lo = g_opened ? g_addr : 0;
    *hi = g_opened ? g_addr_max : 0;
}

int glide_upload_chain(const df_u8 *levels, int side, int cutout, int chain, int drop,
                       df_u32 addr, df_u32 *handle)
{
    SETTLE;
    GrTexInfo info;
    df_u32 size;
    df_u32 offset;
    int bpp;
    int k;
    int i;

    if (!g_opened || !levels || !handle || drop < 0 || (side >> drop) < 1) {
        return 0;
    }
    if (!shape_bytes(side >> drop, cutout, chain, &info, &size)) {
        return 0;
    }
    /* The chain from level drop on is the stored one past its larger levels. */
    bpp = cutout ? 2 : 1;
    offset = 0;
    for (k = 0; k < drop; k++) {
        offset += (df_u32)(side >> k) * (df_u32)(side >> k) * (df_u32)bpp;
    }
    info.data = (void *)(levels + offset);
    /* A free record past the fixed pictures (glide_mark): a released one, or a new one. */
    for (i = g_mark_ntex; i < g_ntex && g_tex[i].live; i++) {
    }
    if (i >= GPU_SLOTS) {
        g_why = "no texture record free";
        return 0;
    }
    glide.tex_down(GR_TMU0, addr, GR_MIPMAPLEVELMASK_BOTH, &info);
    g_tex[i].addr = addr;
    g_tex[i].info = info;
    g_tex[i].info.data = 0;
    g_tex[i].live = 1;
    if (i >= g_ntex) {
        g_ntex = i + 1;
    }
    *handle = (df_u32)i;
    return 1;
}

int glide_upload_565_at(const df_u8 *texels, int side, df_u32 addr, df_u32 *handle)
{
    SETTLE;
    GrTexInfo info;
    df_u32 size;
    int i;

    if (!g_opened || !texels || !handle) {
        return 0;
    }
    /* 1555's shape and size, then its format: the two are the same bytes a texel. */
    if (!shape_bytes(side, 1, 0, &info, &size)) {
        return 0;
    }
    info.format = GR_TEXFMT_RGB_565;
    info.data = (void *)texels;
    for (i = g_mark_ntex; i < g_ntex && g_tex[i].live; i++) {
    }
    if (i >= GPU_SLOTS) {
        g_why = "no texture record free";
        return 0;
    }
    glide.tex_down(GR_TMU0, addr, GR_MIPMAPLEVELMASK_BOTH, &info);
    g_tex[i].addr = addr;
    g_tex[i].info = info;
    g_tex[i].info.data = 0;
    g_tex[i].live = 1;
    if (i >= g_ntex) {
        g_ntex = i + 1;
    }
    *handle = (df_u32)i;
    return 1;
}

void glide_release(df_u32 handle)
{
    SETTLE;
    int i;

    i = (int)handle;
    if (i < 0 || i >= g_ntex) {
        return;
    }
    g_tex[i].live = 0;
    if (g_bound == i) {
        g_bound = -1;
    }
}

static void bind(df_u32 handle)
{
    int i;

    i = (int)handle;
    if (!g_opened || i < 0 || i >= g_ntex || !g_tex[i].live || i == g_bound) {
        return;
    }
    glide.tex_source(GR_TMU0, g_tex[i].addr, GR_MIPMAPLEVELMASK_BOTH, &g_tex[i].info);
    g_bound = i;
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

